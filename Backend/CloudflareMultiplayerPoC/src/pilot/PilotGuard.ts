import { DurableObject } from "cloudflare:workers";
import {
  authorize,
  policy,
  MATCH_TTL,
  INACTIVITY_TTL,
  UUID,
  type PilotEnv,
  PilotError,
  pilotActive,
  parkAlarm,
  PAUSED_ALARM,
} from "./policy";
type Budget = [key: string, limit: number, windowMs: number];
export class PilotGuard extends DurableObject<PilotEnv> {
  private paused = false;
  private async pause() {
    this.paused = true;
    await parkAlarm(this.ctx.storage);
  }
  constructor(ctx: DurableObjectState, env: PilotEnv) {
    super(ctx, env);
    // Capture metadata before alarm() starts: getAlarm() is null inside a
    // running alarm unless that invocation has itself set another alarm.
    ctx.blockConcurrencyWhile(async () => {
      this.paused = (await ctx.storage.getAlarm()) === PAUSED_ALARM;
    });
    if (pilotActive(env)) this.initializeSchema();
  }
  private initializeSchema() {
    policy(this.env);
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS limits (key TEXT PRIMARY KEY, start INTEGER NOT NULL, count INTEGER NOT NULL)",
    );
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS matches (id TEXT PRIMARY KEY, owner TEXT NOT NULL, expires INTEGER NOT NULL, active INTEGER NOT NULL, inactive_expires INTEGER NOT NULL DEFAULT 0)",
    );
    if (
      !this.ctx.storage.sql
        .exec("PRAGMA table_info(matches)")
        .toArray()
        .some((r: any) => r.name === "inactive_expires")
    )
      this.ctx.storage.sql.exec(
        "ALTER TABLE matches ADD COLUMN inactive_expires INTEGER NOT NULL DEFAULT 0",
      );
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS connections (user TEXT PRIMARY KEY, match_id TEXT NOT NULL, lease TEXT NOT NULL, expires INTEGER NOT NULL)",
    );
  }
  private clean(now: number) {
    policy(this.env);
    this.ctx.storage.sql.exec(
      "DELETE FROM limits WHERE start<?",
      now - 86400000,
    );
    this.ctx.storage.sql.exec("DELETE FROM matches WHERE expires<=?", now);
    this.ctx.storage.sql.exec("DELETE FROM connections WHERE expires<=?", now);
    this.ctx.storage.sql.exec(
      "UPDATE matches SET active=0,inactive_expires=0,expires=MIN(expires,?) WHERE active=1 AND inactive_expires>0 AND inactive_expires<=?",
      now + 3600000,
      now,
    );
    this.ctx.storage.sql.exec(
      "DELETE FROM connections WHERE match_id IN (SELECT id FROM matches WHERE active=0)",
    );
  }
  private nextInactiveDeadline(): number | null {
    const val = this.ctx.storage.sql
      .exec(
        "SELECT MIN(inactive_expires) AS next_exp FROM matches WHERE active=1 AND inactive_expires>0",
      )
      .one().next_exp;
    return typeof val === "number" && Number.isFinite(val) && val > 0
      ? val
      : null;
  }
  protected now() {
    return Date.now();
  }
  private checkLease(user: string, lease: unknown, now: number) {
    const row = this.ctx.storage.sql
      .exec("SELECT lease,match_id FROM connections WHERE user=?", user)
      .toArray()[0] as { lease: string; match_id: string } | undefined;
    if (!row || row.lease !== lease)
      throw new PilotError("session_superseded", 403);
    this.ctx.storage.sql.exec(
      "UPDATE matches SET inactive_expires=MAX(inactive_expires,?) WHERE id=? AND active=1",
      now + INACTIVITY_TTL,
      row.match_id,
    );
  }
  private budgets(budgets: Budget[], now: number, charge = true) {
    policy(this.env);
    const rows = budgets.map(([key, limit, window]) => {
      const start = Math.floor(now / window) * window;
      const old = this.ctx.storage.sql
        .exec("SELECT start,count FROM limits WHERE key=?", key)
        .toArray()[0] as any;
      const count = old?.start === start ? Number(old.count) : 0;
      if (count >= limit)
        throw new PilotError(
          "rate_limited",
          429,
          Math.ceil((start + window - now) / 1000),
        );
      return { key, start, count };
    });
    if (charge)
      for (const row of rows)
        this.ctx.storage.sql.exec(
          "INSERT INTO limits(key,start,count) VALUES(?,?,?) ON CONFLICT(key) DO UPDATE SET start=excluded.start,count=excluded.count",
          row.key,
          row.start,
          row.count + 1,
        );
  }
  async fetch(request: Request) {
    try {
      policy(this.env);
      const data = (await request.json()) as any;
      const parked =
        this.paused || (await this.ctx.storage.getAlarm()) === PAUSED_ALARM;
      const config = policy(this.env);
      this.initializeSchema();
      const now = this.now();
      let result: Record<string, unknown> = { ok: true };
      let denial: PilotError | undefined;
      // Synchronous SQL transaction makes global caps atomic across all matches.
      this.ctx.storage.transactionSync(() => {
        policy(this.env);
        // Preserve reservations across the pause. Auth leases and rate windows
        // retain their real wall-clock expiry and are never extended.
        if (parked)
          this.ctx.storage.sql.exec(
            "UPDATE matches SET expires=MAX(expires,?),inactive_expires=CASE WHEN inactive_expires>0 THEN MAX(inactive_expires,?) ELSE 0 END",
            now + MATCH_TTL,
            now + INACTIVITY_TTL,
          );
        try {
          this.clean(now);
          if (["preauth", "auth_failure"].includes(data.op)) {
            if (
              !Number.isInteger(data.bucket) ||
              data.bucket < 0 ||
              data.bucket >= 64
            )
              throw new PilotError("invalid_control", 400);
            // Authentication failures and preauth traffic must only throttle
            // their IP bucket; a shared budget lets one sender block everyone.
            const failure: Budget[] = [
              [`fail:${data.bucket}`, 10, 60000],
            ];
            if (data.op === "auth_failure") this.budgets(failure, now);
            else {
              this.budgets(failure, now, false);
              this.budgets(
                [
                  [`pre:${data.bucket}`, 120, 60000],
                ],
                now,
              );
            }
            return;
          }
          if (data.op === "finish") {
            if (!/^[0-9a-f]{32}$/.test(data.matchId))
              throw new PilotError("invalid_control", 400);
          } else if (["disconnect", "cancel"].includes(data.op)) {
            if (typeof data.user !== "string" || !UUID.test(data.user))
              throw new PilotError("invalid_control", 400);
          } else authorize(this.env, data.user);
          if (data.op === "http")
            this.budgets([[`http:${data.user}`, 60, 60000]], now);
          else if (data.op === "list") {
            this.budgets([[`list:${data.user}`, 12, 60000]], now);
            result = { ok: true, matches: this.ctx.storage.sql.exec(
              "SELECT id FROM matches WHERE active=1 AND expires>? ORDER BY id LIMIT ?", now, config.maxMatches
            ).toArray().map(row => row.id) };
          }
          else if (data.op === "join")
            this.budgets(
              [
                [`join:${data.user}`, 6, 60000],
                [`join10:${data.user}`, 12, 600000],
              ],
              now,
            );
          else if (data.op === "upgrade")
            this.budgets(
              [
                [`upgrade:${data.user}`, 6, 60000],
                [`upgradeh:${data.user}`, 20, 3600000],
              ],
              now,
            );
          else if (data.op === "ticket")
            this.budgets(
              [
                [`ticket:${data.user}`, 6, 60000],
                [`ticketh:${data.user}`, 30, 3600000],
              ],
              now,
            );
          else if (data.op === "gameplay" || data.op === "admit_gameplay") {
            // Lease fencing, activity touch and budget admission share the same
            // transaction. Check the live lease on every WebSocket message.
            if (data.op === "admit_gameplay")
              this.checkLease(data.user, data.lease, now);
            this.budgets(
              [
                [`game:${data.user}`, 120, 60000],
                [`game1:${data.user}`, 8, 1000],
              ],
              now,
            );
          }
          else if (data.op === "reserve" || data.op === "reserve_quickplay") {
            if (!/^[0-9a-f]{32}$/.test(data.matchId))
              throw new PilotError("invalid_control", 400);
            if (data.op === "reserve_quickplay") {
              const existing = this.ctx.storage.sql.exec(
                "SELECT owner FROM matches WHERE id=?", data.matchId,
              ).toArray()[0];
              if (existing?.owner === data.user) return;
            } else this.budgets(
              [
                [`create:${data.user}`, 2, 600000],
                [`created:${data.user}`, 6, 86400000],
                ["created:global", 500, 86400000],
              ],
              now,
            );
            const count = Number(
              this.ctx.storage.sql
                .exec("SELECT COUNT(*) AS n FROM matches WHERE active=1")
                .one().n,
            );
            if (count >= config.maxMatches)
              throw new PilotError("active_match_limit", 429, 60);
            this.ctx.storage.sql.exec(
              "INSERT INTO matches(id,owner,expires,active,inactive_expires) VALUES(?,?,?,1,?)",
              data.matchId,
              data.user,
              now + MATCH_TTL,
              now + INACTIVITY_TTL,
            );
          } else if (data.op === "access") {
            const row = this.ctx.storage.sql
              .exec("SELECT id FROM matches WHERE id=?", data.matchId)
              .toArray()[0];
            if (!row) throw new PilotError("not_found", 404);
            if (data.touch === true)
              this.ctx.storage.sql.exec(
                "UPDATE matches SET inactive_expires=MAX(inactive_expires,?) WHERE id=? AND active=1",
                now + INACTIVITY_TTL,
                data.matchId,
              );
          } else if (data.op === "resume") {
            // Private Match binding only, after authenticated membership checks.
            // Never recreate a missing reservation or bypass the active cap.
            if (!/^[0-9a-f]{32}$/.test(data.matchId))
              throw new PilotError("invalid_control", 400);
            const row = this.ctx.storage.sql
              .exec(
                "UPDATE matches SET expires=MAX(expires,?),inactive_expires=MAX(inactive_expires,?) WHERE id=? AND active=1 RETURNING id",
                now + MATCH_TTL,
                now + INACTIVITY_TTL,
                data.matchId,
              )
              .toArray()[0];
            if (!row) throw new PilotError("not_found", 404);
          } else if (data.op === "finish" || data.op === "cancel") {
            // Trusted private binding: matches finalize by ID; creators cancel reservations.
            if (data.op === "cancel")
              this.ctx.storage.sql.exec(
                "DELETE FROM matches WHERE id=? AND owner=?",
                data.matchId,
                data.user,
              );
            else
              this.ctx.storage.sql.exec(
                "UPDATE matches SET active=0,inactive_expires=0,expires=? WHERE id=?",
                now + (data.completed ? 7 * 86400000 : 3600000),
                data.matchId,
              );
          } else if (data.op === "connect") {
            if (
              !/^[0-9a-f]{32}$/.test(data.matchId) ||
              !Number.isSafeInteger(data.expiresAt) ||
              data.expiresAt <= now
            )
              throw new PilotError("invalid_control", 400);
            this.budgets(
              [
                [`connect:${data.user}`, 6, 60000],
                [`connecth:${data.user}`, 20, 3600000],
              ],
              now,
            );
            const existing = this.ctx.storage.sql
              .exec("SELECT match_id FROM connections WHERE user=?", data.user)
              .toArray()[0] as any;
            if (existing && existing.match_id !== data.matchId)
              throw new PilotError("connection_limit", 429, 5);
            const lease = crypto.randomUUID();
            this.ctx.storage.sql.exec(
              "INSERT INTO connections(user,match_id,lease,expires) VALUES(?,?,?,?) ON CONFLICT(user) DO UPDATE SET lease=excluded.lease,expires=excluded.expires",
              data.user,
              data.matchId,
              lease,
              Math.min(data.expiresAt, now + MATCH_TTL),
            );
            this.ctx.storage.sql.exec(
              "UPDATE matches SET inactive_expires=MAX(inactive_expires,?) WHERE id=? AND active=1",
              now + INACTIVITY_TTL,
              data.matchId,
            );
            result = { ok: true, lease };
          } else if (data.op === "lease_check") {
            this.checkLease(data.user, data.lease, now);
          } else if (data.op === "disconnect") {
            const existing = this.ctx.storage.sql
              .exec(
                "SELECT match_id FROM connections WHERE user=? AND lease=?",
                data.user,
                data.lease,
              )
              .toArray()[0] as { match_id: string } | undefined;
            this.ctx.storage.sql.exec(
              "DELETE FROM connections WHERE user=? AND lease=?",
              data.user,
              data.lease,
            );
            if (existing)
              this.ctx.storage.sql.exec(
                "UPDATE matches SET inactive_expires=? WHERE id=? AND active=1",
                now + INACTIVITY_TTL,
                existing.match_id,
              );
          } else throw new PilotError("invalid_control", 400);
        } catch (e) {
          if (e instanceof PilotError) denial = e;
          else throw e;
        }
      });
      const alarm = await this.ctx.storage.getAlarm();
      if (!pilotActive(this.env)) await this.pause();
      else {
        const nextInactive = this.nextInactiveDeadline();
        const targetAlarm = Math.max(
          now + 1,
          nextInactive !== null ? Math.min(now + 60000, nextInactive) : now + 60000,
        );
        if (parked || alarm === null || (nextInactive !== null && alarm > nextInactive)) {
          await this.ctx.storage.setAlarm(targetAlarm);
          this.paused = false;
        }
      }
      if (denial) throw denial;
      return Response.json(result);
    } catch (e) {
      const known = e instanceof PilotError;
      const message = e instanceof Error ? e.message : "";
      const error = known
        ? e.code
        : [
              "pilot_disabled",
              "pilot_config_invalid",
              "pilot_forbidden",
            ].includes(message)
          ? message
          : "pilot_unavailable";
      return Response.json(
        { error, retryAfter: known ? e.retryAfter : 0 },
        { status: known ? e.status : error === "pilot_forbidden" ? 403 : 503 },
      );
    }
  }
  async alarm() {
    if (!pilotActive(this.env)) {
      await this.pause();
      return;
    }
    // A parked alarm is resumed only by a control request, never a retry.
    if (this.paused || (await this.ctx.storage.getAlarm()) === PAUSED_ALARM) {
      await this.pause();
      return;
    }
    if (!pilotActive(this.env)) {
      await this.pause();
      return;
    }
    this.initializeSchema();
    const now = this.now();
    this.ctx.storage.transactionSync(() => this.clean(now));
    // Coarse cleanup only while rows need it; no per-second polling.
    const n = Number(
      this.ctx.storage.sql
        .exec(
          "SELECT (SELECT COUNT(*) FROM limits)+(SELECT COUNT(*) FROM matches)+(SELECT COUNT(*) FROM connections) AS n",
        )
        .one().n,
    );
    const nextInactive = this.nextInactiveDeadline();
    if (nextInactive !== null) {
      await this.ctx.storage.setAlarm(Math.max(now + 1, nextInactive));
    } else if (n) {
      await this.ctx.storage.setAlarm(now + 3600000);
    }
  }
}
