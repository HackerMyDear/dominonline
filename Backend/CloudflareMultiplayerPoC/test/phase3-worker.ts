// Test-only clock/inspection on the private guard binding. Not in production graph.
import worker, { PilotGuard } from "../src/worker";
import localHttpsWorker from "./local-https-worker";
export { MatchDurableObject } from "../src/worker";
export class VerificationPilotGuard extends PilotGuard {
  private admissionTrace: string[] | null = null;
  protected now() {
    const exists = this.ctx.storage.sql
      .exec("SELECT name FROM sqlite_master WHERE name='verification_clock'")
      .toArray().length;
    return exists
      ? Number(
          this.ctx.storage.sql.exec("SELECT time FROM verification_clock").one()
            .time,
        )
      : Date.now();
  }
  async fetch(request: Request) {
    const path = new URL(request.url).pathname;
    if (path === "/__test/trace") {
      this.admissionTrace = [];
      return Response.json({ ok: true });
    }
    if (path === "/__test/clock") {
      const data = (await request.json()) as any;
      this.ctx.storage.sql.exec(
        "CREATE TABLE IF NOT EXISTS verification_clock(time INTEGER)",
      );
      this.ctx.storage.sql.exec("DELETE FROM verification_clock");
      this.ctx.storage.sql.exec(
        "INSERT INTO verification_clock(time) VALUES(?)",
        data.now,
      );
      return Response.json({ ok: true });
    }
    if (path === "/__test/inspect")
      return Response.json({
        limits: this.ctx.storage.sql.exec("SELECT * FROM limits").toArray(),
        matches: this.ctx.storage.sql.exec("SELECT * FROM matches").toArray(),
        connections: this.ctx.storage.sql
          .exec("SELECT * FROM connections")
          .toArray(),
        admissions: this.admissionTrace,
      });
    if (this.admissionTrace) {
      const { op } = await request.clone().json() as { op: string };
      if (["lease_check", "gameplay", "admit_gameplay"].includes(op))
        this.admissionTrace.push(op);
    }
    return super.fetch(request);
  }
}
export default {
  fetch(request: Request, env: Parameters<typeof worker.fetch>[1]) {
    // Real socket tests use an explicit loopback-only TLS termination adapter.
    // HTTPS dispatch tests still call the production entrypoint directly.
    return new URL(request.url).protocol === "http:"
      ? localHttpsWorker.fetch(request, env)
      : worker.fetch(request, env);
  },
};
