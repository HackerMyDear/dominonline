// AdMob rewarded-ad server-side verification (SSV) callback (ADS_PLAN.md).
// Google calls GET /ads/admob-ssv?...&signature=...&key_id=... after a player earns a reward.
// The query string is signed with ECDSA P-256 / SHA-256 by one of Google's published keys.
// Only a valid signature reaches Supabase, where confirm_ad_reward decides the coins from its
// own ladder; the callback's reward_amount is never used. Off unless ADMOB_SSV is "on", so a
// deployment without it behaves exactly as before. Without the service key the route still answers
// AdMob's signed verify-URL probe, and asks Google to retry real grants until the key is set.

export type AdsEnv = {
  ADMOB_SSV?: string;
  /** Optional comma-separated rewarded ad unit ids ("ca-app-pub-x/123" or "123"). */
  ADMOB_REWARDED_AD_UNITS?: string;
  SUPABASE_URL?: string;
  SUPABASE_SERVICE_ROLE_KEY?: string;
};

export const ADMOB_KEYS_URL = "https://www.gstatic.com/admob/reward/verifier-keys.json";
const KEY_CACHE_MS = 24 * 60 * 60 * 1000;
const KEY_REFETCH_MIN_MS = 60 * 1000;
const UUID = /^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i;

type KeyCache = { at: number; keys: Map<string, CryptoKey> };
let keyCache: KeyCache | null = null;
let lastForcedFetch = Number.NEGATIVE_INFINITY;

/** Tests start from an empty key cache. */
export function resetAdMobKeyCacheForTest(): void {
  keyCache = null;
  lastForcedFetch = Number.NEGATIVE_INFINITY;
}

export function ssvEnabled(env: AdsEnv): boolean {
  return env.ADMOB_SSV === "on";
}

function storeConfigured(env: AdsEnv): boolean {
  return !!env.SUPABASE_URL && !!env.SUPABASE_SERVICE_ROLE_KEY;
}

export type SignedQuery = { message: string; params: URLSearchParams; signature: string; keyId: string };

/** The signed message is the raw query string before "&signature="; signature and key_id come last. */
export function splitSignedQuery(rawUrl: string): SignedQuery | null {
  const start = rawUrl.indexOf("?");
  if (start < 0) return null;
  const hash = rawUrl.indexOf("#", start);
  const query = rawUrl.slice(start + 1, hash < 0 ? undefined : hash);
  const at = query.indexOf("&signature=");
  if (at <= 0) return null;
  const params = new URLSearchParams(query);
  const signature = params.get("signature") ?? "";
  const keyId = params.get("key_id") ?? "";
  if (!signature || !/^\d{1,20}$/.test(keyId)) return null;
  return { message: query.slice(0, at), params, signature, keyId };
}

export function base64UrlToBytes(value: string): Uint8Array<ArrayBuffer> | null {
  if (!/^[A-Za-z0-9_\-+/]*={0,2}$/.test(value)) return null;
  const normal = value.replace(/-/g, "+").replace(/_/g, "/");
  const padded = normal + "=".repeat((4 - (normal.length % 4)) % 4);
  try {
    const binary = atob(padded);
    const bytes = new Uint8Array(binary.length);
    for (let i = 0; i < binary.length; i++) bytes[i] = binary.charCodeAt(i);
    return bytes;
  } catch {
    return null;
  }
}

/** DER SEQUENCE { INTEGER r, INTEGER s } to the 64-byte r||s form WebCrypto verifies. */
export function derToRawSignature(der: Uint8Array): Uint8Array<ArrayBuffer> | null {
  let offset = 0;
  if (der[offset++] !== 0x30) return null;
  let length = der[offset++];
  if (length === 0x81) length = der[offset++];
  else if (length > 0x80) return null;
  if (length !== der.length - offset) return null;
  const raw = new Uint8Array(64);
  for (let part = 0; part < 2; part++) {
    if (der[offset++] !== 0x02) return null;
    const size = der[offset++];
    if (!size || size > 33 || offset + size > der.length) return null;
    let value = der.subarray(offset, offset + size);
    offset += size;
    while (value.length > 32 && value[0] === 0) value = value.subarray(1);
    if (value.length > 32) return null;
    raw.set(value, part * 32 + (32 - value.length));
  }
  return offset === der.length ? raw : null;
}

async function loadKeys(fetchImpl: typeof fetch, now: number, force: boolean): Promise<Map<string, CryptoKey>> {
  // An unknown key id may fetch again, at most once a minute, so random ids cannot flood Google.
  if (keyCache && now - keyCache.at < KEY_CACHE_MS && (!force || now - lastForcedFetch < KEY_REFETCH_MIN_MS))
    return keyCache.keys;
  if (force) lastForcedFetch = now;
  const response = await fetchImpl(ADMOB_KEYS_URL, { headers: { accept: "application/json" } });
  if (!response.ok) throw new Error("admob_keys_unavailable");
  const body = (await response.json()) as { keys?: { keyId?: number | string; base64?: string }[] };
  const keys = new Map<string, CryptoKey>();
  for (const entry of body.keys ?? []) {
    const der = entry.base64 ? base64UrlToBytes(entry.base64) : null;
    if (entry.keyId === undefined || !der) continue;
    try {
      keys.set(
        String(entry.keyId),
        await crypto.subtle.importKey("spki", der, { name: "ECDSA", namedCurve: "P-256" }, false, ["verify"]),
      );
    } catch {
      // Skip a key this runtime cannot read; the others still verify.
    }
  }
  if (!keys.size) throw new Error("admob_keys_unavailable");
  keyCache = { at: now, keys };
  return keys;
}

