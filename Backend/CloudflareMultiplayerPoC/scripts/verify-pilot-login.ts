// Operator-only local Auth client. Never imported by the deployed Worker.
import { createHash } from "node:crypto";
import { readFileSync } from "node:fs";
import { resolve, dirname } from "node:path";
import { fileURLToPath } from "node:url";
import { decodeProtectedHeader } from "jose";
import { verifyToken, type AuthEnv } from "../src/auth/SupabaseTokenVerifier";

export const PROJECT_URL = "https://cgrwidizrbruqaturueb.supabase.co";
const RECORDED_KID = "34eef361-356e-42a0-b73a-25bfa956bce0";
const APPROVED_IDS_HASH =
  "f2007cae9699566e67040573752be5bf4e7676a1a6f5b38ec9f5c99a2707b1c3";
type Status = "PASS" | "FAIL" | "BLOCKED";
type Reason =
  | "verified"
  | "configuration_invalid"
  | "interactive_login_required"
  | "credential_transport_invalid"
  | "credential_input_too_large"
  | "email_format_invalid"
  | "password_input_invalid"
  | "login_rejected_or_additional_auth_required"
  | "auth_unavailable"
  | "auth_response_invalid"
  | "mfa_required"
  | "es256_required"
  | "jwt_rejected"
  | "identity_mismatch"
  | "identity_not_allowlisted";
export type Report = {
  check: "phase54_real_supabase_jwt";
  status: Status;
  reason: Reason;
  authExchange: Status;
  authRequestSent: boolean;
  realJwtTested: boolean;
  es256Signature: Status;
  officialJwks: Status;
  issuer: Status;
  audience: Status;
  expiration: Status;
  kid: Status;
  allowlist: Status;
  recordedKidMatched: boolean;
  approvedSlot: number;
  loginMethod: "email_password";
  credentialsPersisted: false;
  gameplayEnabled: false;
  deployedWorkerAuthenticationTested: false;
};
export type Config = { auth: AuthEnv; approved: string[] };
export function blocked(reason: Reason): Report {
  return {
    check: "phase54_real_supabase_jwt",
    status: "BLOCKED",
    reason,
    authExchange: "BLOCKED",
    authRequestSent: false,
    realJwtTested: false,
    es256Signature: "BLOCKED",
    officialJwks: "BLOCKED",
    issuer: "BLOCKED",
    audience: "BLOCKED",
    expiration: "BLOCKED",
    kid: "BLOCKED",
    allowlist: "BLOCKED",
    recordedKidMatched: false,
    approvedSlot: 0,
    loginMethod: "email_password",
    credentialsPersisted: false,
    gameplayEnabled: false,
    deployedWorkerAuthenticationTested: false,
  };
}
export function loadConfig(): Config {
  const backend = resolve(dirname(fileURLToPath(import.meta.url)), "..");
  const cfg = JSON.parse(
    readFileSync(resolve(backend, "wrangler.pilot.local.jsonc"), "utf8"),
  );
  const approved = JSON.parse(
    readFileSync(
      resolve(backend, "config/pilot-authorized.local.json"),
      "utf8",
    ),
  );
  const account = readFileSync(
    resolve(backend, "../../Config/DefaultAccount.ini"),
    "utf8",
  );
  const entries = new Map<string, string>();
  let inSection = false;
  for (const raw of account.split(/\r?\n/)) {
    const line = raw.trim();
    if (line.startsWith("[")) {
      inSection = line === "[/Script/Dominonline.DominonlineAccountSettings]";
    } else if (inSection) {
      const entry = line.match(/^(SupabaseUrl|PublishableKey)=(.*)$/);
      if (entry) {
        const value = entry[2].trim();
        entries.set(
          entry[1],
          value.startsWith('"') && value.endsWith('"')
            ? value.slice(1, -1)
            : value,
        );
      }
    }
  }
  const iniUrl = entries.get("SupabaseUrl"),
    iniKey = entries.get("PublishableKey");
  const ids: unknown = approved.PILOT_ALLOWLIST;
  if (
    cfg.name !== "dominonline-secure-pilot" ||
    cfg.vars?.SUPABASE_URL !== PROJECT_URL ||
    cfg.vars?.PILOT_ENABLED !== undefined ||
    approved.PILOT_ENABLED !== "false" ||
    approved.authorizedByUser !== true ||
    iniUrl !== PROJECT_URL ||
    !iniKey?.startsWith("sb_publishable_") ||
    cfg.vars?.SUPABASE_PUBLISHABLE_KEY !== iniKey ||
    !Array.isArray(ids) ||
    ids.length !== 4 ||
    !ids.every((id) => typeof id === "string") ||
    createHash("sha256")
      .update([...ids].sort().join("\n"))
      .digest("hex") !== APPROVED_IDS_HASH
  )
    throw Error("configuration_invalid");
  return {
    auth: { SUPABASE_URL: PROJECT_URL, SUPABASE_PUBLISHABLE_KEY: iniKey },
    approved: ids,
  };
}

