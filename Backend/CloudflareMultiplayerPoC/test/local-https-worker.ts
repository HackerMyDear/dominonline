// Loopback-only native test adapter. Excluded from every deployment bundle.
// Models TLS termination for the existing HTTP/WS Editor harness; authentication,
// membership, tickets and all other checks still run in the real Worker.
import worker, { type Env } from "../src/worker";
export { MatchDurableObject, PilotGuard } from "../src/worker";

export default {
  async fetch(request: Request, env: Env): Promise<Response> {
    const url = new URL(request.url);
    if (!["127.0.0.1", "localhost", "[::1]"].includes(url.hostname))
      return new Response("local fixture only", { status: 403 });
    url.protocol = "https:";
    return worker.fetch(new Request(url, request), env);
  },
} satisfies ExportedHandler<Env>;
