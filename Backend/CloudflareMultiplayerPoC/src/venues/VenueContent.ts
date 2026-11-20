// Read-only delivery of optional venue paks from R2 (VENUE_R2_PLAN.md, variant B: no custom domain).
// GET/HEAD /venues/<version>/<platform>/<file>. Only the catalog and the three venue chunks
// can be named; everything else is 404 before R2 is touched. Uploads happen with wrangler only.

export interface VenueEnv {
  VENUES?: R2Bucket;
}

const PLATFORMS = new Set(["Windows", "Android_ASTC"]);
const VERSION = /^[0-9A-Za-z][0-9A-Za-z.\-]{0,31}$/;
const FILE = /^pakchunk10[1-3]-([A-Za-z_]+)\.(pak|utoc|ucas)$/;

const notFound = () =>
  new Response(JSON.stringify({ error: "not_found" }), {
    status: 404,
    headers: { "content-type": "application/json", "cache-control": "no-store" },
  });

/** Maps a request path to an R2 key, or null when it is not a venue file. */
export function venueKey(pathname: string): string | null {
  const parts = pathname.split("/");
  // ["", "venues", version, platform, file]
  if (parts.length !== 5 || parts[0] !== "" || parts[1] !== "venues") return null;
  const [, , version, platform, file] = parts;
  if (!VERSION.test(version) || !PLATFORMS.has(platform)) return null;
  if (file !== "venues.json") {
    const m = FILE.exec(file);
    if (!m || m[1] !== platform) return null;
  }
  return `venues/${version}/${platform}/${file}`;
}

export async function handleVenueContent(request: Request, env: VenueEnv): Promise<Response> {
  if (request.method !== "GET" && request.method !== "HEAD")
    return new Response(null, { status: 405, headers: { allow: "GET, HEAD" } });
  const url = new URL(request.url);
  const key = url.search ? null : venueKey(url.pathname);
  if (!key || !env.VENUES) return notFound();

  const object =
    request.method === "HEAD" ? await env.VENUES.head(key) : await env.VENUES.get(key);
  if (!object) return notFound();

  const headers = new Headers();
  // Only the two upload-time fields we set; nothing else from R2 metadata is passed through.
  if (object.httpMetadata?.contentType) headers.set("content-type", object.httpMetadata.contentType);
  if (object.httpMetadata?.cacheControl) headers.set("cache-control", object.httpMetadata.cacheControl);
  headers.set("etag", object.httpEtag);
  headers.set("content-length", String(object.size));
  if (!headers.has("content-type"))
    headers.set("content-type", key.endsWith(".json") ? "application/json" : "application/octet-stream");
  if (!headers.has("cache-control"))
    headers.set(
      "cache-control",
      key.endsWith(".json") ? "public, max-age=300" : "public, max-age=31536000, immutable",
    );
  headers.set("x-content-type-options", "nosniff");
  const body = request.method === "HEAD" ? null : (object as R2ObjectBody).body;
  return new Response(body, { status: 200, headers });
}