async function readAuthBody(
  response: Response,
): Promise<Record<string, unknown>> {
  if (!response.headers.get("content-type")?.includes("application/json"))
    throw Error("auth_response_invalid");
  const reader = response.body?.getReader();
  if (!reader) throw Error("auth_response_invalid");
  const chunks: Uint8Array[] = [];
  let length = 0;
  try {
    while (true) {
      const { done, value } = await reader.read();
      if (done) break;
      chunks.push(value);
      length += value.length;
      if (length > 65536) throw Error("auth_response_invalid");
    }
    const all = Buffer.concat(chunks);
    try {
      const result: unknown = JSON.parse(all.toString("utf8"));
      if (!result || typeof result !== "object" || Array.isArray(result))
        throw Error("auth_response_invalid");
      return result as Record<string, unknown>;
    } finally {
      all.fill(0);
    }
  } finally {
    for (const chunk of chunks) chunk.fill(0);
    await reader.cancel().catch(() => {});
  }
}

export async function verifyLogin(
  credentials: { email: string; password: string },
  config: Config,
): Promise<Report> {
  const report = blocked("credential_transport_invalid");
  let token = "";
  let body: Record<string, unknown> = {};
  try {
    if (
      config.auth.SUPABASE_URL !== PROJECT_URL ||
      !config.auth.SUPABASE_PUBLISHABLE_KEY.startsWith("sb_publishable_")
    ) {
      report.reason = "configuration_invalid";
      return report;
    }
    if (
      typeof credentials.email !== "string" ||
      typeof credentials.password !== "string"
    )
      return report;
    if (
      credentials.email.length > 320 ||
      !/^[^\s@]+@[^\s@]+\.[^\s@]+$/.test(credentials.email)
    ) {
      report.reason = "email_format_invalid";
      return report;
    }
    if (!credentials.password || credentials.password.length > 1024) {
      report.reason = "password_input_invalid";
      return report;
    }
    let response: Response;
    try {
      // Exactly one normal login. No retry, signup, refresh, RPC or admin API.
      report.authRequestSent = true;
      response = await fetch(
        `${PROJECT_URL}/auth/v1/token?grant_type=password`,
        {
          method: "POST",
          headers: {
            apikey: config.auth.SUPABASE_PUBLISHABLE_KEY,
            "content-type": "application/json",
            accept: "application/json",
          },
          body: JSON.stringify(credentials),
          redirect: "error",
          signal: AbortSignal.timeout(15000),
        },
      );
    } catch {
      report.reason = "auth_unavailable";
      return report;
    } finally {
      credentials.email = "";
      credentials.password = "";
    }
    if (!response.ok) {
      // Never parse or echo server error bodies; CAPTCHA/provider/MFA needs an
      // independently supported flow, never a workaround or automated retries.
      await response.body?.cancel();
      report.reason =
        response.status === 429 || response.status >= 500
          ? "auth_unavailable"
          : "login_rejected_or_additional_auth_required";
      return report;
    }
    body = await readAuthBody(response);
    // Discard the refresh token immediately; no persistence or auto refresh.
    delete body.refresh_token;
    const user = body.user as
      { id?: unknown; is_anonymous?: unknown; factors?: unknown } | undefined;
    if (
      typeof body.access_token !== "string" ||
      body.access_token.length > 8192 ||
      body.token_type !== "bearer" ||
      !user ||
      typeof user.id !== "string" ||
      user.is_anonymous === true
    ) {
      report.reason = "auth_response_invalid";
      return report;
    }
    token = body.access_token;
    delete body.access_token;
    report.authExchange = "PASS";
    if (
      Array.isArray(user.factors) &&
      user.factors.some((f) => f && f.status === "verified")
    ) {
      report.reason = "mfa_required";
      return report;
    }
    let header;
    try {
      header = decodeProtectedHeader(token);
    } catch {
      report.status = "FAIL";
      report.reason = "jwt_rejected";
      return report;
    }
    if (header.alg !== "ES256") {
      report.reason = "es256_required";
      return report;
    }
    report.realJwtTested = true;
    let identity;
    try {
      // The SAME verifier used by Worker; official URL, no test key override.
      identity = await verifyToken(token, config.auth);
    } catch (error) {
      report.status =
        error instanceof Error && error.message === "auth_unavailable"
          ? "BLOCKED"
          : "FAIL";
      report.reason =
        report.status === "BLOCKED" ? "auth_unavailable" : "jwt_rejected";
      return report;
    }
    for (const field of [
      "es256Signature",
      "officialJwks",
      "issuer",
      "audience",
      "expiration",
      "kid",
    ] as const)
      report[field] = "PASS";
    report.recordedKidMatched = header.kid === RECORDED_KID;
    if (identity.userId !== user.id) {
      report.status = "FAIL";
      report.reason = "identity_mismatch";
      return report;
    }
    report.approvedSlot = config.approved.indexOf(identity.userId) + 1;
    report.allowlist = report.approvedSlot > 0 ? "PASS" : "FAIL";
    report.status = report.allowlist;
    report.reason =
      report.status === "PASS" ? "verified" : "identity_not_allowlisted";
    return report;
  } catch {
    report.status = "BLOCKED";
    report.reason = "auth_response_invalid";
    return report;
  } finally {
    credentials.email = "";
    credentials.password = "";
    token = "";
    for (const key of Object.keys(body)) delete body[key];
  }
}

