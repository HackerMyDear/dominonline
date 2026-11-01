import test from "node:test";
import assert from "node:assert/strict";
import { SignJWT, jwtVerify, generateKeyPair, exportJWK } from "jose";
import { verifyToken } from "../src/auth/SupabaseTokenVerifier";
import { parseEnvelope, readLimited } from "../src/protocol/validation";
const url = "https://auth-test.supabase.co",
  issuer = `${url}/auth/v1`,
  secret = new TextEncoder().encode("isolated-test-secret-32-bytes-only-000");
const user = "00000000-0000-4000-8000-000000000001";
async function signed(override: Record<string, unknown> = {}) {
  const p = { sub: user, role: "authenticated", ...override };
  return new SignJWT(p)
    .setProtectedHeader({ alg: "HS256" })
    .setIssuer(issuer)
    .setAudience("authenticated")
    .setIssuedAt()
    .setExpirationTime("1h")
    .sign(secret);
}
test("legacy Supabase /user verification accepts only signed authenticated identities", async () => {
  const original = globalThis.fetch;
  let calls = 0;
  globalThis.fetch = (async (input: RequestInfo | URL, init?: RequestInit) => {
    calls++;
    assert.equal(String(input), `${issuer}/user`);
    try {
      const token = String(
        init?.headers &&
          ("Authorization" in init.headers
            ? (init.headers as any).Authorization
            : ""),
      );
      const verified = await jwtVerify(token.slice(7), secret, {
        issuer,
        audience: "authenticated",
      });
      return new Response(JSON.stringify({ id: verified.payload.sub }), {
        status: 200,
      });
    } catch {
      return new Response("", { status: 401 });
    }
  }) as typeof fetch;
  try {
    const valid = await signed();
    assert.equal(
      (
        await verifyToken(valid, {
          SUPABASE_URL: url,
          SUPABASE_PUBLISHABLE_KEY: "test-public",
        })
      ).userId,
      user,
    );
    const parts = valid.split(".");
    parts[2] = (parts[2][0] === "A" ? "B" : "A") + parts[2].slice(1);
    await assert.rejects(
      verifyToken(parts.join("."), {
        SUPABASE_URL: url,
        SUPABASE_PUBLISHABLE_KEY: "test-public",
      }),
    );
    await assert.rejects(
      verifyToken(await signed({ role: "anon" }), {
        SUPABASE_URL: url,
        SUPABASE_PUBLISHABLE_KEY: "test-public",
      }),
    );
    await assert.rejects(
      verifyToken(
        await signed({ sub: "00000000-0000-4000-8000-000000000002" }),
        { SUPABASE_URL: url, SUPABASE_PUBLISHABLE_KEY: "test-public" },
        Date.now() + 7200000,
      ),
    );
    assert(calls >= 4);
  } finally {
    globalThis.fetch = original;
  }
});
test("malformed protocol and oversized body rejected", async () => {
  assert.throws(() =>
    parseEnvelope({
      v: 1,
      type: "action",
      moveId: "12345678",
      expectedVersion: 0,
      action: { type: "play_tile", tileId: 1, side: "wrong" },
    }),
  );
  assert.throws(() =>
    parseEnvelope({
      v: 1,
      type: "action",
      moveId: "12345678",
      expectedVersion: -1,
      action: { type: "pass_turn" },
    }),
  );
  await assert.rejects(
    readLimited(
      new Request("https://local", { method: "POST", body: "x".repeat(4097) }),
    ),
    /message_too_large/,
  );
});
test("ES256 and RS256 JWKS signatures and issuer/audience/role/expiry checks", async () => {
  const original = globalThis.fetch;
  try {
    for (const alg of ["ES256", "RS256"] as const) {
      const { publicKey, privateKey } = await generateKeyPair(alg),
        jwk = { ...(await exportJWK(publicKey)), kid: "phase2", alg };
      const url = `https://${alg.toLowerCase()}-phase2.supabase.co`,
        iss = url + "/auth/v1",
        env = { SUPABASE_URL: url, SUPABASE_PUBLISHABLE_KEY: "test-public" };
      globalThis.fetch = (async () =>
        new Response(JSON.stringify({ keys: [jwk] }), {
          headers: { "content-type": "application/json" },
        })) as typeof fetch;
      const make = (claims: Record<string, any> = {}) =>
        new SignJWT({
          sub: user,
          role: "authenticated",
          iss,
          aud: "authenticated",
          exp: Math.floor(Date.now() / 1000) + 60,
          ...claims,
        })
          .setProtectedHeader({ alg, kid: "phase2" })
          .sign(privateKey);
      const token = await make();
      assert.equal((await verifyToken(token, env)).userId, user);
      for (const claims of [
        { iss: "https://wrong.invalid/auth/v1" },
        { aud: "anon" },
        { role: "anon" },
        { exp: 1 },
        { exp: undefined },
        { nbf: Math.floor(Date.now() / 1000) + 3600 },
      ])
        await assert.rejects(verifyToken(await make(claims), env));
      const parts = token.split(".");
      parts[2] = (parts[2][0] === "A" ? "B" : "A") + parts[2].slice(1);
      await assert.rejects(verifyToken(parts.join("."), env));
    }
  } finally {
    globalThis.fetch = original;
  }
});
test("legacy claims fail closed and Auth outages are distinct from invalid credentials", async () => {
  const original = globalThis.fetch,
    env = { SUPABASE_URL: url, SUPABASE_PUBLISHABLE_KEY: "test-public" };
  try {
    globalThis.fetch = (async () =>
      new Response(JSON.stringify({ id: user }))) as typeof fetch;
    for (const claims of [
      { exp: "not-a-date" },
      { exp: undefined },
      { aud: "anon" },
      { iss: "https://wrong.invalid/auth/v1" },
      { nbf: Math.floor(Date.now() / 1000) + 3600 },
    ]) {
      const token = await new SignJWT({
        sub: user,
        role: "authenticated",
        iss: issuer,
        aud: "authenticated",
        exp: Math.floor(Date.now() / 1000) + 60,
        ...claims,
      } as any)
        .setProtectedHeader({ alg: "HS256" })
        .sign(secret);
      await assert.rejects(verifyToken(token, env), /invalid_token/);
    }
    globalThis.fetch = (async () =>
      new Response("", { status: 503 })) as typeof fetch;
    await assert.rejects(verifyToken(await signed(), env), /auth_unavailable/);
    globalThis.fetch = (async () => {
      throw Error("isolated network failure");
    }) as typeof fetch;
    await assert.rejects(verifyToken(await signed(), env), /auth_unavailable/);
  } finally {
    globalThis.fetch = original;
  }
});

