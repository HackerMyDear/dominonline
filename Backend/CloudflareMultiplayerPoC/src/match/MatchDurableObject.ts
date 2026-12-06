import { DurableObject } from "cloudflare:workers";
import {
  apply,
  createMatch,
  finalResult,
  onDeadline,
  resumeTimers,
  privateState,
  publicState,
  socialEvent,
  reactionWindow,
  type Match,
  type Action,
} from "./MatchEngine";
import { tablePropsHeader } from "./TableProps";
import { socialRosterActive, syncSocialRoster } from "./SocialRoster";
import { verifyTableProps, verifyTableGift } from "./TableCosmeticVerification";
import {
  TOURNAMENT_KEY, TOURNAMENT_HEARTBEAT, tournamentEnabled, pendingTournament, tournamentObjectName,
  bootstrapTournament, refreshTournament, saveTournament, tournamentCommand,
  admitTournament, connectTournament, disconnectTournament, flushTournamentDisconnects,
  heartbeatTournament, completeTournament, type TournamentHostState,
} from "../tournaments/TournamentHost";
import { parseEnvelope } from "../protocol/validation";
import { parseSocialEnvelope, parseSocialHello, socialHeader, type SocialMessage } from "../protocol/validation";
import { readLimited } from "../protocol/validation";
import {
  FAIR_PLAY_HEADER, noteAway, noteBack, noteDeadline, noteManual, noteTransition,
  presenceMessage, stripFairPlay, withFairPlay,
} from "./FairPlayTracker";
import type { Env } from "../worker";
import { QUICKPLAY_JOIN_TTL, type QuickPlayPlayer } from "../quickplay/QuickPlayQueue";
import { playerAccess, PLAYER_ACCESS_TTL } from "../auth/PlayerAccess";
import {
  forwardFinalizations,
  pendingFinalizations,
} from "../results/ResultForwarder";
import {
  authorize,
  guard,
  permitted,
  MATCH_TTL,
  INACTIVITY_TTL,
  MAX_RECEIPTS,
  PilotError,
  policy,
  pilotActive,
  parkAlarm,
  PAUSED_ALARM,
} from "../pilot/policy";

type Attachment = {
  user: string;
  expiresAt: number;
  session: string;
  window: number;
  count: number;
  secondWindow: number;
  secondCount: number;
  lease: string;
  tableProps?: boolean;
  roomModes?: boolean;
  /** Client sent x-domino-room-modes: 2 and understands chaos fields. */
  chaosAware?: boolean;
  accessCheckAt?: number;
  social?: boolean;
  spectator?: boolean;
  fairPlay?: boolean;
};
type FinalizationRetry = { attempts: number; firstFailure: number; nextAt: number };
const FINALIZATION_RETRY_KEY = "finalization_retry";
const FINALIZATION_RETRY_DELAYS = [5000, 30000, 300000, 3600000];
const FINALIZATION_RETENTION = 7 * 86400000;
const response = (value: unknown, status = 200) =>
  new Response(JSON.stringify(value), {
    status,
    headers: {
      "content-type": "application/json",
      "cache-control": "no-store",
    },
  });
const error = (code: string, status = 400) =>
  response(
    { v: 1, type: "error", error: code, serverTime: Date.now() },
    status,
  );
const hash = async (token: string) =>
  Array.from(
    new Uint8Array(
      await crypto.subtle.digest("SHA-256", new TextEncoder().encode(token)),
    ),
    (x) => x.toString(16).padStart(2, "0"),
  ).join("");
