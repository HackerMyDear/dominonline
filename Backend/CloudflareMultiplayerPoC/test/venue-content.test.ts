import test from "node:test";
import assert from "node:assert/strict";
import { createHash } from "node:crypto";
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

for (const platform of ["Windows", "Android_ASTC"]) {
  test(`venue catalog preserves lowercase sha256 and transitional sha1 for ${platform}`, async () => {
    const { mf, venues } = await bucket();
    try {
      // Known SHA-1 / SHA-256 vectors for the exact three bytes "abc".
      const sha1 = "a9993e364706816aba3e25717850c26c9cd0d89d";
      const sha256 = "ba7816bf8f01cfea414140de5dae2223b00361a396177a9cb410ff61f20015ad";
      const files = ["pak", "utoc", "ucas"].map((extension) => ({
        name: `pakchunk101-${platform}.${extension}`, size: 3, sha1, sha256,
      }));
      const manifest = JSON.stringify({
        build: "1.0.0-beta.1", venues: [{ id: "Atelye", chunk: 101, files }],
      });
      const prefix = `venues/1.0.0-beta.1/${platform}`;
      await venues.put(`${prefix}/venues.json`, manifest);
      for (const file of files) await venues.put(`${prefix}/${file.name}`, "abc");

      const response = await handleVenueContent(new Request(`${base}/${prefix}/venues.json`), { VENUES: venues });
      assert.equal(response.status, 200);
      assert.equal(response.headers.get("content-type"), "application/json");
      assert.equal(response.headers.get("cache-control"), "public, max-age=300");
      assert.equal(await response.text(), manifest, "catalog bytes and both digest fields reach the client unchanged");

      for (const file of files) {
        const download = await handleVenueContent(new Request(`${base}/${prefix}/${file.name}`), { VENUES: venues });
        assert.equal(download.status, 200);
        const bytes = new Uint8Array(await download.arrayBuffer());
        assert.equal(bytes.length, file.size);
        assert.equal(createHash("sha256").update(bytes).digest("hex"), file.sha256);
        assert.equal(createHash("sha1").update(bytes).digest("hex"), file.sha1);
      }

      const head = await handleVenueContent(new Request(`${base}/${prefix}/venues.json`, { method: "HEAD" }), { VENUES: venues });
      assert.equal(head.status, 200);
      assert.equal(head.headers.get("content-length"), String(Buffer.byteLength(manifest)));
      assert.equal(head.headers.get("etag"), response.headers.get("etag"));
      assert.equal(head.body, null);
    } finally {
      await mf.dispose();
    }
  });
}

test("legacy sha1-only venue catalogs remain readable during migration", async () => {
  const { mf, venues } = await bucket();
  try {
    const manifest = '{"build":"1.0.0-beta.1","venues":[{"id":"Atelye","chunk":101,"files":[{"name":"pakchunk101-Android_ASTC.pak","size":3,"sha1":"a9993e364706816aba3e25717850c26c9cd0d89d"}]}]}';
    const path = "/venues/1.0.0-beta.1/Android_ASTC/venues.json";
    await venues.put(path.slice(1), manifest);
    const response = await handleVenueContent(new Request(base + path), { VENUES: venues });
    assert.equal(response.status, 200);
    assert.equal(await response.text(), manifest);
  } finally {
    await mf.dispose();
  }
});

test("without the R2 binding venues are simply unavailable", async () => {
  const res = await handleVenueContent(new Request(`${base}/venues/1.0.0-beta.1/Android_ASTC/venues.json`), {});
  assert.equal(res.status, 404);
});