export type SsvVerdict = { ok: true; params: URLSearchParams } | { ok: false; reason: "malformed" | "unknown_key" | "bad_signature" };

/** Verifies Google's signature over the raw query string. Throws only when Google's keys cannot be fetched. */
export async function verifySsv(rawUrl: string, fetchImpl: typeof fetch = fetch, now = Date.now()): Promise<SsvVerdict> {
  const signed = splitSignedQuery(rawUrl);
  const der = signed ? base64UrlToBytes(signed.signature) : null;
  const signature = der ? derToRawSignature(der) : null;
  if (!signed || !signature) return { ok: false, reason: "malformed" };
  let key = (await loadKeys(fetchImpl, now, false)).get(signed.keyId);
  // Google rotates keys: look again once for an id we have not seen.
  if (!key) key = (await loadKeys(fetchImpl, now, true)).get(signed.keyId);
  if (!key) return { ok: false, reason: "unknown_key" };
  const valid = await crypto.subtle.verify(
    { name: "ECDSA", hash: "SHA-256" },
    key,
    signature,
    new TextEncoder().encode(signed.message),
  );
  return valid ? { ok: true, params: signed.params } : { ok: false, reason: "bad_signature" };
}

function unitSuffix(unit: string): string {
  const trimmed = unit.trim();
  const slash = trimmed.lastIndexOf("/");
  return slash < 0 ? trimmed : trimmed.slice(slash + 1);
}

// Legacy service_role keys are JWTs and go in both headers. The newer `sb_secret_...` keys are
// not JWTs: Supabase accepts them only in `apikey` and refuses them as a Bearer token.
export function serviceHeaders(key: string): Record<string, string> {
  const headers: Record<string, string> = { apikey: key, "content-type": "application/json" };
  if (key.startsWith("eyJ")) headers.authorization = `Bearer ${key}`;
  return headers;
}

// Logs the failing step and upstream status only; never the key or callback parameters.
const unavailable = (error: string, detail: Record<string, unknown> = {}) => {
  console.warn(JSON.stringify({ admob_ssv: error, ...detail }));
  return reply({ error }, 503);
};

const reply = (body: unknown, status = 200) =>
  new Response(JSON.stringify(body), { status, headers: { "content-type": "application/json", "cache-control": "no-store" } });

export async function handleAdMobSsv(request: Request, env: AdsEnv, fetchImpl: typeof fetch = fetch): Promise<Response> {
  if (!ssvEnabled(env)) return reply({ error: "not_found" }, 404);
  if (request.method !== "GET") return reply({ error: "method_not_allowed" }, 405);
  let verdict: SsvVerdict;
  try {
    verdict = await verifySsv(request.url, fetchImpl);
  } catch {
    return unavailable("verifier_unavailable");
  }
  if (!verdict.ok) return reply({ error: verdict.reason }, 403);

  const params = verdict.params;
  const grant = params.get("custom_data") ?? "";
  const user = params.get("user_id") ?? "";
  const transaction = params.get("transaction_id") ?? "";
  const adUnit = params.get("ad_unit") ?? "";
  // The AdMob console's "verify URL" test carries no grant: acknowledge it and pay nothing.
  if (!UUID.test(grant) || !UUID.test(user) || !/^[\x21-\x7e]{1,128}$/.test(transaction))
    return reply({ ok: true, ignored: "no_grant" });
  const allowed = (env.ADMOB_REWARDED_AD_UNITS ?? "").split(",").map(unitSuffix).filter(Boolean);
  if (allowed.length && !allowed.includes(unitSuffix(adUnit))) return reply({ ok: true, ignored: "ad_unit" });
  if (!storeConfigured(env)) return unavailable("store_unavailable", { step: "config" });

  let response: Response;
  try {
    response = await fetchImpl(new URL("/rest/v1/rpc/confirm_ad_reward", env.SUPABASE_URL), {
      method: "POST",
      headers: serviceHeaders(env.SUPABASE_SERVICE_ROLE_KEY!),
      body: JSON.stringify({
        p_grant: grant.toLowerCase(),
        p_user: user.toLowerCase(),
        p_transaction: transaction,
        p_ad_unit: adUnit && adUnit.length <= 128 ? adUnit : null,
      }),
    });
  } catch {
    return unavailable("store_unavailable", { step: "fetch" });
  }
  if (!response.ok)
    return unavailable("store_unavailable", {
      step: "rpc",
      status: response.status,
      code: ((await response.json().catch(() => null)) as { code?: string } | null)?.code ?? null,
    });
  const body = (await response.json().catch(() => null)) as { result?: string } | null;
  if (!body?.result) return unavailable("store_unavailable", { step: "body" });
  // Every decided outcome is final for Google, including duplicates and refusals.
  return reply({ ok: true, result: body.result });
}
