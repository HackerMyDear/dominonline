import { DurableObject } from "cloudflare:workers";
import {
  guard,
  permitted,
  PilotError,
  pilotActive,
  UUID,
} from "../pilot/policy";
import { readLimited } from "../protocol/validation";
import { serviceRpc } from "../supabase/ServiceRpc";
import { tierOf, tiersCompatible, type ReliabilityTier } from "./ReliabilityTier";
import type { Env } from "../worker";

export type QuickPlayEnv = {
  QUICKPLAY?: string;
  QUICKPLAY_QUEUE?: DurableObjectNamespace;
  FAIR_PLAY_QUICKPLAY?: string;
};

export type QuickPlayPlayer = { userId: string; displayName: string };
type Auth = { userId: string; expiresAt: number; displayName?: string };
type JoinAck = {
  v: 1;
  type: "ack";
  matchId: string;
  stateVersion: number;
  serverTime: number;
};
type Ticket = QuickPlayPlayer & {
  id: string;
  rating: number;
  /** "Ədalətli stol" reliability tier; absent means "normal". */
  tier?: ReliabilityTier;
  joinedAt: number;
  expiresAt: number;
  presenceUntil?: number;
  result?:
    | { status: "busy" | "expired" }
    | {
        status: "matched";
        room_id: string;
        bot_seats: number[];
        join: JoinAck & { moveId: string; duplicate: boolean };
      };
};
type QueueState = {
  tickets: Ticket[];
  cancellations?: { userId: string; receivedAt: number }[];
  pending?: { roomId: string; ids: string[]; expiresAt: number };
};

const MATCH_AFTER = 15_000;

const PRESENCE_TTL = 15_000;
export const QUICKPLAY_JOIN_TTL = 20_000;
const presenceUntil = (t: Ticket) => t.presenceUntil ?? t.joinedAt + PRESENCE_TTL;
const WINDOW_STEP = 5000;
const RESULT_TTL = 180000;
const MAX_TICKETS = 256;
const ASSIGNMENT_TTL = 30_000;
const CANCEL_FENCE_TTL = 60_000;
const KEY = "queue";
const windowFor = (ticket: Ticket, now: number) =>
  150 + Math.min(3, Math.floor((now - ticket.joinedAt) / WINDOW_STEP)) * 100;
const json = (body: object, status = 200) =>
  Response.json(body, { status, headers: { "cache-control": "no-store" } });

export async function quickPlayRequest(
  request: Request,
  env: Env,
  auth: Auth,
  receivedAt: number,
): Promise<Response> {
  const url = new URL(request.url);
  const join = url.pathname === "/quickplay/join" && request.method === "POST";
  const cancel =
    url.pathname === "/quickplay/cancel" && request.method === "POST";
  const status =
    url.pathname === "/quickplay/status" && request.method === "GET";
  if (!join && !cancel && !status) return json({ error: "not_found" }, 404);

  let ticketId = url.searchParams.get("ticket") ?? undefined;
  if (cancel || join) {
    const text = await readLimited(request);
    try {
      const body = text ? JSON.parse(text) : {};
      if (
        !body ||
        typeof body !== "object" ||
        Array.isArray(body) ||
        Object.keys(body).some(
          (key) => !cancel || !["ticket", "ticket_id"].includes(key),
        )
      )
        throw Error();
      if (cancel) ticketId = body.ticket_id ?? body.ticket;
    } catch {
      throw Error("malformed_message");
    }
  }
  if (
    (status || ticketId !== undefined) &&
    (typeof ticketId !== "string" || !UUID.test(ticketId))
  )
    return json({ error: "invalid_ticket" }, 400);

  if (!env.QUICKPLAY_QUEUE)
    return json({ error: "quickplay_unavailable" }, 503);
  let rating: number | undefined;
  let tier: ReliabilityTier | undefined;
  if (join) {
    // Slow profile I/O must not hold the queue's serialized matching or alarm.
    try {
      const response = await serviceRpc(env, "get_quickplay_profile", {
        p_user: auth.userId,
      });
      const profile = (await response.json()) as {
        rating: number;
        matches: number;
        banned: boolean;
      };
      if (
        typeof profile?.banned !== "boolean" ||
        !Number.isSafeInteger(profile.rating) ||
        !Number.isSafeInteger(profile.matches) ||
        profile.matches < 0
      )
        throw Error("invalid_quickplay_profile");
      if (profile.banned) return json({ error: "quickplay_banned" }, 403);
      rating = profile.rating;
    } catch {
      return json({ error: "quickplay_unavailable" }, 503);
    }
    if (env.FAIR_PLAY_QUICKPLAY === "on") {
      // Optional and fail-open: an outage only loses the preference, never the queue.
      try {
        const response = await serviceRpc(env, "get_quickplay_reliability", { p_user: auth.userId });
        const body = (await response.json()) as { tier?: unknown };
        if (body?.tier === "good" || body?.tier === "low") tier = body.tier;
      } catch { /* normal tier */ }
    }
  }
  return env.QUICKPLAY_QUEUE.getByName("quickplay-v1", {
    locationHint: "eeur",
  }).fetch("https://internal" + url.pathname, {
    method: "POST",
    body: JSON.stringify({ auth, ticketId, rating, receivedAt, ...(tier ? { tier } : {}) }),
  });
}

