import worker, { MatchDurableObject } from "../src/worker";
export { PilotGuard } from "../src/worker";

export class TournamentTestMatch extends MatchDurableObject {
  private clockOffset = 0;
  private rememberedSocket?: WebSocket;
  protected now() {
    return Date.now() + this.clockOffset;
  }
  async fetch(request: Request): Promise<Response> {
    const path = new URL(request.url).pathname;
    if (path === "/__test/remember-socket") {
      this.rememberedSocket = this.ctx.getWebSockets()[0];
      return Response.json({ ok: !!this.rememberedSocket });
    }
    if (path === "/__test/close-remembered") {
      await this.webSocketClose(this.rememberedSocket!, 1000, "", true);
      return Response.json({ ok: true });
    }
    if (path === "/__test/inspect") {
      const host = await this.ctx.storage.get("tournament_host");
      const exists = this.ctx.storage.sql
        .exec("SELECT name FROM sqlite_master WHERE name='state'")
        .toArray().length;
      return Response.json({
        host,
        alarm: await this.ctx.storage.getAlarm(),
        match: exists
          ? JSON.parse(
              String(
                this.ctx.storage.sql
                  .exec("SELECT payload FROM state WHERE id=1")
                  .one().payload,
              ),
            )
          : null,
      });
    }
    if (path === "/__test/alarm") {
      await this.alarm();
      return Response.json({ ok: true });
    }
    if (path === "/__test/advance") {
      const input = (await request.json()) as { ms: number };
      this.clockOffset += input.ms;
      return Response.json({ ok: true });
    }
    if (path === "/__test/disconnect-intent") {
      const host = await this.ctx.storage.get<any>("tournament_host");
      const { user } = (await request.json()) as { user: string };
      host.disconnecting.push(user);
      delete host.admissions[user];
      await this.ctx.storage.put("tournament_host", host);
      return Response.json({ ok: true });
    }
    if (path === "/__test/abandon") {
      const m = JSON.parse(
        String(
          this.ctx.storage.sql
            .exec("SELECT payload FROM state WHERE id=1")
            .one().payload,
        ),
      );
      m.status = "abandoned";
      this.ctx.storage.sql.exec(
        "UPDATE state SET payload=? WHERE id=1",
        JSON.stringify(m),
      );
      await this.alarm();
      return Response.json({ ok: true });
    }
    if (path === "/__test/complete") {
      const m = JSON.parse(
        String(
          this.ctx.storage.sql
            .exec("SELECT payload FROM state WHERE id=1")
            .one().payload,
        ),
      );
      m.status = "completed";
      m.winner = 1;
      m.completedAt = Date.now();
      m.finalizationId = `${m.id}:final:v1`;
      m.matchWins = [0, 6];
      this.ctx.storage.sql.exec(
        "UPDATE state SET payload=? WHERE id=1",
        JSON.stringify(m),
      );
      this.ctx.storage.sql.exec(
        "INSERT OR IGNORE INTO finalizations(id,payload) VALUES(?,?)",
        m.finalizationId,
        JSON.stringify({
          matchId: m.id,
          finalizationId: m.finalizationId,
          winner: 1,
          matchWins: [0, 6],
        }),
      );
      await this.alarm();
      return Response.json({ ok: true });
    }
    return super.fetch(request);
  }
}
export default {
  async fetch(request: Request, env: Parameters<typeof worker.fetch>[1]) {
    if (new URL(request.url).pathname === "/__test/tick") {
      // Exercise the production scheduled handler, including its waitUntil task.
      const pending: Promise<unknown>[] = [];
      const handler = worker as { scheduled?: Function };
      if (!handler.scheduled)
        return Response.json(
          { error: "missing_scheduled_handler" },
          { status: 501 },
        );
      await handler.scheduled(
        { cron: "* * * * *", scheduledTime: Date.now(), noRetry() {} },
        env,
        {
          waitUntil(p: Promise<unknown>) {
            pending.push(p);
          },
        },
      );
      await Promise.all(pending);
      return Response.json({ ok: true });
    }
    return worker.fetch(request, env);
  },
};
