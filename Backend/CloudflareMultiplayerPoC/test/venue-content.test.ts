import test from "node:test";
import assert from "node:assert/strict";
import { Miniflare } from "miniflare";
import { handleVenueContent, venueKey } from "../src/venues/VenueContent";

const base = "https://worker.example";
const pak = new Uint8Array(4096).map((_, i) => (i * 31) & 0xff);

async function bucket() {
  const mf = new Miniflare({ modules: true, script: "export default { fetch() { return new Response('') } }", r2Buckets: ["VENUES"] });
  const venues = (await mf.getR2Bucket("VENUES")) as unknown as R2Bucket;
  await venues.put("venues/1.0.0-beta.1/Android_ASTC/venues.json", '{"build":"1.0.0-beta.1","venues":[]}', {
    httpMetadata: { contentType: "application/json", cacheControl: "public, max-age=300" },
  });
  await venues.put("venues/1.0.0-beta.1/Android_ASTC/pakchunk101-Android_ASTC.ucas", pak, {
    httpMetadata: { contentType: "application/octet-stream", cacheControl: "public, max-age=31536000, immutable" },
  });
  await venues.put("secrets/other.txt", "not a venue");
  return { mf, venues };
}

test("venue keys accept only the catalog and venue chunks", () => {
  assert.equal(venueKey("/venues/1.0.0-beta.1/Android_ASTC/venues.json"), "venues/1.0.0-beta.1/Android_ASTC/venues.json");
  assert.equal(venueKey("/venues/1.0.0-beta.1/Windows/pakchunk103-Windows.utoc"), "venues/1.0.0-beta.1/Windows/pakchunk103-Windows.utoc");
  for (const bad of [
    "/venues/1.0.0-beta.1/Android_ASTC/pakchunk0-Android_ASTC.pak", // base game is never served
    "/venues/1.0.0-beta.1/Android_ASTC/pakchunk101-Windows.pak", // platform mismatch
    "/venues/1.0.0-beta.1/IOS/venues.json",
    "/venues/../secrets/other.txt",
    "/venues/1.0.0-beta.1/Android_ASTC/../../secrets/other.txt",
    "/venues/1.0.0-beta.1/Android_ASTC/venues.json/extra",
    "/venues/1.0.0-beta.1/Android_ASTC/",
    "/venues/.hidden/Android_ASTC/venues.json",
  ])
    assert.equal(venueKey(bad), null, bad);
});

test("venue files are served from R2 with cache headers", async () => {
  const { mf, venues } = await bucket();
  try {
    const env = { VENUES: venues };
    const catalog = await handleVenueContent(new Request(`${base}/venues/1.0.0-beta.1/Android_ASTC/venues.json`), env);
    assert.equal(catalog.status, 200);
    assert.equal(catalog.headers.get("cache-control"), "public, max-age=300");
    assert.equal(catalog.headers.get("content-type"), "application/json");
    assert.deepEqual(await catalog.json(), { build: "1.0.0-beta.1", venues: [] });

    const file = await handleVenueContent(new Request(`${base}/venues/1.0.0-beta.1/Android_ASTC/pakchunk101-Android_ASTC.ucas`), env);
    assert.equal(file.status, 200);
    assert.equal(file.headers.get("content-length"), String(pak.length));
    assert.match(file.headers.get("cache-control") ?? "", /immutable/);
    assert.deepEqual(new Uint8Array(await file.arrayBuffer()), pak);

    const head = await handleVenueContent(new Request(`${base}/venues/1.0.0-beta.1/Android_ASTC/pakchunk101-Android_ASTC.ucas`, { method: "HEAD" }), env);
    assert.equal(head.status, 200);
    assert.equal(head.headers.get("content-length"), String(pak.length));
    assert.equal(head.body, null);
  } finally {
    await mf.dispose();
  }
});

test("missing, foreign, unsafe and write requests are refused", async () => {
  const { mf, venues } = await bucket();
  try {
    const env = { VENUES: venues };
    const status = async (path: string, init?: RequestInit) => (await handleVenueContent(new Request(base + path, init), env)).status;
    assert.equal(await status("/venues/1.0.0-beta.1/Android_ASTC/pakchunk102-Android_ASTC.pak"), 404); // not uploaded
    assert.equal(await status("/venues/9.9.9/Android_ASTC/venues.json"), 404); // other version
    assert.equal(await status("/venues/secrets/other.txt"), 404);
    assert.equal(await status("/venues/1.0.0-beta.1/Android_ASTC/venues.json?x=1"), 404);
    for (const method of ["PUT", "POST", "DELETE"])
      assert.equal(await status("/venues/1.0.0-beta.1/Android_ASTC/venues.json", { method, body: method === "DELETE" ? undefined : "x" }), 405);
    assert.equal(await venues.get("venues/1.0.0-beta.1/Android_ASTC/venues.json").then((o) => o?.size), 36, "nothing was overwritten");
  } finally {
    await mf.dispose();
  }
});

test("without the R2 binding venues are simply unavailable", async () => {
  const res = await handleVenueContent(new Request(`${base}/venues/1.0.0-beta.1/Android_ASTC/venues.json`), {});
  assert.equal(res.status, 404);
});