export function decodeCredentialInput(buffer: Uint8Array): {
  email: string;
  password: string;
} {
  if (buffer.length > 16384) throw Error("credential_input_too_large");
  let credentials;
  try {
    // Strict UTF-8 rejects damaged code-page input; the decoder also consumes one
    // leading UTF-8 BOM for compatibility with the previous PowerShell writer.
    credentials = JSON.parse(
      new TextDecoder("utf-8", { fatal: true }).decode(buffer),
    );
  } catch {
    throw Error("credential_transport_invalid");
  }
  if (
    !credentials ||
    Array.isArray(credentials) ||
    Object.keys(credentials).length !== 2 ||
    typeof credentials.email !== "string" ||
    typeof credentials.password !== "string"
  )
    throw Error("credential_transport_invalid");
  return credentials;
}

async function main(): Promise<Report> {
  if (process.argv.length !== 2 || process.stdin.isTTY)
    return blocked("interactive_login_required");
  let config: Config;
  try {
    config = loadConfig();
  } catch {
    return blocked("configuration_invalid");
  }
  const chunks: Buffer[] = [];
  let total = 0;
  try {
    for await (const value of process.stdin) {
      const chunk = Buffer.from(value);
      chunks.push(chunk);
      total += chunk.length;
      if (total > 16384) return blocked("credential_input_too_large");
    }
    const buffer = Buffer.concat(chunks);
    try {
      return await verifyLogin(decodeCredentialInput(buffer), config);
    } finally {
      buffer.fill(0);
    }
  } catch (error) {
    return blocked(
      error instanceof Error && error.message === "credential_input_too_large"
        ? "credential_input_too_large"
        : "credential_transport_invalid",
    );
  } finally {
    chunks.forEach((chunk) => chunk.fill(0));
  }
}
if (
  process.argv[1] &&
  resolve(process.argv[1]) === fileURLToPath(import.meta.url)
) {
  process.on("uncaughtException", () => {
    process.stdout.write(JSON.stringify(blocked("auth_unavailable")) + "\n");
    process.exit(2);
  });
  process.on("unhandledRejection", () => {
    process.stdout.write(JSON.stringify(blocked("auth_unavailable")) + "\n");
    process.exit(2);
  });
  const report = await main();
  process.stdout.write(JSON.stringify(report) + "\n");
  process.exitCode =
    report.status === "PASS" ? 0 : report.status === "FAIL" ? 1 : 2;
}
