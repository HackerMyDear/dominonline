// In-memory fixtures only. Every external request is intercepted and constrained.
import assert from "node:assert/strict";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { generateKeyPair, exportJWK, SignJWT } from "jose";
import {
  loadConfig,
  verifyLogin,
  PROJECT_URL,
  decodeCredentialInput,
} from "./verify-pilot-login.ts";

if (process.argv[2] === "--inspect-pipe-fixture") {
  // Inspector is test-only: consumes synthetic stdin, never invokes Auth.
  globalThis.fetch = async () => {
    throw Error("Network forbidden");
  };
  const chunks = [];
  try {
    for await (const chunk of process.stdin) chunks.push(chunk);
    const buffer = Buffer.concat(chunks);
    const expected =
      " " + String.fromCodePoint(0x0259, 0x015f, 0x0416, 0x1f512) + '$`"\\ ';
    let legacyJsonParsed = false;
    try {
      JSON.parse(buffer.toString("utf8"));
      legacyJsonParsed = true;
    } catch {}
    const value = decodeCredentialInput(buffer);
    console.log(
      JSON.stringify({
        fixtureOnly: true,
        utf8Bom: buffer[0] === 239 && buffer[1] === 187 && buffer[2] === 191,
        legacyJsonParsed,
        strictDecoderRoundTrip:
          value.email === "fixture@example.invalid" &&
          value.password === expected,
      }),
    );
    value.email = "";
    value.password = "";
    buffer.fill(0);
  } catch {
    console.log(
      JSON.stringify({ fixtureOnly: true, strictDecoderRoundTrip: false }),
    );
    process.exitCode = 1;
  } finally {
    chunks.forEach((c) => c.fill(0));
  }
  process.exit(process.exitCode ?? 0);
}