export class QuickPlayQueue extends DurableObject<Env> {
  private operations: Promise<unknown> = Promise.resolve();

  protected now() {
    return Date.now();
  }

  private serial<T>(operation: () => Promise<T>) {
    const next = this.operations.then(operation);
    this.operations = next.catch(() => {});
    return next;
  }

  private async save(state: QueueState) {
    await this.ctx.storage.put(KEY, state);
  }

  private async schedule(state: QueueState) {
    if (state.pending) {
      // Keep a wake-up across a reset or a lost response from either DO.
      await this.ctx.storage.setAlarm(this.now() + 1000);
      return;
    }
    if (!state.tickets.length && !state.cancellations?.length) {
      await this.ctx.storage.deleteAlarm();
      return;
    }
    const now = this.now();
    const next = Math.min(
      ...(state.cancellations ?? []).map(
        (c) => c.receivedAt + CANCEL_FENCE_TTL,
      ),
      ...state.tickets.map((t) =>
        t.result
          ? t.expiresAt
          : Math.min(
              t.expiresAt,
              presenceUntil(t),
              t.joinedAt +
                (Math.floor((now - t.joinedAt) / WINDOW_STEP) + 1) *
                  WINDOW_STEP,
            ),
      ),
    );
    await this.ctx.storage.setAlarm(Math.max(now + 1, next));
  }

  private async completeAssignment(state: QueueState) {
    const assignment = state.pending!;
    const selected = assignment.ids.map((id) =>
      state.tickets.find((ticket) => ticket.id === id)!,
    );
    const owner = selected[0].userId;
    const now = this.now();
    const cancelReservation = () =>
      guard(this.env, {
        op: "cancel",
        user: owner,
        matchId: assignment.roomId,
      });
    let result: "busy" | "expired" | undefined;
    let join: JoinAck | undefined;
    if (
      assignment.expiresAt <= now ||
      selected.some((t) => t.expiresAt <= now || presenceUntil(t) <= now || !permitted(this.env, t.userId))
    ) {
      await cancelReservation();
      result = "expired";
    } else {
      try {
        await guard(this.env, {
          op: "reserve_quickplay",
          user: owner,
          matchId: assignment.roomId,
          users: selected.map((t) => t.userId),
        });
      } catch (error) {
        if (!(error instanceof PilotError)) throw error;
        if (error.code === "active_match_limit") result = "busy";
        else if (error.status === 403) {
          await cancelReservation();
          result = "expired";
        } else throw error;
      }
    }
    if (!result) {
      const roster: QuickPlayPlayer[] = selected.map(
        ({ userId, displayName }) => ({ userId, displayName }),
      );
      const response = await this.env.MATCHES.getByName(
        assignment.roomId,
      ).fetch("https://internal/quickplay-bootstrap", {
        method: "POST",
        body: JSON.stringify({ matchId: assignment.roomId, roster }),
      });
      if (!response.ok) {
        await response.body?.cancel();
        if (response.status >= 500) throw Error("quickplay_bootstrap_failed");
        await cancelReservation();
        result = "expired";
      } else {
        join = (await response.json()) as JoinAck;
      }
    }
    const botSeats = [0, 1, 2, 3].slice(selected.length);
    for (const ticket of selected) {
      ticket.result = join
        ? {
            status: "matched",
            room_id: assignment.roomId,
            bot_seats: botSeats,
            join: { ...join, moveId: ticket.id, duplicate: false },
          }
        : { status: result! };
      ticket.expiresAt = this.now() + (join ? QUICKPLAY_JOIN_TTL : RESULT_TTL);
    }
    delete state.pending;
    await this.save(state);
  }

