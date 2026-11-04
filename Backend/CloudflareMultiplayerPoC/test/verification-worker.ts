// Loaded only by the local Miniflare tests. Never imported by src/worker.ts.
import { MatchDurableObject } from "../src/match/MatchDurableObject";
import { bufferedForward } from "./buffered-forward";
import { PilotGuard } from "../src/pilot/PilotGuard";
export class VerificationGuard extends PilotGuard {
  async fetch(request: Request) {
    if (new URL(request.url).pathname === "/__test/reset-limits") {
      this.ctx.storage.sql.exec("DELETE FROM limits");
      return Response.json({ ok: true });
    }
    return super.fetch(request);
  }
}
export class VerificationMatch extends MatchDurableObject {
  async fetch(request: Request): Promise<Response> {
    const path = new URL(request.url).pathname;
    if (path === "/__test/seed") {
      const state = (await request.json()) as any;
      const created = await super.fetch(
        new Request("https://internal/create", {
          method: "POST",
          headers: {
            "x-user": state.owner,
            "x-match": state.id,
            "x-exp": String(Date.now() + 3600000),
          },
        }),
      );
      if (created.status !== 200)
        return Response.json(
          { error: "fixture_create", detail: await created.text() },
          { status: 500 },
        );
      await this.ctx.storage.transaction(async () => {
        this.ctx.storage.sql.exec(
          "UPDATE state SET payload=? WHERE id=1",
          JSON.stringify(state),
        );
        await this.ctx.storage.setAlarm(state.deadline ?? state.expiresAt);
      });
      return Response.json({ ok: true });
    }
    if (path === "/__test/inspect") {
      const tables = this.ctx.storage.sql
        .exec("SELECT name FROM sqlite_master WHERE type='table'")
        .toArray();
      if (!tables.some((t: any) => t.name === "state"))
        return Response.json({ tables: tables.length, state: null });
      const state = JSON.parse(
        this.ctx.storage.sql.exec("SELECT payload FROM state").one()
          .payload as string,
      );
      const count = (table: string) =>
        this.ctx.storage.sql.exec(`SELECT COUNT(*) AS n FROM ${table}`).one().n;
      return Response.json({
        state,
        requests: count("requests"),
        quota: this.ctx.storage.sql
          .exec("SELECT receipts FROM quota WHERE id=1")
          .one().receipts,
        events: count("events"),
        finalizations: count("finalizations"),
        tickets: count("tickets"),
        alarm: await this.ctx.storage.getAlarm(),
      });
    }
    if (path === "/__test/fault") {
      this.ctx.storage.sql.exec(
        "CREATE TRIGGER fail_event BEFORE INSERT ON events BEGIN SELECT RAISE(ABORT,'isolated_test_failure'); END",
      );
      return Response.json({ ok: true });
    }
    if (path === "/__test/fill-receipts") {
      this.ctx.storage.sql.exec(
        "WITH RECURSIVE n(x) AS (SELECT 1 UNION ALL SELECT x+1 FROM n WHERE x<4095) INSERT INTO requests(user,move_id,input,result) SELECT ?, 'fixture-'||x, '{}', '{}' FROM n",
        request.headers.get("x-user")!,
      );
      this.ctx.storage.sql.exec("UPDATE quota SET receipts=4096 WHERE id=1");
      return Response.json({ ok: true });
    }
    if (path === "/__test/clear_fault") {
      this.ctx.storage.sql.exec("DROP TRIGGER fail_event");
      return Response.json({ ok: true });
    }
    if (path === "/__test/alarm") {
      await this.alarm();
      return Response.json({ ok: true });
    }
    if (path === "/__test/social-refresh") {
      (this as any).socialRosterValidUntil = 0;
      await this.alarm();
      return Response.json({ ok: true });
    }
    if (path === "/__test/ticket_expire") {
      this.ctx.storage.sql.exec(
        "UPDATE tickets SET auth_expires=?",
        Date.now() - 1,
      );
      return Response.json({ ok: true });
    }
    if (path === "/__test/expire") {
      const m = JSON.parse(
        this.ctx.storage.sql.exec("SELECT payload FROM state").one()
          .payload as string,
      );
      m.expiresAt = Date.now() - 1;
      this.ctx.storage.sql.exec(
        "UPDATE state SET payload=? WHERE id=1",
        JSON.stringify(m),
      );
      return Response.json({ ok: true });
    }
    if (path === "/__test/fence") {
      const data = (await request.json()) as any;
      try {
        return Response.json(
          await (this as any).mutate(
            data.user,
            data.envelope,
            data.expiresAt,
            data.session,
          ),
        );
      } catch (e) {
        return Response.json({ error: (e as Error).message }, { status: 409 });
      }
    }
    return super.fetch(request);
  }
}
export default {
  fetch(request: Request, env: { MATCHES: DurableObjectNamespace }) {
    const id = request.headers.get("x-test-id");
    if (!id) return new Response("local verification module", { status: 403 });
    return bufferedForward(request, env.MATCHES.getByName(id));
  },
};