const results = [];
let stage = "configuration";
const originalFetch = globalThis.fetch;
try {
  const config = loadConfig();
  const pair = await generateKeyPair("ES256");
  const kid = "34eef361-356e-42a0-b73a-25bfa956bce0";
  const jwk = { ...(await exportJWK(pair.publicKey)), alg: "ES256", kid };
  const make = (claims = {}, header = {}) =>
    new SignJWT({
      sub: config.approved[0],
      role: "authenticated",
      iss: `${PROJECT_URL}/auth/v1`,
      aud: "authenticated",
      exp: Math.floor(Date.now() / 1000) + 3600,
      ...claims,
    })
      .setProtectedHeader({ alg: "ES256", kid, ...header })
      .sign(pair.privateKey);
  const valid = await make();
  const parts = valid.split(".");
  parts[2] = (parts[2][0] === "A" ? "B" : "A") + parts[2].slice(1);
  const stranger = "00000000-0000-4000-8000-000000000099";
  const cases = [
    { name: "valid", token: valid, expected: "PASS", reason: "verified" },
    {
      name: "unauthorized",
      token: await make({ sub: stranger }),
      user: stranger,
      expected: "FAIL",
      reason: "identity_not_allowlisted",
    },
    {
      name: "expired",
      token: await make({ exp: 1 }),
      expected: "FAIL",
      reason: "jwt_rejected",
    },
    {
      name: "malformed",
      token: "fixture-not-a-jwt",
      expected: "FAIL",
      reason: "jwt_rejected",
    },
    {
      name: "signature_tampered",
      token: parts.join("."),
      expected: "FAIL",
      reason: "jwt_rejected",
    },
    {
      name: "wrong_issuer",
      token: await make({ iss: "https://wrong.invalid/auth/v1" }),
      expected: "FAIL",
      reason: "jwt_rejected",
    },
    {
      name: "wrong_audience",
      token: await make({ aud: "anon" }),
      expected: "FAIL",
      reason: "jwt_rejected",
    },
    {
      name: "wrong_role",
      token: await make({ role: "anon" }),
      expected: "FAIL",
      reason: "jwt_rejected",
    },
    {
      name: "missing_kid",
      token: await make({}, { kid: undefined }),
      expected: "FAIL",
      reason: "jwt_rejected",
    },
    {
      name: "unknown_kid",
      token: await make({}, { kid: "unknown-fixture" }),
      expected: "FAIL",
      reason: "jwt_rejected",
    },
    {
      name: "future_nbf",
      token: await make({ nbf: Math.floor(Date.now() / 1000) + 3600 }),
      expected: "FAIL",
      reason: "jwt_rejected",
    },
    {
      name: "auth_subject_mismatch",
      token: valid,
      user: stranger,
      expected: "FAIL",
      reason: "identity_mismatch",
    },
    {
      name: "mfa",
      token: valid,
      factors: [{ status: "verified" }],
      expected: "BLOCKED",
      reason: "mfa_required",
    },
    {
      name: "captcha_or_credentials",
      status: 400,
      expected: "BLOCKED",
      reason: "login_rejected_or_additional_auth_required",
    },
    {
      name: "rate_limit",
      status: 429,
      expected: "BLOCKED",
      reason: "auth_unavailable",
    },
    {
      name: "auth_5xx",
      status: 503,
      expected: "BLOCKED",
      reason: "auth_unavailable",
    },
    {
      name: "auth_network",
      networkError: true,
      expected: "BLOCKED",
      reason: "auth_unavailable",
    },
    {
      name: "auth_invalid_json",
      invalidJson: true,
      expected: "BLOCKED",
      reason: "auth_response_invalid",
    },
    {
      name: "oversized_response",
      oversize: true,
      expected: "BLOCKED",
      reason: "auth_response_invalid",
    },
    {
      name: "anonymous_identity",
      token: valid,
      anonymous: true,
      expected: "BLOCKED",
      reason: "auth_response_invalid",
    },
  ];
  const sentinelEmail = "fixture@example.invalid";
  const sentinelPassword = "fixture-password-never-display";
  const sentinelRefresh = "fixture-refresh-never-display";
  for (const c of cases) {
    stage = c.name;
    let logins = 0;
    globalThis.fetch = async (input, init) => {
      const url = String(input);
      if (url === `${PROJECT_URL}/auth/v1/.well-known/jwks.json`) {
        assert.equal(init?.redirect, "manual");
        return new Response(JSON.stringify({ keys: [jwk] }), {
          headers: { "content-type": "application/json" },
        });
      }
      assert.equal(url, `${PROJECT_URL}/auth/v1/token?grant_type=password`);
      logins++;
      assert.equal(init.method, "POST");
      assert.equal(init.redirect, "error");
      assert.equal(init.headers.apikey, config.auth.SUPABASE_PUBLISHABLE_KEY);
      assert.equal(init.headers.Authorization, undefined);
      assert.deepEqual(JSON.parse(init.body), {
        email: sentinelEmail,
        password: sentinelPassword,
      });
      if (c.networkError) throw Error("sensitive backend error not for output");
      if (c.status)
        return new Response("sensitive error body", { status: c.status });
      const body = c.invalidJson
        ? "invalid-sensitive-json"
        : JSON.stringify({
            access_token: c.token,
            refresh_token: sentinelRefresh,
            token_type: "bearer",
            user: {
              id: c.user ?? config.approved[0],
              factors: c.factors ?? [],
              is_anonymous: c.anonymous ?? false,
            },
            ...(c.oversize ? { extra: "x".repeat(70000) } : {}),
          });
      return new Response(body, {
        headers: { "content-type": "application/json" },
      });
    };
    const credentials = { email: sentinelEmail, password: sentinelPassword };
    const result = await verifyLogin(credentials, config);
    assert.equal(logins, 1);
    assert.deepEqual(credentials, { email: "", password: "" });
    assert.equal(result.status, c.expected);
    assert.equal(result.reason, c.reason);
    assert.equal(result.gameplayEnabled, false);
    assert.equal(result.credentialsPersisted, false);
    assert.equal(result.authRequestSent, true);
    const text = JSON.stringify(result);
    for (const secret of [
      sentinelEmail,
      sentinelPassword,
      sentinelRefresh,
      c.token,
      config.approved[0],
      stranger,
    ])
      if (secret) assert.ok(!text.includes(secret));
    if (c.name === "valid") {
      for (const field of [
        "authExchange",
        "es256Signature",
        "officialJwks",
        "issuer",
        "audience",
        "expiration",
        "kid",
        "allowlist",
      ])
        assert.equal(result[field], "PASS");
      assert.equal(result.approvedSlot, 1);
      assert.equal(result.recordedKidMatched, true);
    }
    if (c.name === "unauthorized") assert.equal(result.allowlist, "FAIL");
    results.push({ name: c.name, status: "PASS" });
  }
  stage = "invalid_input_no_network";
  globalThis.fetch = async () => {
    throw Error("No network allowed");
  };
  const invalid = await verifyLogin({ email: "bad", password: "" }, config);
  assert.equal(invalid.reason, "email_format_invalid");
  assert.equal(invalid.authRequestSent, false);
  results.push({ name: stage, status: "PASS" });
  stage = "empty_password_no_network";
  const emptyPassword = await verifyLogin(
    { email: sentinelEmail, password: "" },
    config,
  );
  assert.equal(emptyPassword.reason, "password_input_invalid");
  assert.equal(emptyPassword.authRequestSent, false);
  results.push({ name: stage, status: "PASS" });
  const json = Buffer.from(
    JSON.stringify({
      email: sentinelEmail,
      password: " " + String.fromCodePoint(0x0259, 0x1f512) + ' $`"\\ ',
    }),
  );
  for (const bom of [false, true]) {
    stage = bom ? "decode_utf8_with_bom" : "decode_utf8_no_bom";
    const value = decodeCredentialInput(
      bom ? Buffer.concat([Buffer.from([239, 187, 191]), json]) : json,
    );
    assert.deepEqual(value, JSON.parse(json.toString("utf8")));
    value.email = "";
    value.password = "";
    results.push({ name: stage, status: "PASS" });
  }
  for (const [name, input, reason] of [
    [
      "decode_invalid_utf8",
      Buffer.from([0xff, 0xfe]),
      "credential_transport_invalid",
    ],
    ["decode_invalid_json", Buffer.from("{"), "credential_transport_invalid"],
    [
      "decode_wrong_shape",
      Buffer.from('{"email":1,"password":"x"}'),
      "credential_transport_invalid",
    ],
    [
      "decode_extra_fields",
      Buffer.from('{"email":"x","password":"x","extra":1}'),
      "credential_transport_invalid",
    ],
    ["decode_oversize", Buffer.alloc(16385), "credential_input_too_large"],
  ]) {
    stage = name;
    assert.throws(
      () => decodeCredentialInput(input),
      (error) => error.message === reason,
    );
    results.push({ name: stage, status: "PASS" });
  }
  json.fill(0);
  for (const mode of ["GoogleOnly", "redirected_input"]) {
    stage = mode;
    const wrapper = spawnSync(
      "powershell.exe",
      [
        "-NoProfile",
        "-ExecutionPolicy",
        "Bypass",
        "-File",
        fileURLToPath(new URL("./verify-pilot-login.ps1", import.meta.url)),
        ...(mode === "GoogleOnly" ? ["-Method", "GoogleOnly"] : []),
      ],
      { input: "", encoding: "utf8", timeout: 15000 },
    );
    assert.equal(wrapper.status, 2);
    assert.equal(JSON.parse(wrapper.stdout).status, "BLOCKED");
    assert.equal(wrapper.stderr, "");
    results.push({ name: stage, status: "PASS" });
  }
  stage = "powershell_transport_round_trip";
  const transport = spawnSync(
    "powershell.exe",
    [
      "-NoProfile",
      "-ExecutionPolicy",
      "Bypass",
      "-File",
      fileURLToPath(
        new URL("./verify-pilot-input-fixtures.ps1", import.meta.url),
      ),
    ],
    { encoding: "utf8", timeout: 30000 },
  );
  assert.equal(transport.status, 0);
  const transportResult = JSON.parse(transport.stdout);
  assert.equal(transportResult.status, "PASS");
  assert.equal(transportResult.legacyBomFailureReproduced, true);
  assert.equal(transportResult.cases.length, 4);
  results.push({ name: stage, status: "PASS" });
  console.log(
    JSON.stringify({
      check: "phase54_workflow_fixtures",
      status: "PASS",
      syntheticOnly: true,
      realJwtTested: false,
      externalNetworkRequests: 0,
      cases: results,
    }),
  );
} catch {
  console.log(
    JSON.stringify({
      check: "phase54_workflow_fixtures",
      status: "FAIL",
      stage,
      sensitiveDetailsSuppressed: true,
    }),
  );
  process.exitCode = 1;
} finally {
  globalThis.fetch = originalFetch;
}