  private async match(state: QueueState) {
    if (state.pending) {
      await this.schedule(state);
      await this.completeAssignment(state);
    }
    const now = this.now();
    state.tickets = state.tickets.filter(
      (t) => t.expiresAt > now && (t.result || presenceUntil(t) > now) && permitted(this.env, t.userId),
    );
    const waiting = state.tickets.filter((t) => !t.result);
    // Exhaust full human groups before assigning a partial group to bots.
    for (const allowBots of [false, true]) {
      for (const anchor of waiting) {
        if (anchor.result || (allowBots && now - anchor.joinedAt < MATCH_AFTER))
          continue;
        const selected = [anchor];
        const opponents = waiting.filter(
          (t) =>
            t !== anchor &&
            !t.result &&
            tiersCompatible(t, anchor, now) &&
            Math.abs(t.rating - anchor.rating) <=
              Math.min(windowFor(t, now), windowFor(anchor, now)),
        );
        opponents.sort(
          (a, b) =>
            Number(tierOf(b) === tierOf(anchor)) - Number(tierOf(a) === tierOf(anchor)) ||
            Math.abs(a.rating - anchor.rating) -
            Math.abs(b.rating - anchor.rating),
        );
        for (const candidate of opponents) {
          if (
            selected.every(
              (ticket) =>
                tiersCompatible(candidate, ticket, now) &&
                Math.abs(candidate.rating - ticket.rating) <=
                Math.min(windowFor(candidate, now), windowFor(ticket, now)),
            )
          )
            selected.push(candidate);
          if (selected.length === 4) break;
        }
        if (selected.length < 4 && !allowBots) continue;
        state.pending = {
          roomId: crypto.randomUUID().replaceAll("-", ""),
          ids: selected.map((t) => t.id),
          expiresAt: this.now() + ASSIGNMENT_TTL,
        };
        await this.schedule(state);
        await this.save(state);
        await this.completeAssignment(state);
      }
    }
  }

