import { importPKCS8, SignJWT } from "jose";
import { serviceRpc } from "../supabase/ServiceRpc";

export type PushEnv = {
  PUSH_SENDING?: string;
  FCM_SERVICE_ACCOUNT?: string;
  SUPABASE_URL?: string;
  SUPABASE_SERVICE_ROLE_KEY?: string;
};

type Account = {
  client_email: string;
  private_key: string;
  private_key_id?: string;
  project_id: string;
};
type PushRow = {
  id: string;
  token: string;
  platform: string;
  kind: string;
  title: string;
  body: string;
  data: { target?: string };
};
type Disposition = "sent" | "invalid_token" | "retry";
type Token = { value: string; expiresAt: number };
const OAUTH_ENDPOINT = "https://oauth2.googleapis.com/token";
const SCOPE = "https://www.googleapis.com/auth/firebase.messaging";
const BATCH_SIZE = 20;
const PARALLEL_SENDS = 5;
const CHANNELS: Record<string, string> = {
  friend_invite: "friends",
  tournament_start: "tournaments",
  daily_reminder: "daily",
};
let cached: { secret: string; token: Token } | undefined;

function serviceAccount(secret: string): Account {
  const account = JSON.parse(secret) as Account;
  if (
    typeof account?.client_email !== "string" ||
    !account.client_email ||
    typeof account.private_key !== "string" ||
    !account.private_key ||
    typeof account.project_id !== "string" ||
    !/^[a-z0-9][a-z0-9-]*$/.test(account.project_id) ||
    (account.private_key_id !== undefined &&
      typeof account.private_key_id !== "string")
  )
    throw Error("invalid_fcm_service_account");
  return account;
}

async function accessToken(
  secret: string,
  account: Account,
  fetchImpl: typeof fetch,
): Promise<Token> {
  if (cached?.secret === secret && cached.token.expiresAt > Date.now() + 60_000)
    return cached.token;
  const now = Math.floor(Date.now() / 1000);
  const key = await importPKCS8(account.private_key, "RS256");
  const assertion = await new SignJWT({ scope: SCOPE })
    .setProtectedHeader({
      alg: "RS256",
      typ: "JWT",
      ...(account.private_key_id ? { kid: account.private_key_id } : {}),
    })
    .setIssuer(account.client_email)
    .setAudience(OAUTH_ENDPOINT)
    .setIssuedAt(now)
    .setExpirationTime(now + 3600)
    .sign(key);
  const response = await fetchImpl(OAUTH_ENDPOINT, {
    method: "POST",
    body: new URLSearchParams({
      grant_type: "urn:ietf:params:oauth:grant-type:jwt-bearer",
      assertion,
    }),
    signal: AbortSignal.timeout(5000),
    redirect: "manual",
  });
  if (!response.ok) {
    await response.body?.cancel();
    throw Error("fcm_oauth_failed");
  }
  const body = (await response.json()) as {
    access_token?: string;
    expires_in?: number;
  };
  if (
    typeof body?.access_token !== "string" ||
    !body.access_token ||
    !Number.isSafeInteger(body.expires_in) ||
    body.expires_in! <= 0
  )
    throw Error("invalid_fcm_oauth_response");
  const token = {
    value: body.access_token,
    expiresAt: (now + body.expires_in!) * 1000,
  };
  cached = { secret, token };
  return token;
}

async function send(
  row: PushRow,
  endpoint: string,
  token: Token,
  fetchImpl: typeof fetch,
): Promise<Disposition> {
  const target = row.data?.target;
  const validTarget =
    typeof target === "string" &&
    ((row.kind === "daily_reminder" && target === "daily") ||
      (row.kind === "friend_invite" && /^(room:.+|match:[0-9a-f]{32}|match_invite:[0-9a-f-]{36})$/.test(target)) ||
      (row.kind === "tournament_start" && /^tournament:.+$/.test(target)));
  if (
    !validTarget ||
    typeof row.token !== "string" ||
    !row.token ||
    typeof row.title !== "string" ||
    typeof row.body !== "string"
  )
    return "retry";
  try {
    const response = await fetchImpl(endpoint, {
      method: "POST",
      headers: {
        authorization: "Bearer " + token.value,
        "content-type": "application/json",
      },
      body: JSON.stringify({
        message: {
          token: row.token,
          notification: { title: row.title, body: row.body },
          data: { kind: row.kind, target },
          ...(row.platform === "android"
            ? { android: { notification: { channel_id: CHANNELS[row.kind] } } }
            : {}),
        },
      }),
      signal: AbortSignal.timeout(5000),
      redirect: "manual",
    });
    if (response.ok) {
      await response.body?.cancel();
      return "sent";
    }
    if (response.status === 404) {
      const body = (await response.json()) as {
        error?: { details?: { "@type": string; errorCode: string }[] };
      };
      if (
        Array.isArray(body?.error?.details) &&
        body.error.details.some(
          (item) =>
            item?.["@type"] ===
              "type.googleapis.com/google.firebase.fcm.v1.FcmError" &&
            item.errorCode === "UNREGISTERED",
        )
      )
        return "invalid_token";
    } else {
      await response.body?.cancel();
      if (response.status === 401 && cached?.token === token)
        cached = undefined;
    }
  } catch {
    // Completion lets the outbox apply its bounded retry policy.
  }
  return "retry";
}

export async function sendPushBatch(
  env: PushEnv,
  fetchImpl: typeof fetch = fetch,
): Promise<void> {
  if (env.PUSH_SENDING !== "on") return;
  const secret = env.FCM_SERVICE_ACCOUNT;
  if (!secret || !env.SUPABASE_URL || !env.SUPABASE_SERVICE_ROLE_KEY)
    throw Error("push_config_unavailable");
  const account = serviceAccount(secret);
  // Establish authorization before leasing rows so an OAuth outage leaves them pending.
  const token = await accessToken(secret, account, fetchImpl);
  const claim = await serviceRpc(
    env,
    "claim_push_batch",
    { p_limit: BATCH_SIZE },
    fetchImpl,
  );
  const rows = (await claim.json()) as PushRow[];
  if (
    !Array.isArray(rows) ||
    rows.length > BATCH_SIZE ||
    rows.some((row) => typeof row?.id !== "string")
  )
    throw Error("invalid_push_batch");
  if (rows.length === 0) return;
  const endpoint = `https://fcm.googleapis.com/v1/projects/${account.project_id}/messages:send`;
  const results: { id: string; result: Disposition }[] = [];
  for (let i = 0; i < rows.length; i += PARALLEL_SENDS) {
    results.push(
      ...(await Promise.all(
        rows
          .slice(i, i + PARALLEL_SENDS)
          .map(async (row) => ({
            id: row.id,
            result: await send(row, endpoint, token, fetchImpl),
          })),
      )),
    );
  }
  const complete = await serviceRpc(
    env,
    "complete_push_batch",
    { p_results: results },
    fetchImpl,
  );
  const summary = (await complete.json()) as { error?: string };
  if (!summary || summary.error) throw Error("push_completion_failed");
}
