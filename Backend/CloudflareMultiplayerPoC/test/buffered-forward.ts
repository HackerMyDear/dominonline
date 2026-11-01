import { readLimited } from "../src/protocol/validation";
/** Local Miniflare ingress owns the inbound body before a Durable Object may
 * reject without reading it. Do not couple an unread HTTP stream to DO lifetime.
 * Bounded buffering neither retries nor catches a transport error. */
export async function bufferedForward(
  request: Request,
  target: { fetch(request: Request): Promise<Response> },
) {
  if (!request.body) return target.fetch(request);
  const body = await readLimited(request);
  const headers = new Headers(request.headers);
  headers.delete("content-length");
  headers.delete("transfer-encoding");
  return target.fetch(
    new Request(request.url, { method: request.method, headers, body }),
  );
}
