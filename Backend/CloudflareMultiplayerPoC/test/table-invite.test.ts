import test from "node:test";
import assert from "node:assert/strict";
import { tableInviteId, tableInvitePage } from "../src/invite/TableInvite";

test("table invite links accept only a lowercase 32-hex id", () => {
  assert.equal(tableInviteId("/t/0123456789abcdef0123456789abcdef"), "0123456789abcdef0123456789abcdef");
  for (const p of ["/t/0123456789ABCDEF0123456789ABCDEF", "/t/abc", "/t/0123456789abcdef0123456789abcdef/x",
    "/t/", "/x/0123456789abcdef0123456789abcdef", "/t/0123456789abcdef0123456789abcdeg"])
    assert.equal(tableInviteId(p), null, p);
});

test("table invite page deep-links into the app and falls back to the store", async () => {
  const id = "0123456789abcdef0123456789abcdef";
  const r = tableInvitePage(id, "GET");
  assert.equal(r.status, 200);
  assert.match(r.headers.get("content-type")!, /text\/html/);
  assert.match(r.headers.get("content-security-policy")!, /default-src 'none'/);
  const html = await r.text();
  assert.ok(html.includes(`intent://table/${id}#Intent;scheme=dominonline;package=com.poslandika.dominonline;`));
  assert.ok(html.includes("play.google.com/store/apps/details?id=com.poslandika.dominonline"));
  assert.ok(html.includes("Domino stoluna dəvət"));
  assert.equal(tableInvitePage(id, "POST").status, 405);
  assert.equal(await tableInvitePage(id, "HEAD").text(), "");
});