const randomToken = () => {
  const b = new Uint8Array(32);
  crypto.getRandomValues(b);
  return Array.from(b, (x) => x.toString(16).padStart(2, "0")).join("");
};
function difference(before: Match, after: Match): Record<string, unknown> {
  const a = publicState(before, true, true) as Record<string, unknown>,
    b = publicState(after, true, true) as Record<string, unknown>,
    patch: Record<string, unknown> = {};
  for (const key of Object.keys(b))
    if (key !== "board" && JSON.stringify(a[key]) !== JSON.stringify(b[key]))
      patch[key] = b[key];
  if (after.board.length === before.board.length + 1)
    patch.placement =
      after.board.find((t) => t.sequence === before.sequence) ?? null;
  else if (JSON.stringify(after.board) !== JSON.stringify(before.board))
    patch.board = after.board;
  return patch;
}
export class MatchDurableObject extends DurableObject<Env> {
  private paused = false;
  private socialRosterEnabled = false;
  private socialRosterPhase: boolean | null = null;
  private socialRosterValidUntil = 0;
  private socialSync: Promise<void> = Promise.resolve();
  private verifiedGiftReceipts = new Set<string>();
  private tablePropAssignments = new Map<string, number>();
  private tournamentQueue: Promise<unknown> = Promise.resolve();
  // Serialize service transitions across HTTP, alarms and socket close events.
  // The engine's existing storage transactions still own gameplay revisions.
  private tournamentOperation<T>(op: (host: TournamentHostState) => Promise<T>): Promise<T> {
    const run = async () => {
      const host = await this.ctx.storage.get<TournamentHostState>(TOURNAMENT_KEY);
      if (!host || !tournamentEnabled(this.env)) throw Error("tournament_unavailable");
      return op(host);
    };
    const task = this.tournamentQueue.then(run, run);
    this.tournamentQueue = task.catch(() => {});
    return task;
  }
  private initializeTournament(host: TournamentHostState) {
    if (this.read()) return;
    this.initializeSchema();
    const m = createMatch(tournamentObjectName(host.pending.session_id), host.pending.players[0].user_id, this.now());
    m.players = host.pending.players.map(p => ({ userId: p.user_id, seat: p.seat, ready: true }));
    m.status = "lobby_ready";
    m.expiresAt = Date.parse(host.pending.expires_at);
    this.ctx.storage.sql.exec("INSERT INTO state(id,payload,inactive_expires) VALUES(1,?,0)", JSON.stringify(m));
  }
  private async tournamentPulse() {
    await this.tournamentOperation(async host => {
      if (host.done) return;
      // Pre-arm even on network failure, including a claim with no engine row yet.
      host.nextAt = this.now() + TOURNAMENT_HEARTBEAT;
      await saveTournament(this.ctx.storage, host);
      await this.ctx.storage.setAlarm(host.nextAt);
      if (this.now() >= Date.parse(host.pending.expires_at)) {
        host.done = true;
        await saveTournament(this.ctx.storage, host);
        console.error("TOURNAMENT_SESSION_EXPIRED", host.pending.session_id);
        if (!this.read()) {
          await this.ctx.storage.deleteAlarm();
          await this.ctx.storage.deleteAll();
        }
        return;
      }
      await refreshTournament(this.ctx.storage, this.env, host);
      this.initializeTournament(host);
      await flushTournamentDisconnects(this.ctx.storage, this.env, host);
      // Re-read after network I/O: a gameplay action may have completed meanwhile.
      let m = this.read()!;
      if (m.status === "abandoned") {
        await tournamentCommand(this.env, host, "failure");
        host.done = true;
        await saveTournament(this.ctx.storage, host);
        return;
      }
      // Four real accepted WebSockets, not four calls to /join, start the game.
      const liveUsers = new Set(this.ctx.getWebSockets().filter(ws => {
        const a = ws.deserializeAttachment() as Attachment | null;
        if (!a || a.expiresAt <= this.now() || ws.readyState !== WebSocket.OPEN) return false;
        const latest = this.ctx.storage.sql.exec("SELECT session FROM sessions WHERE user=?", a.user).toArray()[0] as { session: string } | undefined;
        return latest?.session === a.session;
      }).map(ws => (ws.deserializeAttachment() as Attachment).user));
      if (m.status === "lobby_ready" && host.pending.players.every(p => liveUsers.has(p.user_id)) &&
          host.registration!.players.every(p => p.assignment_status === "connected")) {
        const before = m;
        m = apply(m, m.owner, { type: "start_match", target: 6 }, this.now());
        this.ctx.storage.sql.exec("UPDATE state SET payload=? WHERE id=1", JSON.stringify(m));
        this.broadcast(before, m, null);
      }
      await heartbeatTournament(this.ctx.storage, this.env, host, m);
      if (m.status === "completed") {
        if (await completeTournament(this.ctx.storage, this.env, host, m)) {
          // Use the same authority outbox/receipt helper as normal games, while
          // categorically keeping these rows away from the online finalizer.
          for (const row of pendingFinalizations(this.ctx.storage.sql))
            this.ctx.storage.sql.exec("INSERT OR IGNORE INTO forwarded_finalizations(id,forwarded_at) VALUES(?,?)", row.id, this.now());
          await this.ctx.storage.delete(FINALIZATION_RETRY_KEY);
        }
      }
    });
  }
  protected now() {
    return Date.now();
  }
  private async pause() {
    const startup = await this.ctx.storage.get<TournamentHostState>(TOURNAMENT_KEY);
    if (startup && !startup.registration && this.now() < startup.startupRetryUntil) {
      // A claim vanishes from pending before register. Preserve a bounded
      // wakeup through SQL's three-minute startup window so a brief toggle
      // cannot strand the only copy of its credentials. No service I/O while off.
      this.paused = false;
      await this.ctx.storage.setAlarm(Math.min(this.now() + TOURNAMENT_HEARTBEAT, startup.startupRetryUntil));
      return;
    }
    this.paused = true;
    await parkAlarm(this.ctx.storage);
  }
  constructor(ctx: DurableObjectState, env: Env) {
    super(ctx, env);
    // Capture metadata before alarm() starts: getAlarm() is null inside a
    // running alarm unless that invocation has itself set another alarm.
    ctx.blockConcurrencyWhile(async () => {
      this.paused = (await ctx.storage.getAlarm()) === PAUSED_ALARM;
    });
    if (pilotActive(env) && this.schemaExists()) this.initializeSchema();
  }
  private schemaExists() {
    return (
      this.ctx.storage.sql
        .exec(
          "SELECT name FROM sqlite_master WHERE type='table' AND name='state'",
        )
        .toArray().length > 0
    );
  }
  private initializeSchema() {
    policy(this.env);
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS state (id INTEGER PRIMARY KEY CHECK(id=1), payload TEXT NOT NULL, inactive_expires INTEGER NOT NULL DEFAULT 0)",
    );
    if (
      !this.ctx.storage.sql
        .exec("PRAGMA table_info(state)")
        .toArray()
        .some((r: any) => r.name === "inactive_expires")
    )
      this.ctx.storage.sql.exec(
        "ALTER TABLE state ADD COLUMN inactive_expires INTEGER NOT NULL DEFAULT 0",
      );
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS requests (user TEXT NOT NULL, move_id TEXT NOT NULL, input TEXT NOT NULL, result TEXT NOT NULL, PRIMARY KEY(user,move_id))",
    );
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS tickets (hash TEXT PRIMARY KEY, user TEXT NOT NULL, expires INTEGER NOT NULL, auth_expires INTEGER NOT NULL)",
    );
    if (
      !this.ctx.storage.sql
        .exec("PRAGMA table_info(tickets)")
        .toArray()
        .some((r: any) => r.name === "auth_expires")
    )
      this.ctx.storage.sql.exec(
        "ALTER TABLE tickets ADD COLUMN auth_expires INTEGER NOT NULL DEFAULT 0",
      );
    if (!this.ctx.storage.sql.exec("PRAGMA table_info(tickets)").toArray()
      .some((r: any) => r.name === "spectator"))
      this.ctx.storage.sql.exec("ALTER TABLE tickets ADD COLUMN spectator INTEGER NOT NULL DEFAULT 0");
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS events (version INTEGER PRIMARY KEY, payload TEXT NOT NULL)",
    );
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS social_rate (seat INTEGER PRIMARY KEY CHECK(seat BETWEEN 0 AND 3), reactions TEXT NOT NULL)",
    );
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS social_gifts (target_user TEXT PRIMARY KEY, item_key TEXT NOT NULL)",
    );
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS social_rematch (user TEXT PRIMARY KEY, room TEXT NOT NULL)",
    );
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS social_gift_events (event_id TEXT PRIMARY KEY, sender TEXT NOT NULL, payload TEXT NOT NULL, created_at INTEGER NOT NULL)",
    );
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS finalizations (id TEXT PRIMARY KEY, payload TEXT NOT NULL)",
    );
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS sessions (user TEXT PRIMARY KEY, session TEXT NOT NULL)",
    );
    this.ctx.storage.sql.exec(
      "CREATE TABLE IF NOT EXISTS quota (id INTEGER PRIMARY KEY CHECK(id=1), receipts INTEGER NOT NULL)",
    );
    if (
      !this.ctx.storage.sql
        .exec("SELECT receipts FROM quota WHERE id=1")
        .toArray().length
    )
      this.ctx.storage.sql.exec(
        "INSERT INTO quota(id,receipts) SELECT 1,COUNT(*) FROM requests",
      );
  }
  private read(): Match | null {
    if (!this.schemaExists()) return null;
    const row = this.ctx.storage.sql
      .exec("SELECT payload FROM state WHERE id=1")
      .toArray()[0] as { payload: string } | undefined;
    return row ? (JSON.parse(row.payload) as Match) : null;
  }
  private inactiveDeadline(): number {
    if (!this.schemaExists()) return 0;
    const row = this.ctx.storage.sql
      .exec("SELECT inactive_expires FROM state WHERE id=1")
      .toArray()[0] as { inactive_expires?: number } | undefined;
    return typeof row?.inactive_expires === "number" &&
      Number.isFinite(row.inactive_expires) &&
      row.inactive_expires > 0
      ? row.inactive_expires
      : 0;
  }
  private nextInactive(m: Match, now: number): number {
    return m.status === "completed" || m.status === "abandoned"
      ? 0
      : now + INACTIVITY_TTL;
  }
  private touchActivity(m: Match, now: number) {
    if (!this.schemaExists()) return;
    this.ctx.storage.sql.exec(
      "UPDATE state SET inactive_expires=? WHERE id=1",
      this.nextInactive(m, now),
    );
  }
  private async schedule(m: Match) {
    if (!pilotActive(this.env)) {
      await this.pause();
      return;
    }
    const now = this.now();
    const time =
      m.status === "playing"
        ? m.deadline
        : m.status === "extension_vote"
          ? m.voteDeadline
          : m.status === "round_completed"
            ? m.deadline
            : m.expiresAt;
    const inactive = this.inactiveDeadline();
    const inactiveTarget =
      inactive > 0 && m.status !== "completed" && m.status !== "abandoned"
        ? inactive
        : Infinity;
    const retry = await this.ctx.storage.get<FinalizationRetry>(
      FINALIZATION_RETRY_KEY,
    );
    const retryTarget = retry?.nextAt ?? Infinity;
    const tournament = await this.ctx.storage.get<TournamentHostState>(TOURNAMENT_KEY);
    const retainingResult = m.expiresAt <= now && !!retry;
    const matchTarget = retainingResult ? Infinity : m.expiresAt;
    const accessChecks = this.env.SUPABASE_SERVICE_ROLE_KEY
      ? this.ctx.getWebSockets().flatMap(ws => {
          const a = ws.deserializeAttachment() as Attachment | null;
          return a && ws.readyState === WebSocket.OPEN ? [a.accessCheckAt ?? a.window + PLAYER_ACCESS_TTL] : [];
        })
      : [];
    const expiries = this.ctx
      .getWebSockets()
      .map(
        (ws) =>
          (ws.deserializeAttachment() as Attachment | null)?.expiresAt ??
          Infinity,
      )
      .filter((t) => t > now);
    await this.ctx.storage.setAlarm(
      Math.max(
        now + 1,
        Math.min(
          retainingResult ? Infinity : (time ?? m.expiresAt),
          matchTarget,
          retryTarget,
          tournament && !tournament.done ? tournament.nextAt : Infinity,
          inactiveTarget,
          m.quickPlayJoinBy ?? Infinity,
          ...accessChecks,
          socialRosterActive(m, now) ? now + 60000 : Infinity,
          ...expiries,
        ),
      ),
    );
    this.paused = false;
  }
  private async release(ws: WebSocket) {
    if (!pilotActive(this.env)) {
      await this.pause();
      return;
    }
    const a = ws.deserializeAttachment() as Attachment | null;
    if (a && await this.ctx.storage.get(TOURNAMENT_KEY)) {
      const latest = this.ctx.storage.sql.exec("SELECT session FROM sessions WHERE user=?", a.user).toArray()[0] as { session: string } | undefined;
      if (latest?.session === a.session) {
        try {
          await this.tournamentOperation(host => {
            // The queue may have yielded to a replacement socket since the
            // first check; fence the old close again at the service transition.
            const current = this.ctx.storage.sql.exec("SELECT session FROM sessions WHERE user=?", a.user).toArray()[0] as { session: string } | undefined;
            if (host.done || current?.session !== a.session) return Promise.resolve();
            // Error and close callbacks can both arrive for one socket. Retire
            // its local generation before I/O so a duplicate cannot revoke the
            // next SQL admission while it is waiting for a new WebSocket.
            this.ctx.storage.sql.exec("DELETE FROM sessions WHERE user=? AND session=?", a.user, a.session);
            return disconnectTournament(this.ctx.storage, this.env, host, a.user);
          });
        } catch { console.error("TOURNAMENT_DISCONNECT_RETRY"); }
      }
    }
    if (a && !a.spectator) {
      const latest = this.schemaExists()
        ? this.ctx.storage.sql.exec("SELECT session FROM sessions WHERE user=?", a.user).toArray()[0] as { session: string } | undefined
        : undefined;
      const m = latest?.session === a.session ? this.read() : null;
      if (m && noteAway(this.ctx.storage.sql, m, a.user, this.now())) this.broadcastPresence(m, ws);
    }
    if (a?.lease)
      await guard(this.env, { op: "disconnect", user: a.user, lease: a.lease, touch: !a.spectator });
  }
  /** Opted-in clients learn why their own reward was withheld (never other players'). */
  private fairPlayNotice(id: string, user: string): { fairPlayNotice?: string } {
    const sql = this.ctx.storage.sql;
    if (!sql.exec("SELECT name FROM sqlite_master WHERE type='table' AND name='finalization_fair_play'").toArray().length) return {};
    const row = sql.exec("SELECT data FROM finalization_fair_play WHERE id=?", id).toArray()[0] as { data?: string } | undefined;
    if (typeof row?.data !== "string") return {};
    const reason = (JSON.parse(row.data) as Record<string, unknown>)[user];
    return typeof reason === "string" ? { fairPlayNotice: reason } : {};
  }
  private sendPresence(ws: WebSocket, m: Match) {
    const a = ws.deserializeAttachment() as Attachment | null;
    if (!a?.fairPlay || a.expiresAt <= this.now() || ws.readyState !== WebSocket.OPEN) return;
    if (!["dealing", "playing", "round_completed", "starting_next_round", "extension_vote"].includes(m.status)) return;
    const latest = this.ctx.storage.sql.exec("SELECT session FROM sessions WHERE user=?", a.user).toArray()[0] as { session: string } | undefined;
    if (latest?.session !== a.session) return;
    if (!this.member(m, a.user) && !a.spectator) return;
    this.send(ws, presenceMessage(this.ctx.storage.sql, m, this.now()));
  }
  /** "Ədalətli stol": tell opted-in sockets who left or stopped responding. */
  private broadcastPresence(m: Match, skip?: WebSocket) {
    if (!pilotActive(this.env)) return;
    for (const ws of this.ctx.getWebSockets()) if (ws !== skip) this.sendPresence(ws, m);
  }
  private async finish(m: Match) {
    if (!pilotActive(this.env)) return;
    if (await this.ctx.storage.get(TOURNAMENT_KEY)) {
      if (["completed", "abandoned"].includes(m.status)) {
        try { await this.tournamentPulse(); }
        catch { console.error("TOURNAMENT_FINALIZATION_RETRY"); }
      }
      return;
    }
    // Establish the outbox retry independently of the pilot registry RPC.
    if (m.status === "completed") await this.retryFinalizations(m);
    if (["completed", "abandoned"].includes(m.status))
      await guard(this.env, {
        op: "finish",
        matchId: m.id,
        completed: m.status === "completed",
      });
  }
  private async retryFinalizations(m: Match) {
    if (await this.ctx.storage.get(TOURNAMENT_KEY)) {
      try { await this.tournamentPulse(); }
      catch { console.error("TOURNAMENT_FINALIZATION_RETRY"); }
      return;
    }
    const now = this.now();
    const previous = await this.ctx.storage.get<FinalizationRetry>(
      FINALIZATION_RETRY_KEY,
    );
    if (previous && previous.nextAt > now) return;
    if (pendingFinalizations(this.ctx.storage.sql).length === 0) {
      await this.ctx.storage.delete(FINALIZATION_RETRY_KEY);
      return;
    }
    const attempts = (previous?.attempts ?? 0) + 1;
    const firstFailure = previous?.firstFailure ?? now;
    const delay = FINALIZATION_RETRY_DELAYS[
      Math.min(attempts - 1, FINALIZATION_RETRY_DELAYS.length - 1)
    ];
    const dropAt = firstFailure + FINALIZATION_RETENTION;
    const retry = {
      attempts,
      firstFailure,
      nextAt: dropAt > now ? Math.min(now + delay, dropAt) : now + delay,
    };
    // Persist an alarm before the network call so eviction cannot strand the outbox.
    await this.ctx.storage.put(FINALIZATION_RETRY_KEY, retry);
    await this.schedule(m);
    let pending: number;
    try {
      ({ pending } = await forwardFinalizations(this.ctx.storage.sql, this.env));
    } catch (e) {
      console.error("DOMINO_FINALIZATION_FORWARD_ERROR", String(e));
      pending = pendingFinalizations(this.ctx.storage.sql).length;
    }
    if (pending === 0) {
      await this.ctx.storage.delete(FINALIZATION_RETRY_KEY);
    } else if (this.now() - retry.firstFailure >= FINALIZATION_RETENTION) {
      for (const row of pendingFinalizations(this.ctx.storage.sql)) {
        console.error(JSON.stringify({
          event: "DOMINO_FINALIZATION_DROPPED",
          matchId: m.id,
          id: row.id,
          attempts,
          firstFailure,
          payload: row.payload,
        }));
        this.ctx.storage.sql.exec("DELETE FROM finalizations WHERE id=?", row.id);
      }
      await this.ctx.storage.delete(FINALIZATION_RETRY_KEY);
    }
    // At expiry the caller performs cleanup. Scheduling an immediate expired
    // alarm here could race that cleanup while the network request is yielding.
    if (
      m.expiresAt > this.now() ||
      pendingFinalizations(this.ctx.storage.sql).length > 0
    )
      await this.schedule(m);
  }

  private member(m: Match, user: string) {
    return m.players.some(p => p.userId === user && !m.botSeats?.includes(p.seat!));
  }
  private watching(m: Match, a: Attachment) {
    return a.spectator === true && !this.member(m, a.user);
  }
  private spectatorCount(m: Match) {
    return this.ctx.getWebSockets().filter(ws => {
      const a = ws.deserializeAttachment() as Attachment | null;
      return ws.readyState === WebSocket.OPEN && a && this.watching(m, a);
    }).length;
  }
  private spectatorPhase(m: Match) {
    return m.expiresAt > this.now() && ["waiting", "lobby_ready", "playing", "round_completed", "extension_vote", "completed"].includes(m.status);
  }
  private ensureMember(m: Match, user: string) {
    if (!this.member(m, user))
      throw Error("not_member");
  }
  private send(ws: WebSocket, value: unknown) {
    try {
      ws.send(JSON.stringify(value));
    } catch {
      /* disconnected */
    }
  }
  private socialSocket(ws: WebSocket, m: Match): Attachment | null {
    const a = ws.deserializeAttachment() as Attachment | null;
    if (!a?.social || a.expiresAt <= this.now() || !permitted(this.env, a.user) ||
        (!this.member(m, a.user) && !a.spectator)) return null;
    const latest = this.ctx.storage.sql.exec(
      "SELECT session FROM sessions WHERE user=?", a.user,
    ).toArray()[0] as { session: string } | undefined;
    return latest?.session === a.session ? a : null;
  }
  private sendSocialState(ws: WebSocket, m: Match) {
    const a = this.socialSocket(ws, m);
    if (!a || this.watching(m, a)) return;
    const active = socialRosterActive(m, this.now());
    const gifts = new Map((this.ctx.storage.sql.exec("SELECT target_user,item_key FROM social_gifts")
      .toArray() as { target_user: string; item_key: string }[]).map(g => [g.target_user, g.item_key]));
    this.send(ws, { v: 1, type: "social_state", matchId: m.id,
      giftsEnabled: active && this.socialRosterEnabled && this.socialRosterValidUntil > this.now(),
      seats: m.players.filter(p => p.seat !== null).sort((a,b) => a.seat! - b.seat!).map(p => ({
        seat: p.seat, userId: p.userId, giftedDrinkKey: active ? gifts.get(p.userId) ?? "" : "",
      })),
    });
  }
  private sendRematchOffers(ws: WebSocket, m: Match) {
    const a = this.socialSocket(ws, m);
    if (!a || !this.watching(m, a) || m.status !== "completed") return;
    // A shared-link arrival may subscribe after the offer was broadcast.
    for (const row of this.ctx.storage.sql.exec("SELECT user,room FROM social_rematch").toArray()) {
      if (!this.member(m, row.user as string)) continue;
      this.send(ws, socialEvent(m, row.user as string,
        { type: "rematch_offer", roomId: row.room as string }, this.now()));
    }
  }
  private broadcastSocialState(m: Match) {
    for (const ws of this.ctx.getWebSockets()) this.sendSocialState(ws, m);
  }
  private refreshSocialRoster(force = false): Promise<void> {
    const sync = async () => {
      const m = this.read();
      if (!m || !pilotActive(this.env) || this.paused) {
        this.socialRosterEnabled = false;
        return;
      }
      const active = socialRosterActive(m, this.now());
      if (!force && this.socialRosterPhase === active && this.socialRosterValidUntil > this.now()) return;
      this.socialRosterEnabled = await syncSocialRoster(this.env, m);
      this.socialRosterPhase = active;
      this.socialRosterValidUntil = this.now() + 60000;
      // Schedule the next bridge refresh independently of gameplay deadlines.
      const current = this.read();
      if (current && active) await this.schedule(current);
    };
    this.socialSync = this.socialSync.then(sync, sync);
    return this.socialSync;
  }
  private updateSocialRoster() {
    // This promise is outside the gameplay transaction and ACK path. A failed
    // service RPC disables only paid gifts; turn/reaction processing continues.
    this.ctx.waitUntil(this.refreshSocialRoster().then(() => {
      const current = this.read();
      if (current) this.broadcastSocialState(current);
    }).catch(() => { this.socialRosterEnabled = false; }));
  }
  private async broadcastSocial(user: string, social: SocialMessage, source: WebSocket) {
    let m = this.read();
    if (!m) throw Error("not_found");
    // Validate the sender/target before spending a service RPC. Legacy local
    // event rows are not payment evidence: only an explicit RPC true is cached.
    socialEvent(m, user, social, this.now());
    if (social.type === "table_gift") {
      const key = JSON.stringify([user, social.eventId, social.itemKey]);
      if (!this.verifiedGiftReceipts.has(key)) {
        if (!this.socialRosterEnabled || this.socialRosterValidUntil <= this.now()) return;
        if (!await verifyTableGift(this.env, user, social.eventId, social.itemKey)) return;
        this.verifiedGiftReceipts.add(key);
        if (this.verifiedGiftReceipts.size > 256)
          this.verifiedGiftReceipts.delete(this.verifiedGiftReceipts.values().next().value!);
      }
      // The RPC yielded: a reconnect, departure or completion may have raced it.
      m = this.read();
      if (!m || !pilotActive(this.env) || this.paused || !this.socialSocket(source, m)) return;
    }
    const now = this.now();
    const event = socialEvent(m, user, social, now);
    if (social.type === "rematch_offer") {
      // One offer per player per finished table; a retry of the same room is echoed.
      const prior = this.ctx.storage.sql.exec(
        "SELECT room FROM social_rematch WHERE user=?", user,
      ).toArray()[0] as { room: string } | undefined;
      if (prior) {
        if (prior.room === social.roomId && this.socialSocket(source, m)) this.send(source, event);
        return;
      }
      this.ctx.storage.sql.exec("INSERT INTO social_rematch(user,room) VALUES(?,?)", user, social.roomId);
    } else if (social.type === "reaction") {
      const row = this.ctx.storage.sql.exec(
        "SELECT reactions FROM social_rate WHERE seat=?", event.seat,
      ).toArray()[0] as { reactions: string } | undefined;
      const history = reactionWindow(row ? JSON.parse(row.reactions) : [], now);
      if (!history) return;
      this.ctx.storage.sql.exec(
        "INSERT INTO social_rate(seat,reactions) VALUES(?,?) ON CONFLICT(seat) DO UPDATE SET reactions=excluded.reactions",
        event.seat, JSON.stringify(history),
      );
    } else {
      const prior = this.ctx.storage.sql.exec(
        "SELECT sender,payload FROM social_gift_events WHERE event_id=?", social.eventId,
      ).toArray()[0] as { sender: string; payload: string } | undefined;
      if (prior) {
        if (prior.sender !== user || prior.payload !== JSON.stringify(social)) throw Error("malformed_message");
        // Delivery acknowledgment may have been lost after the gift was
        // persisted. Echo only to its owner, including during bridge outages.
        if (this.socialSocket(source, m)) this.send(source, event);
        return;
      }
      if (!this.socialRosterEnabled || this.socialRosterValidUntil <= now) return;
      // Payment has been verified above; persist before broadcasting so retries
      // only acknowledge the owner and never duplicate the observer bubble.
      this.ctx.storage.sql.exec(
        "INSERT INTO social_gift_events(event_id,sender,payload,created_at) VALUES(?,?,?,?)",
        social.eventId, user, JSON.stringify(social), now,
      );
      this.ctx.storage.sql.exec(
        "DELETE FROM social_gift_events WHERE event_id NOT IN (SELECT event_id FROM social_gift_events ORDER BY created_at DESC,event_id DESC LIMIT 256)",
      );
      const target = m.players.find(p => p.seat === social.toSeat)!;
      this.ctx.storage.sql.exec(
        "INSERT INTO social_gifts(target_user,item_key) VALUES(?,?) ON CONFLICT(target_user) DO UPDATE SET item_key=excluded.item_key",
        target.userId, social.itemKey,
      );
    }
    for (const target of this.ctx.getWebSockets()) {
      const a = this.socialSocket(target, m);
      if (a && (!this.watching(m, a) || social.type === "rematch_offer")) this.send(target, event);
    }
    if (social.type === "table_gift") this.broadcastSocialState(m);
  }
  private broadcast(before: Match, after: Match, moveId: string | null, onlySocket?: WebSocket) {
    if (!pilotActive(this.env)) return;
    const gameplayChanged = before.version !== after.version;
    const playersChanged = JSON.stringify(before.players) !== JSON.stringify(after.players);
    const event = gameplayChanged ? {
      v: 1,
      type: "event",
      matchId: after.id,
      stateVersion: after.version,
      moveId,
      serverTime: Date.now(),
      patch: difference(before, after),
    } : null;
    const legacyEvent = event?.patch.players
      ? { ...event, patch: { ...event.patch, players: publicState(after, false).players } }
      : event;
    const dealt =
      after.status === "playing" &&
      after.board.length === 0 &&
      (before.round !== after.round ||
        before.status !== "playing" ||
        JSON.stringify(before.hands) !== JSON.stringify(after.hands));
    for (const ws of this.ctx.getWebSockets()) {
      if (onlySocket && ws !== onlySocket) continue;
      const a = ws.deserializeAttachment() as Attachment | null;
      if (!a) continue;
      if (!permitted(this.env, a.user)) {
        ws.close(4003, "pilot_forbidden");
        continue;
      }
      if (a.expiresAt <= Date.now()) {
        ws.close(4001, "auth_expired");
        continue;
      }
      const latest = this.ctx.storage.sql
        .exec("SELECT session FROM sessions WHERE user=?", a.user)
        .toArray()[0] as { session: string } | undefined;
      if (latest?.session !== a.session) continue;
      if (!this.member(after, a.user) && !a.spectator) {
        ws.close(4003, "not_member");
        continue;
      }
      if (a.spectator && this.member(after, a.user)) {
        a.spectator = false;
        ws.serializeAttachment(a);
      }
      if (!gameplayChanged && !a.tableProps) continue;
      if (event) {
        const outgoing = a.tableProps ? event : legacyEvent!;
        if (a.roomModes && a.chaosAware) this.send(ws, outgoing);
        else if (a.roomModes) {
          const { chaos: _chaos, chaosRule: _rule, ...patch } = outgoing.patch;
          this.send(ws, { ...outgoing, patch });
        }
        else {
          const { mode: _mode, bot_seats: _bots, chaos: _chaos, chaosRule: _rule, ...patch } = outgoing.patch;
          this.send(ws, { ...outgoing, patch });
        }
      }
      if (dealt || playersChanged || before.owner !== after.owner || onlySocket)
        this.send(ws, {
          v: 1,
          type: "private_snapshot",
          matchId: after.id,
          stateVersion: after.version,
          serverTime: Date.now(),
          payload: privateState(after, this.watching(after, a) ? "" : a.user, a.tableProps === true, a.chaosAware ? "chaos" : a.roomModes === true),
        });
    }
  }
  private async resumeIfParked(user: string, expiresAt: number) {
    let failure: unknown;
    await this.ctx.blockConcurrencyWhile(async () => {
      // Expected admission errors must leave the concurrency gate normally;
      // throwing from blockConcurrencyWhile resets the object.
      try {
        authorize(this.env, user);
        if (!this.schemaExists()) return;
        this.initializeSchema();
        if (
          (await this.ctx.storage.getAlarm()) !== PAUSED_ALARM &&
          !this.paused
        )
          return;
        authorize(this.env, user);
        if (expiresAt <= Date.now()) throw Error("auth_expired");
        const pausedMatch = this.read();
        if (pausedMatch) {
          this.ensureMember(pausedMatch, user);
          const tournament = await this.ctx.storage.get<TournamentHostState>(TOURNAMENT_KEY);
          if (tournament) {
            if (!tournamentEnabled(this.env) || this.now() >= Date.parse(tournament.pending.expires_at))
              throw Error("tournament_unavailable");
            // These sessions have no public room reservation. SQL's original
            // expiry remains authoritative across a Worker pause/restart.
            const resumed = resumeTimers(pausedMatch, this.now());
            resumed.expiresAt = Date.parse(tournament.pending.expires_at);
            this.ctx.storage.sql.exec("UPDATE state SET payload=? WHERE id=1", JSON.stringify(resumed));
            tournament.nextAt = this.now() + 1;
            await saveTournament(this.ctx.storage, tournament);
            this.paused = false;
            await this.schedule(resumed);
            return;
          }
          if (!["completed", "abandoned"].includes(pausedMatch.status))
            await guard(this.env, {
              op: "resume",
              user,
              matchId: pausedMatch.id,
            });
        }
        let resumed: Match | null = null;
        await this.ctx.storage.transaction(async () => {
          authorize(this.env, user);
          const now = this.now();
          if (expiresAt <= now) throw Error("auth_expired");
          const before = this.read();
          if (!before) return;
          this.ensureMember(before, user);
          resumed = resumeTimers(before, now);
          this.ctx.storage.sql.exec(
            "UPDATE state SET payload=?,inactive_expires=? WHERE id=1",
            JSON.stringify(resumed),
            this.nextInactive(resumed, now),
          );
          this.ctx.storage.sql.exec(
            "INSERT INTO events(version,payload) VALUES(?,?)",
            resumed.version,
            JSON.stringify({
              patch: difference(before, resumed),
              moveId: null,
            }),
          );
          if (resumed.version > 256)
            this.ctx.storage.sql.exec(
              "DELETE FROM events WHERE version<?",
              resumed.version - 256,
            );
          await this.schedule(resumed);
        });
        this.paused = false;
      } catch (e) {
        failure = e;
      }
    });
    if (failure !== undefined) throw failure;
  }
  private async mutate(
    user: string,
    envelope: { moveId: string; expectedVersion: number; action: Action },
    expiresAt: number,
    session?: string,
    joinCurrentRevision = false,
    displayName = "",
  ) {
    const tournament = await this.ctx.storage.get<TournamentHostState>(TOURNAMENT_KEY);
    if (tournament && ["join_match", "select_seat", "set_ready", "start_match", "leave_match"].includes(envelope.action.type))
      throw Error("tournament_roster_fixed");
    let propAssignment: number | undefined;
    if (envelope.action.type === "set_table_props") {
      authorize(this.env, user);
      if (expiresAt <= this.now()) throw Error("auth_expired");
      const current = this.read();
      if (!current) throw Error("not_found");
      this.ensureMember(current, user);
      propAssignment = (this.tablePropAssignments.get(user) ?? 0) + 1;
      this.tablePropAssignments.set(user, propAssignment);
      envelope = { ...envelope, action: { ...envelope.action,
        tableProps: await verifyTableProps(this.env, user, envelope.action.tableProps) } };
    }
    let before!: Match,
      after!: Match,
      duplicate = false,
      membershipResume = false,
      presenceChanged = false,
      result!: Record<string, unknown>;
    await this.ctx.storage.transaction(async () => {
      authorize(this.env, user);
      const now = this.now();
      if (expiresAt <= now) throw Error("auth_expired");
      if (session) {
        const latest = this.ctx.storage.sql
          .exec("SELECT session FROM sessions WHERE user=?", user)
          .toArray()[0] as { session: string } | undefined;
        if (latest?.session !== session) throw Error("session_superseded");
      }
      before = this.read()!;
      if (!before) throw Error("not_found");
      if (before.botSeats) {
        this.ensureMember(before, user);
        if (["select_seat", "set_ready", "start_match", "leave_match"].includes(envelope.action.type))
          throw Error("invalid_phase");
      } else if (envelope.action.type !== "join_match") this.ensureMember(before, user);
      if (envelope.action.type === "set_table_props") {
        // This is an assignment on the authenticated member, outside the
        // gameplay revision and receipt budget. A racing departure or match
        // completion leaves the current state intact.
        const seated = before.players.some(p => p.userId === user && p.seat !== null);
        const active = now < before.expiresAt && before.status !== "completed" && before.status !== "abandoned";
        const latestAssignment = this.tablePropAssignments.get(user) === propAssignment;
        after = seated && active && latestAssignment ? apply(before, user, envelope.action, now) : before;
        if (after !== before)
          this.ctx.storage.sql.exec("UPDATE state SET payload=? WHERE id=1", JSON.stringify(after));
        else duplicate = true;
        result = { v: 1, type: "ack", matchId: after.id, stateVersion: after.version,
          moveId: envelope.moveId, serverTime: now };
        return;
      }
      const input = JSON.stringify(
        Object.fromEntries(
          Object.entries(envelope.action).sort(([a], [b]) =>
            a.localeCompare(b),
          ),
        ),
      );
      const old = this.ctx.storage.sql
        .exec(
          "SELECT input,result FROM requests WHERE user=? AND move_id=?",
          user,
          envelope.moveId,
        )
        .toArray()[0] as { input: string; result: string } | undefined;
      if (old) {
        if (old.input !== input) throw Error("move_id_conflict");
        result = JSON.parse(old.result);
        duplicate = true;
        return;
      }
      if (
        Number(
          this.ctx.storage.sql
            .exec("SELECT receipts FROM quota WHERE id=1")
            .one().receipts,
        ) >= MAX_RECEIPTS
      )
        throw Error("resource_limit");
      if (before.version !== envelope.expectedVersion && !(joinCurrentRevision && envelope.action.type === "join_match"))
        throw Error("stale_version");
      // Menu re-entry by an existing authenticated member restores the same
      // seat via the normal ticket/snapshot path, including an active match.
      // It creates a bounded canonical receipt without another game revision.
      membershipResume=joinCurrentRevision&&envelope.action.type==="join_match"&&
        before.expiresAt>now&&before.status!=="abandoned"&&
        before.players.some(p=>p.userId===user&&!before.botSeats?.includes(p.seat!));
      after = membershipResume?before:apply(before, user, envelope.action, now);
      if (!membershipResume && after.version !== before.version) {
        noteTransition(this.ctx.storage.sql, after, now);
        if (["play_tile", "pass_turn"].includes(envelope.action.type) && noteManual(this.ctx.storage.sql, before, user))
          presenceChanged = true;
      }
      if(!membershipResume&&envelope.action.type==="join_match"&&displayName){const player=after.players.find(p=>p.userId===user);if(player)player.displayName=displayName;}
      result = {
        v: 1,
        type: "ack",
        matchId: after.id,
        stateVersion: after.version,
        moveId: envelope.moveId,
        serverTime: now,
      };
      if(!membershipResume)this.ctx.storage.sql.exec(
        "UPDATE state SET payload=?,inactive_expires=? WHERE id=1",
        JSON.stringify(after),
        this.nextInactive(after, now),
      );
      else this.touchActivity(before, now);
      this.ctx.storage.sql.exec(
        "INSERT INTO requests(user,move_id,input,result) VALUES(?,?,?,?)",
        user,
        envelope.moveId,
        input,
        JSON.stringify(result),
      );
      this.ctx.storage.sql.exec(
        "UPDATE quota SET receipts=receipts+1 WHERE id=1",
      );
      if(membershipResume){
        await this.schedule(before);
        return;
      }
      this.ctx.storage.sql.exec(
        "INSERT INTO events(version,payload) VALUES(?,?)",
        after.version,
        JSON.stringify({
          patch: difference(before, after),
          moveId: envelope.moveId,
        }),
      );
      if (after.version > 256)
        this.ctx.storage.sql.exec(
          "DELETE FROM events WHERE version<?",
          after.version - 256,
        );
      if (after.status === "completed") {
        const final = finalResult(after);
        this.ctx.storage.sql.exec(
          "INSERT OR IGNORE INTO finalizations(id,payload) VALUES(?,?)",
          after.finalizationId,
          JSON.stringify(withFairPlay(final!, this.ctx.storage.sql, after, now)),
        );
      }
      await this.schedule(after);
    });
    if (!duplicate&&!membershipResume && after !== before) {
      this.broadcast(before, after, envelope.moveId);
      this.updateSocialRoster();
      if (presenceChanged) this.broadcastPresence(after);
      if (!tournament && envelope.action.type === "join_match")
        await guard(this.env, { op: "member_join", user, matchId: after.id });
      if (!tournament && envelope.action.type === "leave_match" && after.status !== "abandoned")
        await guard(this.env, { op: "member_leave", user, matchId: after.id });
      if (before.version !== after.version) await this.finish(after);
    }
    return { ...result, duplicate };
  }
  private async bootstrapQuickPlay(request: Request) {
    if (this.env.QUICKPLAY !== "on") return error("not_found", 404);
    const { matchId, roster } = await request.json() as { matchId: string; roster: QuickPlayPlayer[] };
    if (!/^[0-9a-f]{32}$/.test(matchId) || !Array.isArray(roster) ||
        roster.length < 1 || roster.length > 4 ||
        new Set(roster.map(p => p.userId)).size !== roster.length)
      return error("malformed_message");
    for (const player of roster) {
      if (!permitted(this.env, player.userId)) return error("pilot_forbidden", 403);
    }
    return this.ctx.storage.transaction(async () => {
      const now = this.now();
      this.initializeSchema();
      let match = this.read();
      if (match && !match.botSeats) return error("already_exists", 409);
      if (!match) {
        match = createMatch(matchId, roster[0].userId, now);
        match.quickPlayJoinBy = now + QUICKPLAY_JOIN_TTL;
        match.botSeats = [];
        match.players = Array.from({ length: 4 }, (_, seat) => {
          const player = roster[seat];
          if (player) return { ...player, seat, ready: true };
          match!.botSeats!.push(seat);
          return { userId: crypto.randomUUID(), displayName: "Bot", seat, ready: true };
        });
        match.status = "lobby_ready";
        match.expiresAt = now + MATCH_TTL;
        this.ctx.storage.sql.exec(
          "INSERT INTO state(id,payload,inactive_expires) VALUES(1,?,?)",
          JSON.stringify(match), this.nextInactive(match, now),
        );
        await this.schedule(match);
      }
      return response({ v: 1, type: "ack", matchId, stateVersion: match.version, serverTime: now });
    });
  }

  private async startQuickPlay(match: Match, now: number) {
    if (!match.botSeats || match.mode || match.status !== "lobby_ready") return;
    const connected = new Set(this.ctx.getWebSockets().flatMap(socket => {
      const auth = socket.deserializeAttachment() as Attachment | null;
      if (!auth || socket.readyState !== WebSocket.OPEN || auth.expiresAt <= now || !permitted(this.env, auth.user))
        return [];
      const latest = this.ctx.storage.sql.exec("SELECT session FROM sessions WHERE user=?", auth.user).toArray()[0];
      return latest?.session === auth.session ? [auth.user] : [];
    }));
    const missing = match.players.filter(p => !match.botSeats!.includes(p.seat!) && !connected.has(p.userId));
    if (missing.length && (!match.quickPlayJoinBy || now < match.quickPlayJoinBy)) return;
    const next = structuredClone(match);
    delete next.quickPlayJoinBy;
    const humans = next.players.filter(p => !next.botSeats!.includes(p.seat!) && connected.has(p.userId));
    let started: Match;
    if (!humans.length) {
      next.status = "abandoned";
      next.version++;
      next.expiresAt = now + 60_000;
      started = next;
    } else {
      for (const p of next.players) {
        if (!missing.some(absent => absent.userId === p.userId)) continue;
        next.botSeats!.push(p.seat!);
        p.userId = crypto.randomUUID();
        p.displayName = "Bot";
      }
      next.botSeats!.sort((a, b) => a - b);
      if (!connected.has(next.owner)) next.owner = humans[0].userId;
      started = apply(next, next.owner, { type: "start_match" }, now);
    }
    await this.ctx.storage.transaction(async () => {
      this.ctx.storage.sql.exec("UPDATE state SET payload=?,inactive_expires=? WHERE id=1",
        JSON.stringify(started), this.nextInactive(started, now));
      this.ctx.storage.sql.exec("INSERT INTO events(version,payload) VALUES(?,?)",
        started.version, JSON.stringify({ patch: difference(match, started), moveId: null }));
      await this.schedule(started);
    });
    this.broadcast(match, started, null);
    if (started.status === "abandoned") await this.finish(started);
    else if (missing.length) {
      for (const absent of missing)
        await guard(this.env, { op: "member_leave", user: absent.userId, matchId: started.id });
    }
  }

  async fetch(request: Request): Promise<Response> {
    let pendingConnection: { user: string; lease: string; touch: boolean } | null = null;
    let pendingSocket: WebSocket | null = null;
    const url = new URL(request.url),
      user = request.headers.get("x-user") ?? "",
      matchId = request.headers.get("x-match") ?? "",
      expiresAt = Number(request.headers.get("x-exp"));
    const tableProps = request.headers.get(tablePropsHeader) === "1";
    const social = request.headers.get(socialHeader) === "1";
    const modesHeader = request.headers.get("x-domino-room-modes");
    const roomModes = modesHeader === "1" || modesHeader === "2";
    const chaosAware = modesHeader === "2";
    const modeLevel = chaosAware ? "chaos" as const : roomModes;
    const fairPlayClient = request.headers.get(FAIR_PLAY_HEADER) === "1";
    try {
      if (url.pathname === "/quickplay-bootstrap" && request.method === "POST")
        return await this.bootstrapQuickPlay(request);
      // Only the private DO binding can reach bootstrap. The public gateway
      // exposes a fixed endpoint allowlist and never forwards this path.
      if (url.pathname === "/tournament-bootstrap" && request.method === "POST") {
        if (!tournamentEnabled(this.env)) return error("tournament_unavailable", 503);
        const pending = pendingTournament(await request.json(), this.now());
        if (!pending) return error("tournament_session_invalid", 400);
        for (const p of pending.players) authorize(this.env, p.user_id);
        // Serialize startup with any in-flight alarm retries.
        const task = this.tournamentQueue.then(async () => {
          const host = await bootstrapTournament(this.ctx.storage, this.env, pending);
          this.initializeTournament(host);
          await this.schedule(this.read()!);
        });
        this.tournamentQueue = task.catch(() => {});
        await task;
        return response({ hosted: true });
      }
      if (
        !/^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i.test(
          user,
        )
      )
        return error("unauthenticated", 401);
      if (!Number.isSafeInteger(expiresAt) || expiresAt <= Date.now())
        return error("auth_expired", 401);
      authorize(this.env, user);
      const tournament = await this.ctx.storage.get<TournamentHostState>(TOURNAMENT_KEY);
      if (tournament) {
        if (!tournamentEnabled(this.env)) return error("tournament_unavailable", 503);
        if (request.headers.get("x-tournament-session") !== tournament.pending.session_id) return error("not_member", 403);
        if (!tournament.pending.players.some(p => p.user_id === user)) return error("not_member", 403);
        if (url.pathname === "/join" && request.method === "POST") {
          const input = JSON.parse(await readLimited(request));
          if (!input || typeof input !== "object" || Array.isArray(input)) return error("malformed_message", 400);
          await this.tournamentOperation(host => admitTournament(this.ctx.storage, this.env, host, user, input, this.now()));
          return response({ v: 1, type: "ack", matchId, stateVersion: this.read()?.version ?? 0, serverTime: this.now() });
        }
        if (!tournament.admissions[user]) return error("tournament_join_required", 403);
      } else if (request.headers.has("x-tournament-session")) return error("not_found", 404);
      const room = this.read();
      if (request.headers.get("x-domino-expected-mode") === "friends_vs_bots" &&
          room?.mode !== "friends_vs_bots") return error("not_found", 404);
      if (room?.mode && this.env.FRIENDS_VS_BOTS !== "on") return error("not_found", 404);
      if (request.headers.get("x-player-anonymous") === "1" && room?.mode !== "friends_vs_bots")
        return error("guest_friend_room_only", 403);
      await this.resumeIfParked(user, expiresAt);
      authorize(this.env, user);
      if (expiresAt <= Date.now()) throw Error("auth_expired");
      if (url.pathname === "/create" && request.method === "POST") {
        if (!/^[-0-9a-f]{36}$/i.test(user) || !/^[0-9a-f]{32}$/.test(matchId))
          return error("invalid_identity");
        let m!: Match;
        await this.ctx.storage.transaction(async () => {
          authorize(this.env, user);
          const now = this.now();
          if (expiresAt <= now) throw Error("auth_expired");
          this.initializeSchema();
          if (this.read()) throw Error("already_exists");
          m = createMatch(matchId, user, now);
          if (request.headers.get("x-room-mode") === "friends_vs_bots") {
            m.mode = "friends_vs_bots";
            m.players[0].seat = 0;
            m.players[0].ready = true;
          } else if (request.headers.get("x-room-mode") === "chaos") m.chaos = true;
          const name=decodeURIComponent(request.headers.get("x-display-name")??"").replace(/[\p{C}]/gu," ").trim().slice(0,32);
          if(name)m.players[0].displayName=name;
          m.expiresAt = now + MATCH_TTL;
          this.ctx.storage.sql.exec(
            "INSERT INTO state(id,payload,inactive_expires) VALUES(1,?,?)",
            JSON.stringify(m),
            this.nextInactive(m, now),
          );
          await this.schedule(m);
        });
        return response({
          v: 1,
          type: "created",
          matchId: m.id,
          stateVersion: m.version,
          serverTime: Date.now(),
        });
      }
      if (url.pathname === "/ws") {
        if (!this.read()) return error("not_found", 404);
        const ticket = request.headers.get("X-WebSocket-Ticket") ?? "",
          digest = await hash(ticket);
        return await this.ctx.blockConcurrencyWhile(async () => {
          const auth = await this.ctx.storage.transaction(async () => {
            authorize(this.env, user);
            const row = this.ctx.storage.sql
              .exec(
                "SELECT user,expires,auth_expires,spectator FROM tickets WHERE hash=?",
                digest,
              )
              .toArray()[0] as
              | { user: string; expires: number; auth_expires: number; spectator: number }
              | undefined;
            if (row && row.user === user)
              this.ctx.storage.sql.exec(
                "DELETE FROM tickets WHERE hash=?",
                digest,
              );
            return row &&
              row.user === user &&
              expiresAt > Date.now() &&
              row.expires > Date.now() &&
              row.auth_expires > Date.now()
              ? row
              : null;
          });
          if (!auth) return error("invalid_ticket", 401);
          const m = this.read();
          if (!m || m.status === "abandoned") return error("not_found", 404);
          const spectator = auth.spectator === 1 && !this.member(m, auth.user);
          if (spectator) {
            if (tournament || request.headers.get("x-player-anonymous") === "1") return error("not_member", 403);
            if (!this.spectatorPhase(m)) return error("not_found", 404);
            if (this.spectatorCount(m) >= 6) return error("spectators_full", 429);
          } else this.ensureMember(m, auth.user);
          let connection;
          try { connection = await guard(this.env, {
            op: "connect",
            touch: !spectator,
            completed: m.status === "completed",
            user: auth.user,
            matchId: m.id,
            expiresAt: Math.min(auth.auth_expires, expiresAt, m.expiresAt),
          }); } catch (e) {
            // Expected tournament admission denials leave the concurrency gate
            // normally so a full/competing connection doesn't reset the DO.
            if (tournament && e instanceof PilotError)
              return response({ v: 1, type: "error", error: e.code, serverTime: this.now() }, e.status);
            throw e;
          }
          pendingConnection = { user: auth.user, lease: connection.lease, touch: !spectator };
          if (tournament) {
            try {
              await this.tournamentOperation(host => connectTournament(this.ctx.storage, this.env, host, user, this.now()));
            } catch {
              try { await this.tournamentOperation(host => disconnectTournament(this.ctx.storage, this.env, host, user)); }
              catch { console.error("TOURNAMENT_DISCONNECT_RETRY"); }
              await guard(this.env, { op: "disconnect", user, lease: connection.lease });
              pendingConnection = null;
              return error("tournament_unavailable", 503);
            }
          }
          authorize(this.env, user);
          if (Math.min(auth.auth_expires, expiresAt) <= Date.now())
            throw Error("auth_expired");
          const pair = new WebSocketPair(),
            [client, server] = Object.values(pair);
          pendingSocket = server;
          for (const old of this.ctx.getWebSockets()) {
            const a = old.deserializeAttachment() as Attachment | null;
            if (a?.user === auth.user) old.close(4002, "superseded");
          }
          const session = crypto.randomUUID();
          this.ctx.storage.sql.exec(
            "INSERT INTO sessions(user,session) VALUES(?,?) ON CONFLICT(user) DO UPDATE SET session=excluded.session",
            auth.user,
            session,
          );
          this.ctx.acceptWebSocket(server);
          const wsNow = this.now();
          server.serializeAttachment({
            user: auth.user,
            expiresAt: Math.min(auth.auth_expires, expiresAt, m.expiresAt),
            session,
            window: wsNow,
            count: 0,
            secondWindow: wsNow,
            secondCount: 0,
            lease: connection.lease,
            tableProps,
            roomModes,
            chaosAware,
            accessCheckAt: wsNow + PLAYER_ACCESS_TTL,
            social,
            spectator,
            fairPlay: fairPlayClient,
          } satisfies Attachment);
          if (!spectator) this.touchActivity(m, wsNow);
          await this.schedule(m);
          this.send(server, {
            v: 1,
            type: "snapshot",
            matchId: m.id,
            stateVersion: m.version,
            serverTime: wsNow,
            payload: privateState(m, spectator ? "" : auth.user, tableProps, modeLevel),
          });
          if (!spectator && noteBack(this.ctx.storage.sql, m, auth.user, wsNow)) this.broadcastPresence(m);
          else if (fairPlayClient) this.sendPresence(server, m);
          if (spectator && social) this.sendRematchOffers(server, m);
          if (!spectator && m.botSeats) await this.startQuickPlay(m, wsNow);
          if (social && !spectator) this.ctx.waitUntil(this.refreshSocialRoster().then(() => {
            const current = this.read();
            if (current) this.sendSocialState(server, current);
          }));
          pendingConnection = null;
          if (tournament) this.ctx.waitUntil(this.tournamentPulse().then(async () => {
            const current = this.read();
            if (current) await this.schedule(current);
          }).catch(() => { console.error("TOURNAMENT_HEARTBEAT_RETRY"); }));
          return new Response(null, { status: 101, webSocket: client });
        });
      }
      if (!/^[-0-9a-f]{36}$/i.test(user)) return error("unauthenticated", 401);
      const m = this.read();
      if (url.pathname === "/lobby-preview" && request.method === "GET") {
        // Private Worker binding only; no membership, names, hands, results or
        // credentials are exposed by the authenticated room browser.
        const previewNow = this.now();
        const inactive = this.inactiveDeadline();
        const activeWatchdog = inactive === 0 || inactive > previewNow;
        const resume = !!m && m.players.some(p => p.userId === user);
        return response({ joinable: !!m && !m.botSeats && !m.mode && !m.chaos && m.expiresAt > previewNow && activeWatchdog &&
          !["completed", "abandoned"].includes(m.status) && (resume ||
          ["waiting", "lobby_ready"].includes(m.status) && m.players.length < 4),
          players: m?.players.length ?? 0, resume });
      }
      if (url.pathname === "/active-status" && request.method === "GET") {
        // Private Worker binding only; confirms caller holds a live human seat.
        let current = m;
        if (current?.quickPlayJoinBy && this.now() >= current.quickPlayJoinBy) {
          await this.startQuickPlay(current, this.now());
          current = this.read();
        }
        if (!current) return response({ active: false });
        const match = current;
        const statusNow = this.now();
        const inactive = this.inactiveDeadline();
        const activeWatchdog = inactive === 0 || inactive > statusNow;
        const member = match.players.find(
          (p) => p.userId === user && (p.seat === null || !match.botSeats?.includes(p.seat)),
        );
        const active = !!member && match.expiresAt > statusNow && activeWatchdog &&
          !["completed", "abandoned"].includes(match.status) &&
          (!match.mode || this.env.FRIENDS_VS_BOTS === "on");
        if (!active) return response({ active: false });
        const mode = match.mode === "friends_vs_bots"
          ? "friends_vs_bots"
          : match.botSeats !== undefined
            ? "quickplay"
            : "online";
        return response({
          active: true,
          matchId: match.id,
          mode,
          status: match.status,
          seat: member.seat,
        });
      }
      if (url.pathname === "/active-leave" && request.method === "POST") {
        // Private Worker binding only; leaves an unstarted lobby and closes any open socket.
        const current = m;
        if (!current) return response({ ok: true });
        const isMember = current.players.some(
          (p) => p.userId === user && (p.seat === null || !current.botSeats?.includes(p.seat)),
        );
        if (isMember && !current.botSeats && (current.status === "waiting" || current.status === "lobby_ready")) {
          try {
            await this.mutate(
              user,
              {
                moveId: "active-leave-" + crypto.randomUUID(),
                expectedVersion: current.version,
                action: { type: "leave_match" },
              },
              expiresAt,
            );
          } catch {
            /* Match may have started or finished concurrently; close any open socket below. */
          }
        }
        for (const ws of this.ctx.getWebSockets()) {
          const a = ws.deserializeAttachment() as Attachment | null;
          if (a?.user === user) {
            try { ws.close(1000, "left_match"); } catch { /* already closed */ }
          }
        }
        return response({ ok: true });
      }
      if (!m) return error("not_found", 404);
      if (url.pathname === "/join" && request.method === "POST") {
        const envelope = parseEnvelope(JSON.parse(await readLimited(request)));
        if (envelope.action.type !== "join_match") return error("malformed_message", 400);
        // Membership joins are serialized against the latest revision inside mutate.
        // Gameplay retains the mandatory client revision fence.
        const name=decodeURIComponent(request.headers.get("x-display-name")??"").replace(/[\p{C}]/gu," ").trim().slice(0,32);
        const result = await this.mutate(user, envelope, expiresAt, undefined, true, name);
        return response(result);
      }
      if (url.pathname === "/result" && request.method === "GET") {
        this.ensureMember(m, user);
        if (m.status !== "completed" || !m.finalizationId)
          return error("result_not_ready", 409);
        const row = this.ctx.storage.sql
          .exec(
            "SELECT payload FROM finalizations WHERE id=?",
            m.finalizationId,
          )
          .toArray()[0] as { payload: string } | undefined;
        if (!row) return error("result_unavailable", 503);
        let unpaid: boolean | undefined;
        if (roomModes && m.mode) {
          const sql = this.ctx.storage.sql;
          const hasUnpaid = sql.exec("SELECT name FROM sqlite_master WHERE type='table' AND name='finalization_unpaid'").toArray().length > 0;
          const outcome = hasUnpaid ? sql.exec("SELECT users FROM finalization_unpaid WHERE id=?", m.finalizationId).toArray()[0] : undefined;
          if (typeof outcome?.users === "string") unpaid = (JSON.parse(outcome.users) as string[]).includes(user);
        }
        // Read the atomic authority outbox. No submitted scores, XP or Coins are
        // accepted. A client receipt is not an authorization to persist rewards.
        return response({
          v: 1,
          type: "result",
          matchId: m.id,
          stateVersion: m.version,
          serverTime: Date.now(),
          rewardPersistence: "blocked",
          ...(unpaid !== undefined ? { unpaid } : {}),
          ...(fairPlayClient ? this.fairPlayNotice(m.finalizationId, user) : {}),
          payload: stripFairPlay(JSON.parse(row.payload)),
        });
      }
      if (url.pathname === "/snapshot" && request.method === "GET") {
        this.ensureMember(m, user);
        return response({
          v: 1,
          type: "snapshot",
          matchId: m.id,
          stateVersion: m.version,
          serverTime: Date.now(),
          payload: privateState(m, user, tableProps, modeLevel),
        });
      }
      if (url.pathname === "/ticket" && request.method === "POST") {
        const spectator = request.headers.get("x-domino-spectate") === "1" && !this.member(m, user);
        if (spectator) {
          if (tournament) return error("not_member", 403);
          if (request.headers.get("x-player-anonymous") === "1") return error("guest_friend_room_only", 403);
          if (!this.spectatorPhase(m)) return error("not_found", 404);
          if (this.spectatorCount(m) >= 6) return error("spectators_full", 429);
        } else this.ensureMember(m, user);
        const ticketNow = this.now();
        const token = randomToken(),
          digest = await hash(token),
          authExpires = Number(request.headers.get("x-exp")),
          expires = ticketNow + 60000;
        if (!Number.isFinite(authExpires) || authExpires <= ticketNow)
          return error("auth_expired", 401);
        authorize(this.env, user);
        this.ctx.storage.sql.exec(
          "DELETE FROM tickets WHERE expires<? OR user=?",
          ticketNow,
          user,
        );
        this.ctx.storage.sql.exec(
          "INSERT INTO tickets(hash,user,expires,auth_expires,spectator) VALUES(?,?,?,?,?)",
          digest,
          user,
          expires,
          authExpires,
          spectator ? 1 : 0,
        );
        if (!spectator) this.touchActivity(m, ticketNow);
        await this.schedule(m);
        return response({
          v: 1,
          type: "ticket",
          ...(spectator ? { spectator: true } : {}),
          ticket: token,
          expiresAt: expires,
          ...(tableProps ? { tableProps: true } : {}),
          social: true,
        });
      }
      if (url.pathname === "/action" && request.method === "POST") {
        await guard(this.env, { op: "gameplay", user });
        const body = await readLimited(request);
        let parsed: unknown;
        try {
          parsed = JSON.parse(body);
        } catch {
          return error("malformed_message");
        }
        const result = await this.mutate(
          user,
          parseEnvelope(parsed),
          expiresAt,
        );
        return response(result);
      }
      return error("not_found", 404);
    } catch (e) {
      // Assignments occur inside blockConcurrencyWhile's async callback.
      const failedConnection = pendingConnection as {
        user: string;
        lease: string;
        touch: boolean;
      } | null;
      const failedSocket = pendingSocket as WebSocket | null;
      if (failedConnection) {
        failedSocket?.close(1011, "upgrade_failed");
        try {
          await guard(this.env, { op: "disconnect", ...failedConnection });
        } catch {
          /* conservative lease TTL if coordinator unavailable */
        }
      }
      if (e instanceof PilotError)
        return response(
          { v: 1, type: "error", error: e.code, serverTime: Date.now() },
          e.status,
        );
      const code = e instanceof Error ? e.message : "internal_error";
      const safe = [
        "not_member",
        "spectators_full",
        "tournament_unavailable",
        "tournament_join_denied",
        "tournament_join_required",
        "tournament_roster_fixed",
        "pilot_forbidden",
        "pilot_disabled",
        "pilot_config_invalid",
        "resource_limit",
        "no_state_change",
        "auth_expired",
        "session_superseded",
        "already_member",
        "already_continued",
        "already_exists",
        "not_found",
        "move_id_conflict",
        "stale_version",
        "invalid_phase",
        "match_expired",
        "not_seated",
        "match_full",
        "seat_taken",
        "invalid_seat",
        "invalid_ready",
        "owner_required",
        "lobby_not_ready",
        "invalid_target",
        "not_your_turn",
        "turn_expired",
        "tile_not_owned",
        "invalid_side",
        "required_double",
        "illegal_placement",
        "tie_lock_forbidden",
        "legal_move_exists",
        "invalid_vote",
        "already_voted",
        "malformed_message",
        "message_too_large",
      ].includes(code)
        ? code
        : "internal_error";
      return error(
        safe,
        safe === "pilot_forbidden"
          ? 403
          : ["pilot_disabled", "pilot_config_invalid", "tournament_unavailable"].includes(safe)
            ? 503
            : ["resource_limit", "spectators_full"].includes(safe)
              ? 429
              : safe === "internal_error"
                ? 500
                : safe === "auth_expired"
                  ? 401
                  : safe === "session_superseded"
                    ? 403
                    : ["not_member", "tournament_join_required", "tournament_join_denied", "tournament_roster_fixed"].includes(safe)
                      ? 403
                      : safe === "not_found"
                        ? 404
                        : safe === "stale_version"
                          ? 409
                          : safe === "message_too_large"
                            ? 413
                            : 400,
      );
    }
  }
  async webSocketMessage(ws: WebSocket, message: string | ArrayBuffer) {
    if (!pilotActive(this.env)) {
      await this.pause();
      return ws.close(4003, "pilot_forbidden");
    }
    if (await this.ctx.storage.get(TOURNAMENT_KEY) && !tournamentEnabled(this.env)) {
      await this.pause();
      return ws.close(1013, "tournament_unavailable");
    }
    if (this.paused || (await this.ctx.storage.getAlarm()) === PAUSED_ALARM)
      return ws.close(1013, "resume_required");
    if (!pilotActive(this.env)) {
      await this.pause();
      return ws.close(4003, "pilot_forbidden");
    }
    if (!this.read()) return ws.close(4004, "not_found");
    const a = ws.deserializeAttachment() as Attachment | null;
    if (!a) return ws.close(4003, "invalid_session");
    if (!permitted(this.env, a.user)) return ws.close(4003, "pilot_forbidden");
    const latest = this.ctx.storage.sql
      .exec("SELECT session FROM sessions WHERE user=?", a.user)
      .toArray()[0] as { session: string } | undefined;
    if (latest?.session !== a.session) return ws.close(4002, "superseded");
    const now = this.now();
    if (a.expiresAt <= now) return ws.close(4001, "auth_expired");
    if (
      typeof message !== "string" ||
      new TextEncoder().encode(message).byteLength > 4096
    )
      return ws.close(1009, "message_too_large");
    if (now - a.window >= 60000) {
      a.window = now;
      a.count = 0;
    }
    if (now - a.secondWindow >= 1000) {
      a.secondWindow = now;
      a.secondCount = 0;
    }
    a.count++;
    a.secondCount++;
    ws.serializeAttachment(a);
    if (a.count > 120 || a.secondCount > 8)
      return ws.close(4008, "rate_limited");
    try {
      let data: Record<string, unknown> | null = null;
      let malformed = false;
      try {
        data = message === "ping" ? null : JSON.parse(message);
      } catch {
        malformed = true;
      }
      // Social and invalid JSON keep their lease-only admission. All other
      // messages validate the lease and charge gameplay in one Guard call.
      const spectator = this.watching(this.read()!, a);
      const leaseOnly = malformed || data?.type === "social_hello" || data?.type === "social";
      await guard(this.env, {
        op: leaseOnly ? "lease_check" : "admit_gameplay",
        user: a.user,
        lease: a.lease,
        touch: !spectator,
      });
      if (malformed) throw Error("malformed_message");
      // Admission yields: recheck before serving even a read-only snapshot.
      const currentSession = this.ctx.storage.sql
        .exec("SELECT session FROM sessions WHERE user=?", a.user)
        .toArray()[0] as { session: string } | undefined;
      if (currentSession?.session !== a.session)
        return ws.close(4002, "superseded");
      if (a.expiresAt <= this.now()) return ws.close(4001, "auth_expired");
      if (!permitted(this.env, a.user))
        return ws.close(4003, "pilot_forbidden");
      const current = this.read()!;
      const watching = this.watching(current, a);
      if (a.spectator && !watching) {
        a.spectator = false;
        ws.serializeAttachment(a);
      }
      if (watching && message !== "ping" &&
          !(data?.v === 1 && data.type === "get_snapshot") && data?.type !== "social_hello")
        throw Error("not_member");
      if (data?.type === "social_hello") {
        parseSocialHello(data);
        if (!watching) this.ensureMember(this.read()!, a.user);
        ws.serializeAttachment({ ...ws.deserializeAttachment(), social: true });
        if (watching) {
          this.sendRematchOffers(ws, this.read()!);
          return;
        }
        await this.refreshSocialRoster();
        const current = this.read();
        if (current) this.sendSocialState(ws, current);
        return;
      }
      if (data?.type === "social") {
        const social = parseSocialEnvelope(data);
        if (social.type === "table_gift") await this.refreshSocialRoster();
        const current = this.read();
        if (current && this.socialSocket(ws, current))
          await this.broadcastSocial(a.user, social, ws);
        return;
      }
      if (message === "ping") {
        const currentMatch = this.read();
        if (currentMatch && !watching) {
          this.touchActivity(currentMatch, this.now());
          await this.schedule(currentMatch);
        }
        ws.send("pong");
        return;
      }
      if (data?.v === 1 && data.type === "get_snapshot") {
        const m = this.read();
        if (!m) return ws.close(4004, "not_found");
        if (!watching) {
          this.ensureMember(m, a.user);
          this.touchActivity(m, this.now());
          await this.schedule(m);
        }
        this.send(ws, {
          v: 1,
          type: "snapshot",
          matchId: m.id,
          stateVersion: m.version,
          serverTime: this.now(),
          payload: privateState(m, watching ? "" : a.user, a.tableProps === true, a.chaosAware ? "chaos" : a.roomModes === true),
        });
        if (a.social && watching) this.sendRematchOffers(ws, m);
        if (a.social && !watching) {
          await this.refreshSocialRoster();
          const current = this.read();
          if (current) this.sendSocialState(ws, current);
        }
        return;
      }
      const envelope = parseEnvelope(data);
      const result = await this.mutate(
        a.user,
        envelope,
        a.expiresAt,
        a.session,
      );
      if (envelope.action.type === "set_table_props") {
        const current = result.duplicate ? this.read() : null;
        if (current) this.broadcast(current, current, null, ws);
        return;
      }
      this.send(ws, result);
    } catch (e) {
      if (!pilotActive(this.env)) {
        await this.pause();
        return ws.close(4003, "pilot_forbidden");
      }
      const code = e instanceof Error ? e.message : "malformed_message";
      const safe = [
        "not_member",
        "spectators_full",
        "tournament_roster_fixed",
        "social_self_denied",
        "pilot_forbidden",
        "resource_limit",
        "no_state_change",
        "auth_expired",
        "session_superseded",
        "already_member",
        "already_continued",
        "move_id_conflict",
        "stale_version",
        "invalid_phase",
        "match_expired",
        "not_seated",
        "match_full",
        "seat_taken",
        "invalid_seat",
        "invalid_ready",
        "owner_required",
        "lobby_not_ready",
        "invalid_target",
        "not_your_turn",
        "turn_expired",
        "tile_not_owned",
        "invalid_side",
        "required_double",
        "illegal_placement",
        "tie_lock_forbidden",
        "legal_move_exists",
        "invalid_vote",
        "already_voted",
        "malformed_message",
      ].includes(code)
        ? code
        : "malformed_message";
      if (e instanceof PilotError) {
        this.send(ws, {
          v: 1,
          type: "error",
          error: e.code,
          serverTime: Date.now(),
        });
        if (e.status === 429) ws.close(4008, "rate_limited");
        else ws.close(1013, "pilot_unavailable");
        return;
      }
      this.send(ws, {
        v: 1,
        type: "error",
        error: safe,
        serverTime: Date.now(),
      });
    }
  }
  async webSocketClose(
    ws: WebSocket,
    _code: number,
    _reason: string,
    _wasClean: boolean,
  ) {
    // Complete the close handshake; never reflect a peer-supplied reason.
    try {
      ws.close(1000, "connection_closed");
    } catch {
      /* already closed */
    }
    await this.release(ws);
    if (pilotActive(this.env) && !this.paused) {
      const m = this.read();
      if (m) await this.schedule(m);
    }
  }
  async webSocketError(ws: WebSocket, _error: unknown) {
    ws.close(1011, "transport_error");
    await this.release(ws);
    if (pilotActive(this.env) && !this.paused) {
      const m = this.read();
      if (m) await this.schedule(m);
    }
  }
  async alarm() {
    if (!pilotActive(this.env)) {
      await this.pause();
      return;
    }
    if (this.paused || (await this.ctx.storage.getAlarm()) === PAUSED_ALARM) {
      await this.pause();
      return;
    }
    const tournament = await this.ctx.storage.get<TournamentHostState>(TOURNAMENT_KEY);
    if (tournament && !tournamentEnabled(this.env)) {
      await this.pause();
      return;
    }
    if (tournament && !tournament.done) {
      try { await this.tournamentPulse(); }
      catch { console.error("TOURNAMENT_ALARM_RETRY", tournament.pending.session_id); }
      if (!this.read()) return;
    }
    await Promise.all(this.ctx.getWebSockets().map(async ws => {
      const a = ws.deserializeAttachment() as Attachment | null;
      if (!a || ws.readyState !== WebSocket.OPEN || !this.env.SUPABASE_SERVICE_ROLE_KEY ||
          (a.accessCheckAt ?? a.window + PLAYER_ACCESS_TTL) > this.now()) return;
      const verdict = await playerAccess(this.env, a.user, this.now());
      const current = ws.deserializeAttachment() as Attachment | null;
      if (!current || current.session !== a.session || ws.readyState !== WebSocket.OPEN) return;
      if (verdict?.banned) {
        ws.close(4003, "player_banned");
        await this.release(ws);
      } else ws.serializeAttachment({ ...current, accessCheckAt: this.now() + PLAYER_ACCESS_TTL });
    }));
    const currentMatch = this.read();
    const retry = await this.ctx.storage.get<FinalizationRetry>(
      FINALIZATION_RETRY_KEY,
    );
    if (
      !tournament && currentMatch?.status === "completed" &&
      (!retry || retry.nextAt <= this.now())
    )
      await this.retryFinalizations(currentMatch);
    let before: Match | null = null,
      after: Match | null = null,
      terminatedByInactivity = false,
      presenceChanged = false;
    await this.ctx.blockConcurrencyWhile(async () => {
      if (!pilotActive(this.env)) {
        await this.pause();
        return;
      }
      const alarmNow = this.now();
      for (const ws of this.ctx.getWebSockets()) {
        const a = ws.deserializeAttachment() as Attachment | null;
        if (!a || a.expiresAt <= alarmNow || !permitted(this.env, a.user)) {
          ws.close(4001, "session_expired");
          await this.release(ws);
        }
      }
      const waiting = this.read();
      if (waiting?.quickPlayJoinBy && alarmNow >= waiting.quickPlayJoinBy)
        await this.startQuickPlay(waiting, alarmNow);
      if (!pilotActive(this.env)) {
        await this.pause();
        return;
      }
      await this.ctx.storage.transaction(async () => {
        policy(this.env);
        const now = this.now();
        const current = this.read();
        if (!current) return;
        before = current;
        if (
          now >= current.expiresAt &&
          (current.status === "completed" || current.status === "abandoned")
        )
          return;
        const inactive = this.inactiveDeadline();
        if (
          current.status !== "completed" &&
          current.status !== "abandoned" &&
          inactive > 0 &&
          now >= inactive
        ) {
          terminatedByInactivity = true;
          after = {
            ...current,
            status: "abandoned",
            turn: null,
            deadline: null,
            vote: [null, null, null, null],
            voteDeadline: null,
            expiresAt: now + 3600000,
            version: current.version + 1,
          };
        } else {
          after = onDeadline(current, now);
          if (noteDeadline(this.ctx.storage.sql, current, after, now)) presenceChanged = true;
          if (after) noteTransition(this.ctx.storage.sql, after, now);
        }
        if (after) {
          const nextInact =
            after.status === "completed" || after.status === "abandoned"
              ? 0
              : inactive;
          this.ctx.storage.sql.exec(
            "UPDATE state SET payload=?,inactive_expires=? WHERE id=1",
            JSON.stringify(after),
            nextInact,
          );
          this.ctx.storage.sql.exec(
            "INSERT INTO events(version,payload) VALUES(?,?)",
            after.version,
            JSON.stringify({ patch: difference(current, after), moveId: null }),
          );
          if (after.version > 256)
            this.ctx.storage.sql.exec(
              "DELETE FROM events WHERE version<?",
              after.version - 256,
            );
          if (after.status === "completed") {
            this.ctx.storage.sql.exec(
              "INSERT OR IGNORE INTO finalizations(id,payload) VALUES(?,?)",
              after.finalizationId,
              JSON.stringify(withFairPlay(finalResult(after)!, this.ctx.storage.sql, after, now)),
            );
          }
        }
        await this.schedule(after ?? current);
      });
      if (
        pilotActive(this.env) &&
        before &&
        this.now() >= before.expiresAt &&
        (before.status === "completed" || before.status === "abandoned")
      ) {
        for (const ws of this.ctx.getWebSockets()) ws.close(4004, "expired");
        const terminalTournament = await this.ctx.storage.get<TournamentHostState>(TOURNAMENT_KEY);
        if (pendingFinalizations(this.ctx.storage.sql).length === 0 || terminalTournament?.done) {
          await this.ctx.storage.deleteAlarm();
          await this.ctx.storage.deleteAll();
        } else {
          // The TTL alarm may fire before nextAt and consume the only alarm.
          await this.schedule(before);
        }
      }
    });
    if (before && after) {
      this.broadcast(before, after, null);
      if (presenceChanged) this.broadcastPresence(after);
      if (terminatedByInactivity) {
        for (const ws of this.ctx.getWebSockets()) {
          ws.close(4004, "inactivity_timeout");
          await this.release(ws);
        }
      }
      await this.finish(after);
    }
    if (this.read()) this.updateSocialRoster();
  }
}
