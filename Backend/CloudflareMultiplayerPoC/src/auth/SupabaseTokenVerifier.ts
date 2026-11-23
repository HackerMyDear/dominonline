import {
  createRemoteJWKSet,
  decodeProtectedHeader,
  jwtVerify,
  decodeJwt,
} from "jose";

export type AuthIdentity = { userId: string; expiresAt: number; displayName?: string; anonymous?: boolean };
export type AuthEnv = {
  SUPABASE_URL: string;
  SUPABASE_PUBLISHABLE_KEY: string;
};
const jwks = new Map<string, ReturnType<typeof createRemoteJWKSet>>();
export async function verifyToken(
  token: string,
  env: AuthEnv,
  now?: number,
): Promise<AuthIdentity> {
  if (token.length > 8192 || token.split(".").length !== 3)
    throw Error("invalid_token");
  let base: URL;
  try {
    base = new URL(env.SUPABASE_URL);
  } catch {
    throw Error("invalid_auth_config");
  }
  if (
    base.protocol !== "https:" ||
    base.pathname !== "/" ||
    base.username ||
    base.password ||
    base.search ||
    base.hash
  )
    throw Error("invalid_auth_config");
  const issuer = `${base.origin}/auth/v1`,
    header = decodeProtectedHeader(token);
  let payload;
  if (header.alg === "ES256" || header.alg === "RS256") {
    // Require explicit key selection even when JWKS advertises only one key.
    // Trust keys from the project's JWKS, allowing normal signing-key rotation.
    if (typeof header.kid !== "string" || header.kid.trim().length === 0)
      throw Error("invalid_token");
    let key = jwks.get(issuer);
    if (!key) {
      key = createRemoteJWKSet(new URL(`${issuer}/.well-known/jwks.json`), {
        cacheMaxAge: 600000,
      });
      jwks.set(issuer, key);
    }
    try {
      payload = (
        await jwtVerify(token, key, {
          issuer,
          audience: "authenticated",
          algorithms: ["ES256", "RS256"],
          ...(now === undefined ? {} : { currentDate: new Date(now) }),
        })
      ).payload;
    } catch (e) {
      const code = (e as { code?: string }).code ?? "";
      if (
        code.startsWith("ERR_JWT") ||
        code.startsWith("ERR_JWS") ||
        [
          "ERR_JWS_SIGNATURE_VERIFICATION_FAILED",
          "ERR_JOSE_ALG_NOT_ALLOWED",
          "ERR_JWKS_NO_MATCHING_KEY",
        ].includes(code)
      )
        throw Error("invalid_token");
      throw Error("auth_unavailable");
    }
  } else if (header.alg === "HS256") {
    // Previous HS256 tokens may remain valid during signing-key rotation.
    // Only Auth /user may validate them; failed JWKS checks never fall back here.
    let response: Response;
    try {
      response = await fetch(`${issuer}/user`, {
        headers: {
          apikey: env.SUPABASE_PUBLISHABLE_KEY,
          Authorization: `Bearer ${token}`,
        },
        signal: AbortSignal.timeout(5000),
        redirect: "error",
      });
    } catch {
      throw Error("auth_unavailable");
    }
    if (response.status === 429 || response.status >= 500)
      throw Error("auth_unavailable");
    if (!response.ok) throw Error("invalid_token");
    let user: { id?: string };
    try {
      user = (await response.json()) as { id?: string };
    } catch {
      throw Error("auth_unavailable");
    }
    payload = decodeJwt(token);
    if (user.id !== payload.sub) throw Error("invalid_token");
  } else throw Error("invalid_token");
  const checkedAt = now ?? Date.now();
  if (
    payload.iss !== issuer ||
    payload.aud !== "authenticated" ||
    payload.role !== "authenticated" ||
    typeof payload.sub !== "string" ||
    !/^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i.test(
      payload.sub,
    ) ||
    typeof payload.exp !== "number" ||
    !Number.isSafeInteger(payload.exp) ||
    !Number.isSafeInteger(payload.exp * 1000) ||
    payload.exp * 1000 <= checkedAt ||
    (payload.nbf !== undefined &&
      (typeof payload.nbf !== "number" ||
        !Number.isSafeInteger(payload.nbf) ||
        payload.nbf * 1000 > checkedAt))
  )
    throw Error("invalid_token");
  const metadata=payload.user_metadata as Record<string,unknown>|undefined;
  const rawName=metadata?.display_name??metadata?.username;
  const displayName=typeof rawName==="string"?rawName.replace(/[\p{C}]/gu," ").trim().slice(0,32):"";
  return { userId: payload.sub, expiresAt: payload.exp * 1000, ...(payload.is_anonymous === true ? { anonymous: true } : {}), ...(displayName?{displayName}:{}) };
}
export function bearer(request: Request): string {
  const h = request.headers.get("Authorization");
  if (!h || !/^Bearer [^\s]+$/.test(h)) throw Error("unauthenticated");
  return h.slice(7);
}
