// Local test entry only. Production wrangler.jsonc never imports this file.
export { MatchDurableObject } from "../src/match/MatchDurableObject";
export { PilotGuard } from "../src/pilot/PilotGuard";
import type { Env } from "../src/worker";
export default {
  async fetch(request: Request, env: Env): Promise<Response> {
    const u = new URL(request.url),
      parts = u.pathname.split("/").filter(Boolean),
      user = request.headers.get("x-test-user") ?? "";
    if (!["127.0.0.1", "localhost", "[::1]"].includes(u.hostname))
      return new Response("local fixture only", { status: 403 });
    if (!/^[-0-9a-f]{36}$/i.test(user))
      return new Response("invalid fixture identity", { status: 401 });
    if (
      parts[0] === "matches" &&
      parts.length === 1 &&
      request.method === "POST"
    ) {
      const id = crypto.randomUUID().replaceAll("-", "").slice(0, 32);
      return env.MATCHES.getByName(id).fetch(
        new Request("https://internal/create", {
          method: "POST",
          headers: {
            "x-user": user,
            "x-match": id,
            "x-exp": String(Date.now() + 3600000),
          },
        }),
      );
    }
    if (
      parts[0] !== "matches" ||
      parts.length !== 3 ||
      !/^[0-9a-f]{32}$/.test(parts[1])
    )
      return new Response("not found", { status: 404 });
    const headers: Record<string, string> = {
      "x-user": user,
      "x-match": parts[1],
      "x-exp": String(Date.now() + 3600000),
    };
    if (parts[2] === "ws") {
      headers.Upgrade = "websocket";
      headers["x-websocket-ticket"] =
        request.headers.get("X-WebSocket-Ticket") ?? "";
      return env.MATCHES.getByName(parts[1]).fetch(
        new Request("https://internal/ws", { headers }),
      );
    }
    return env.MATCHES.getByName(parts[1]).fetch(
      new Request(`https://internal/${parts[2]}`, {
        method: request.method,
        headers,
        body:
          request.method === "POST" && parts[2] === "action"
            ? await request.text()
            : undefined,
      }),
    );
  },
} satisfies ExportedHandler<Env>;