  async fetch(request: Request): Promise<Response> {
    if (this.env.QUICKPLAY !== "on") return json({ error: "not_found" }, 404);
    const path = new URL(request.url).pathname;
    const { auth, ticketId, rating, receivedAt, tier } = (await request.json()) as {
      auth: Auth;
      ticketId?: string;
      rating?: number;
      tier?: ReliabilityTier;
      receivedAt: number;
    };
    return this.serial(async () => {
      if (!permitted(this.env, auth.userId))
        return json({ error: "pilot_forbidden" }, 403);
      if (auth.expiresAt <= this.now())
        return json({ error: "auth_expired" }, 401);
      const state = (await this.ctx.storage.get<QueueState>(KEY)) ?? {
        tickets: [],
      };
      state.cancellations = this.recentCancellations(state);
      try {
        if (path === "/quickplay/cancel") {
          // The client can cancel while its join is still waiting on the profile RPC.
          if (!ticketId) {
            state.cancellations = state.cancellations.filter(
              (c) => c.userId !== auth.userId || c.receivedAt > receivedAt,
            );
            if (!state.cancellations.some((c) => c.userId === auth.userId))
              state.cancellations.push({ userId: auth.userId, receivedAt });
            state.cancellations = state.cancellations.slice(-MAX_TICKETS);
          }
          const owned = state.tickets.find((ticket) => ticket.userId === auth.userId &&
            (ticketId === undefined || ticket.id === ticketId));
          if (owned && state.pending?.ids.includes(owned.id)) await this.completeAssignment(state);
          if (owned?.expiresAt && owned.expiresAt > this.now() && owned.result?.status === "matched")
            return json({ status: "already_matched", room_id: owned.result.room_id });
          state.tickets = state.tickets.filter(
            (ticket) =>
              ticket.userId !== auth.userId ||
              ticket.result ||
              state.pending?.ids.includes(ticket.id) ||
              (ticketId !== undefined && ticket.id !== ticketId),
          );
          return json({ status: "cancelled" });
        }
        if (path === "/quickplay/status") {
          const waiting = state.tickets.find((t) => t.id === ticketId && t.userId === auth.userId && !t.result);
          if (waiting && waiting.expiresAt > this.now() && presenceUntil(waiting) > this.now()) {
            waiting.presenceUntil = this.now() + PRESENCE_TTL;
            waiting.expiresAt = auth.expiresAt;
          }
        }
        await this.match(state);
        if (path === "/quickplay/join") {
          if (
            receivedAt + CANCEL_FENCE_TTL <= this.now() ||
            state.cancellations.some(
              (c) => c.userId === auth.userId && c.receivedAt >= receivedAt,
            )
          )
            return json({ status: "expired" });
          if (rating === undefined)
            return json({ error: "quickplay_unavailable" }, 503);
          let ticket = state.tickets.find(
            (t) =>
              t.userId === auth.userId &&
              (!t.result || t.result.status === "matched"),
          );
          if (!ticket) {
            state.tickets = state.tickets.filter(
              (t) => t.userId !== auth.userId,
            );
            if (state.tickets.length >= MAX_TICKETS)
              return json({ status: "busy" });
            ticket = {
              userId: auth.userId,
              displayName: (auth.displayName ?? "")
                .replace(/[\p{C}]/gu, " ")
                .trim()
                .slice(0, 32),
              id: crypto.randomUUID(),
              rating,
              ...(tier === "good" || tier === "low" ? { tier } : {}),
              joinedAt: this.now(),
              expiresAt: auth.expiresAt,
              presenceUntil: this.now() + PRESENCE_TTL,
            };
            state.tickets.push(ticket);
            await this.schedule(state);
            await this.save(state);
            // A fourth admission can fill a room immediately.
            await this.match(state);
          }
          return json({ ticket_id: ticket.id, status: "searching" });
        }
        const ticket = state.tickets.find(
          (t) => t.id === ticketId && t.userId === auth.userId,
        );
        if (!ticket) return json({ status: "expired" });
        return json(
          ticket.result ?? {
            status: "searching",
            waited_s: Math.floor((this.now() - ticket.joinedAt) / 1000),
          },
        );
      } catch {
        return json({ error: "quickplay_unavailable" }, 503);
      } finally {
        await this.save(state);
        await this.schedule(state);
      }
    });
  }

  private recentCancellations(state: QueueState) {
    const now = this.now();
    return (state.cancellations ?? []).filter(
      (c) => c.receivedAt + CANCEL_FENCE_TTL > now,
    );
  }

  async alarm() {
    await this.serial(async () => {
      const state = await this.ctx.storage.get<QueueState>(KEY);
      if (!state) return;
      if (this.env.QUICKPLAY !== "on" || !pilotActive(this.env)) {
        await this.ctx.storage.delete(KEY);
        return;
      }
      state.cancellations = this.recentCancellations(state);
      await this.match(state);
      await this.save(state);
      await this.schedule(state);
    });
  }
}
