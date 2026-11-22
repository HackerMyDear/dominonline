// Local-only regression controls. Excluded from the production dependency graph.
import { VerificationMatch } from "./verification-worker";
import { PilotGuard } from "../src/pilot/PilotGuard";
import { bufferedForward } from "./buffered-forward";

function snapshot(ctx: DurableObjectState) {
  const schema = ctx.storage.sql
    .exec(
      "SELECT name,sql FROM sqlite_master WHERE type='table' AND name NOT LIKE '_cf%' ORDER BY name",
    )
    .toArray();
  return {
    schema,
    rows: Object.fromEntries(
      schema.map((t) => [
        String(t.name),
        ctx.storage.sql
          .exec(
            `SELECT * FROM "${String(t.name).replaceAll('"', '""')}" ORDER BY rowid`,
          )
          .toArray(),
      ]),
    ),
  };
}
function socket() {
  let writes = 0,
    closes = 0;
  return {
    ws: {
      deserializeAttachment: () => ({
        user: "00000000-0000-4000-8000-000000000001",
        lease: "preserve-lease",
      }),
      serializeAttachment: () => {
        writes++;
      },
      close: () => {
        closes++;
      },
    } as unknown as WebSocket,
    result: () => ({ writes, closes }),
  };
}
export class DisabledStateMatch extends VerificationMatch {
  async fetch(request: Request): Promise<Response> {
    const path = new URL(request.url).pathname;
    if (path === "/__pause/inspect")
      return Response.json({
        ...snapshot(this.ctx),
        alarm: await this.ctx.storage.getAlarm(),
        retry: await this.ctx.storage.get("finalization_retry"),
      });
    if (path === "/__pause/old-retry") {
      await this.ctx.storage.put("finalization_retry", { attempts: 10, firstFailure: Date.now() - 7 * 86400000, nextAt: 0 });
      return Response.json({ ok: true });
    }
    if (path === "/__pause/retry-now") {
      const retry = await this.ctx.storage.get<any>("finalization_retry");
      if (retry) await this.ctx.storage.put("finalization_retry", { ...retry, nextAt: 0 });
      return Response.json({ ok: true });
    }
    if (path === "/__pause/future-retry") {
      await this.ctx.storage.put("finalization_retry", {
        attempts: 4, firstFailure: Date.now() - 3600000, nextAt: Date.now() + 3600000,
      });
      return Response.json({ ok: true });
    }
    if (path === "/__pause/finalization") {
      this.ctx.storage.sql.exec("INSERT INTO finalizations(id,payload) VALUES(?,?)", "fixture-final", JSON.stringify({ matchId: "fixture" }));
      return Response.json({ ok: true });
    }
    if (path === "/__pause/finish") {
      const m = JSON.parse(this.ctx.storage.sql.exec("SELECT payload FROM state WHERE id=1").one().payload as string);
      try {
        await (this as any).finish(m);
        return Response.json({ ok: true });
      } catch {
        return Response.json({ error: "finish_failed" }, { status: 503 });
      }
    }
    if (path === "/__pause/wake") {
      await this.ctx.storage.setAlarm(Date.now() + 25);
      return Response.json({ ok: true });
    }
    if (path === "/__pause/fixture") {
      const m = (await request.json()) as any;
      const r = await super.fetch(
        new Request("https://local/__test/seed", {
          method: "POST",
          body: JSON.stringify({
            ...m,
            deadline: Date.now() + 3600000,
            expiresAt: Date.now() + 7200000,
          }),
        }),
      );
      if (!r.ok) return r;
      // Expired state with a future real alarm prevents test-runner races.
      this.ctx.storage.sql.exec(
        "UPDATE state SET payload=? WHERE id=1",
        JSON.stringify(m),
      );
      this.ctx.storage.sql.exec(
        "INSERT INTO sessions(user,session) VALUES(?,?)",
        m.owner,
        "preserve-session",
      );
      this.ctx.storage.sql.exec(
        "INSERT INTO tickets(hash,user,expires,auth_expires) VALUES(?,?,?,?)",
        "preserve-ticket",
        m.owner,
        Date.now() - 1,
        Date.now() - 1,
      );
      return Response.json({ ok: true });
    }
    if (path === "/__pause/alarm") {
      await this.alarm();
      return Response.json({ ok: true });
    }
    if (path === "/__pause/consumed-alarm") {
      // Model getAlarm() returning null inside the platform's running handler.
      await this.ctx.storage.deleteAlarm();
      await this.alarm();
      return Response.json({ ok: true });
    }
    if (path === "/__pause/socket") {
      const s = socket();
      const event = await request.text();
      if (event === "message") await this.webSocketMessage(s.ws, "ping");
      else if (event === "error")
        await this.webSocketError(s.ws, Error("local"));
      else await this.webSocketClose(s.ws, 1000, "untrusted", true);
      return Response.json(s.result());
    }
    return super.fetch(request);
  }
}
export class DisabledStateGuard extends PilotGuard {
  async fetch(request: Request): Promise<Response> {
    const path = new URL(request.url).pathname;
    if (path === "/__pause/fail-finish") {
      await this.ctx.storage.put("fail_finish", true);
      return Response.json({ ok: true });
    }
    if (path === "/control" && await this.ctx.storage.get("fail_finish") &&
        (await request.clone().json() as { op?: string }).op === "finish")
      return Response.json({ error: "pilot_unavailable" }, { status: 503 });
    if (path === "/__pause/wake") {
      await this.ctx.storage.setAlarm(Date.now() + 25);
      return Response.json({ ok: true });
    }
    if (path === "/__pause/inspect")
      return Response.json({
        ...snapshot(this.ctx),
        alarm: await this.ctx.storage.getAlarm(),
      });
    if (path === "/__pause/fixture") {
      const data = (await request.json()) as { expiresAt?: number };
      await super.fetch(
        new Request("https://guard/control", {
          method: "POST",
          body: JSON.stringify({ op: "preauth", bucket: 0 }),
        }),
      );
      this.ctx.storage.sql.exec("DELETE FROM limits");
      this.ctx.storage.sql.exec(
        "INSERT INTO limits(key,start,count) VALUES('preserve-budget',?,7)",
        Date.now() - 2 * 86400000,
      );
      this.ctx.storage.sql.exec(
        "INSERT INTO matches(id,owner,expires,active) VALUES(?,?,?,1)",
        "a".repeat(32),
        "00000000-0000-4000-8000-000000000001",
        data.expiresAt ?? Date.now() - 1,
      );
      this.ctx.storage.sql.exec(
        "INSERT INTO connections(user,match_id,lease,expires) VALUES(?,?,?,?)",
        "00000000-0000-4000-8000-000000000001",
        "a".repeat(32),
        "preserve-lease",
        Date.now() - 1,
      );
      await this.ctx.storage.setAlarm(Date.now() + 3600000);
      return Response.json({ ok: true });
    }
    if (path === "/__pause/alarm") {
      await this.alarm();
      return Response.json({ ok: true });
    }
    if (path === "/__pause/consumed-alarm") {
      await this.ctx.storage.deleteAlarm();
      await this.alarm();
      return Response.json({ ok: true });
    }
    return super.fetch(request);
  }
}
export default {
  fetch(
    request: Request,
    env: {
      MATCHES: DurableObjectNamespace;
      PILOT_GUARD: DurableObjectNamespace;
    },
  ) {
    const binding = request.headers.get("x-test-binding");
    if (binding !== "MATCHES" && binding !== "PILOT_GUARD")
      return new Response("local fixture", { status: 403 });
    return bufferedForward(
      request,
      env[binding].getByName(binding === "MATCHES" ? "match" : "pilot-v1"),
    );
  },
};