test("asymmetric JWT requires a trusted JWKS kid and ignores token-supplied key URLs", async () => {
  const original = globalThis.fetch;
  const base = "https://kid-selection-test.supabase.co",
    issuer = `${base}/auth/v1`,
    env = { SUPABASE_URL: base, SUPABASE_PUBLISHABLE_KEY: "test-public" };
  const first = await generateKeyPair("ES256"),
    rotated = await generateKeyPair("ES256"),
    attacker = await generateKeyPair("ES256");
  const keys = await Promise.all(
    [first, rotated].map(async (pair, i) => ({
      ...(await exportJWK(pair.publicKey)),
      alg: "ES256",
      kid: `trusted-${i}`,
    })),
  );
  let requests = 0;
  globalThis.fetch = (async (input: RequestInfo | URL) => {
    requests++;
    assert.equal(String(input), `${issuer}/.well-known/jwks.json`);
    return new Response(JSON.stringify({ keys }), {
      headers: { "content-type": "application/json" },
    });
  }) as typeof fetch;
  const make = (
    kid: string | undefined,
    privateKey = first.privateKey,
    extra: Record<string, unknown> = {},
  ) =>
    new SignJWT({ sub: user, role: "authenticated" })
      .setProtectedHeader({
        alg: "ES256",
        ...(kid === undefined ? {} : { kid }),
        ...extra,
      })
      .setIssuer(issuer)
      .setAudience("authenticated")
      .setExpirationTime("1h")
      .sign(privateKey);
  try {
    for (const kid of [undefined, "", "   "])
      await assert.rejects(verifyToken(await make(kid), env), /invalid_token/);
    assert.equal(requests, 0);
    assert.equal(
      (await verifyToken(await make("trusted-0"), env)).userId,
      user,
    );
    assert.equal(
      (await verifyToken(await make("trusted-1", rotated.privateKey), env))
        .userId,
      user,
    );
    await assert.rejects(
      verifyToken(await make("unknown-kid"), env),
      /invalid_token/,
    );
    await assert.rejects(
      verifyToken(
        await make("trusted-0", attacker.privateKey, {
          jku: "https://attacker.invalid/jwks.json",
          jwk: await exportJWK(attacker.publicKey),
        }),
        env,
      ),
      /invalid_token/,
    );
    assert.equal(requests, 1);
  } finally {
    globalThis.fetch = original;
  }
});

test("ES256 JWKS outage fails closed without falling back to legacy Auth", async () => {
  const original = globalThis.fetch;
  const base = "https://jwks-outage-test.supabase.co",
    issuer = `${base}/auth/v1`,
    env = { SUPABASE_URL: base, SUPABASE_PUBLISHABLE_KEY: "test-public" };
  const { privateKey } = await generateKeyPair("ES256");
  const token = await new SignJWT({ sub: user, role: "authenticated" })
    .setProtectedHeader({ alg: "ES256", kid: "unavailable-key" })
    .setIssuer(issuer)
    .setAudience("authenticated")
    .setExpirationTime("1h")
    .sign(privateKey);
  let requests = 0;
  globalThis.fetch = (async (input: RequestInfo | URL) => {
    requests++;
    assert.equal(String(input), `${issuer}/.well-known/jwks.json`);
    return new Response("", { status: 503 });
  }) as typeof fetch;
  try {
    await assert.rejects(verifyToken(token, env), /auth_unavailable/);
    assert.equal(requests, 1);
  } finally {
    globalThis.fetch = original;
  }
});

test("previous HS256 tokens require Auth acceptance and revoked tokens fail closed", async () => {
  const original = globalThis.fetch,
    env = { SUPABASE_URL: url, SUPABASE_PUBLISHABLE_KEY: "test-public" },
    token = await signed();
  let status = 200,
    returnedUser = user,
    requests = 0;
  globalThis.fetch = (async (input: RequestInfo | URL, init?: RequestInit) => {
    requests++;
    assert.equal(String(input), `${issuer}/user`);
    const headers = new Headers(init?.headers);
    assert.equal(headers.get("apikey"), env.SUPABASE_PUBLISHABLE_KEY);
    assert.equal(headers.get("Authorization"), `Bearer ${token}`);
    assert.equal(init?.redirect, "error");
    return new Response(JSON.stringify({ id: returnedUser }), { status });
  }) as typeof fetch;
  try {
    assert.equal((await verifyToken(token, env)).userId, user);
    returnedUser = "00000000-0000-4000-8000-000000000002";
    await assert.rejects(verifyToken(token, env), /invalid_token/);
    status = 401;
    await assert.rejects(verifyToken(token, env), /invalid_token/);
    for (status of [429, 503])
      await assert.rejects(verifyToken(token, env), /auth_unavailable/);
    assert.equal(requests, 5);
  } finally {
    globalThis.fetch = original;
  }
});
