import assert from "node:assert/strict";
import { before, test } from "node:test";
import { build } from "esbuild";
import { exportPKCS8, generateKeyPair, jwtVerify } from "jose";
import { Miniflare } from "miniflare";

const supabase = "https://push-test.supabase.co";
const oauth = "https://oauth2.googleapis.com/token";
const fcm =
  "https://fcm.googleapis.com/v1/projects/domino-fixture/messages:send";
const account = "fixture@domino-fixture.iam.gserviceaccount.com";
let script: string, secret: string, publicKey: CryptoKey;
before(async () => {
  const keys = await generateKeyPair("RS256", { extractable: true });
  publicKey = keys.publicKey;
  secret = JSON.stringify({
    project_id: "domino-fixture",
    client_email: account,
    private_key_id: "fixture-key",
    private_key: await exportPKCS8(keys.privateKey),
  });
  script = (
    await build({
      entryPoints: ["test/tournament-worker.ts"],
      bundle: true,
      format: "esm",
      external: ["cloudflare:workers"],
      write: false,
    })
  ).outputFiles[0].text;
});

test("scheduled sender authenticates, caches OAuth, and completes FCM dispositions", async (t) => {
  const statuses = [200, 404, 429, 503, 404];
  const rows = statuses.map((_, i) => ({
    id: crypto.randomUUID(),
    token: "registration-" + i,
    platform: "android",
    kind: "friend_invite",
    title: "Dost dəvəti",
    body: "Dostun səni masaya dəvət edir.",
    data: {
      kind: "friend_invite",
      target: "room:123456",
      invite_id: "other-field",
    },
  }));
  let oauthCalls = 0,
    claims = 0,
    sends = 0;
  const completions: unknown[] = [];
  const mf = new Miniflare({
    modules: true,
    script,
    compatibilityDate: "2026-07-30",
    bindings: {
      PUSH_SENDING: "on",
      FCM_SERVICE_ACCOUNT: secret,
      SUPABASE_URL: supabase,
      SUPABASE_SERVICE_ROLE_KEY: "test-service-key",
    },
    outboundService: async (request: Request) => {
      assert.equal(request.method, "POST");
      if (request.url === oauth) {
        oauthCalls++;
        const form = new URLSearchParams(await request.text());
        assert.equal(
          form.get("grant_type"),
          "urn:ietf:params:oauth:grant-type:jwt-bearer",
        );
        const { payload, protectedHeader } = await jwtVerify(
          form.get("assertion")!,
          publicKey,
          { issuer: account, audience: oauth, algorithms: ["RS256"] },
        );
        assert.equal(protectedHeader.kid, "fixture-key");
        assert.equal(
          payload.scope,
          "https://www.googleapis.com/auth/firebase.messaging",
        );
        assert.ok(payload.exp! > payload.iat!);
        return Response.json({
          access_token: "fixture-token",
          expires_in: 3600,
        });
      }
      if (request.url === fcm) {
        sends++;
        assert.equal(
          request.headers.get("authorization"),
          "Bearer fixture-token",
        );
        const { message } = (await request.json()) as any;
        const index = rows.findIndex((row) => row.token === message.token);
        assert.ok(index >= 0);
        assert.deepEqual(message, {
          token: rows[index].token,
          notification: { title: rows[index].title, body: rows[index].body },
          data: { kind: "friend_invite", target: "room:123456" },
          android: { notification: { channel_id: "friends" } },
        });
        if (index === 1)
          return Response.json(
            {
              error: {
                status: "NOT_FOUND",
                details: [
                  {
                    "@type":
                      "type.googleapis.com/google.firebase.fcm.v1.FcmError",
                    errorCode: "UNREGISTERED",
                  },
                ],
              },
            },
            { status: 404 },
          );
        return Response.json({}, { status: statuses[index] });
      }
      assert.equal(request.headers.get("apikey"), "test-service-key");
      if (request.url === supabase + "/rest/v1/rpc/claim_push_batch") {
        assert.deepEqual(await request.json(), { p_limit: 20 });
        return Response.json(claims++ === 0 ? rows : []);
      }
      assert.equal(request.url, supabase + "/rest/v1/rpc/complete_push_batch");
      completions.push(await request.json());
      return Response.json({
        sent: 1,
        invalid_token: 1,
        retry: 3,
        failed: 0,
        ignored: 0,
      });
    },
  });
  t.after(() => mf.dispose());
  for (let i = 0; i < 2; i++) {
    const response = await mf.dispatchFetch("https://local/__test/tick");
    assert.equal(response.status, 200);
    await response.text();
  }
  assert.equal(oauthCalls, 1);
  assert.equal(claims, 2);
  assert.equal(sends, 5);
  assert.deepEqual(completions, [
    {
      p_results: ["sent", "invalid_token", "retry", "retry", "retry"].map(
        (result, i) => ({ id: rows[i].id, result }),
      ),
    },
  ]);
});

test("PUSH_SENDING off makes no outbound requests even with configured credentials", async (t) => {
  let calls = 0;
  const mf = new Miniflare({
    modules: true,
    script,
    compatibilityDate: "2026-07-30",
    bindings: {
      PUSH_SENDING: "off",
      FCM_SERVICE_ACCOUNT: secret,
      SUPABASE_URL: supabase,
      SUPABASE_SERVICE_ROLE_KEY: "test-service-key",
    },
    outboundService: async () => {
      calls++;
      return Response.json({});
    },
  });
  t.after(() => mf.dispose());
  const response = await mf.dispatchFetch("https://local/__test/tick");
  assert.equal(response.status, 200);
  await response.text();
  assert.equal(calls, 0);
});
