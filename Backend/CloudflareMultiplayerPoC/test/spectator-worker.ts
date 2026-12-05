import { VerificationMatch, VerificationGuard } from "./verification-worker";
import { bufferedForward } from "./buffered-forward";
export class SpectatorGuard extends VerificationGuard {
  async fetch(request: Request) {
    if (new URL(request.url).pathname === "/legacy-completed") {
      this.ctx.storage.sql.exec("UPDATE matches SET completed=0 WHERE active=0");
      return Response.json({ok:true});
    }
    if (new URL(request.url).pathname === "/budgets") return Response.json(this.ctx.storage.sql.exec("SELECT key,count FROM limits WHERE key LIKE 'game%'").toArray());
    if (new URL(request.url).pathname === "/inspect") return Response.json({
      matches: this.ctx.storage.sql.exec("SELECT * FROM matches").toArray(),
      members: this.ctx.storage.sql.exec("SELECT * FROM user_matches").toArray(),
    });
    return super.fetch(request);
  }
}
export class SpectatorMatch extends VerificationMatch {
  private clock = Date.now();
  protected now() { return Math.max(this.clock, Date.now()); }
  async fetch(request: Request): Promise<Response> {
    const path = new URL(request.url).pathname;
    if (path === "/__spectator/step") {
      const m = (this as any).read();
      this.clock = (m.deadline ?? m.voteDeadline) + 1;
      // Simulate active players between accelerated deadlines; watching alone cannot keep a match alive.
      (this as any).touchActivity(m, this.clock);
      await this.alarm();
      return Response.json((this as any).read());
    }
    if (path === "/__spectator/state") {
      const before = (this as any).read(), after = await request.json();
      this.ctx.storage.sql.exec("UPDATE state SET payload=? WHERE id=1", JSON.stringify(after));
      (this as any).broadcast(before, after, null);
      return Response.json({ ok: true });
    }
    if (path === "/__spectator/legacy-tickets") {
      this.ctx.storage.sql.exec("ALTER TABLE tickets DROP COLUMN spectator");
      (this as any).initializeSchema();
      (this as any).initializeSchema();
      return Response.json(this.ctx.storage.sql.exec("SELECT spectator FROM tickets").toArray());
    }
    if (path === "/__spectator/inactive")
      return Response.json(this.ctx.storage.sql.exec("SELECT inactive_expires FROM state").one());
    if (path === "/__spectator/tournament") {
      await this.ctx.storage.put("tournament_host", { pending: { session_id: "fixture", players: [] } });
      return Response.json({ok:true});
    }
    return super.fetch(request);
  }
}
export default {
  fetch(request: Request, env: { MATCHES: DurableObjectNamespace; PILOT_GUARD: DurableObjectNamespace }) {
    if (new URL(request.url).pathname === "/__spectator/legacy-completed")
      return env.PILOT_GUARD.getByName("pilot-v1").fetch("https://guard/legacy-completed");
    if (new URL(request.url).pathname === "/__spectator/budgets")
      return env.PILOT_GUARD.getByName("pilot-v1").fetch("https://guard/budgets");
    if (new URL(request.url).pathname === "/__spectator/guard")
      return env.PILOT_GUARD.getByName("pilot-v1").fetch("https://guard/" + (request.method === "POST" ? "control" : "inspect"), request);
    return bufferedForward(request, env.MATCHES.getByName(request.headers.get("x-test-id")!));
  },
};

