import {
  allowedByTieGate,
  canPlace,
  deal,
  hasMove,
  place,
  pips,
  scoreHand,
  secureRandom,
  team,
  tile,
  validTile,
  type BoardTile,
  type Side,
  type TileId,
} from "./DominoRules";
import {newInitial13,initial13Award,type Initial13} from "./Initial13";
import { sanitizeTableProps, type TableProps } from "./TableProps";
import type { SocialMessage } from "../protocol/validation";

export type Status =
  | "waiting"
  | "lobby_ready"
  | "dealing"
  | "playing"
  | "round_completed"
  | "starting_next_round"
  | "extension_vote"
  | "completed"
  | "abandoned";
export type Player = { userId: string; seat: number | null; ready: boolean; displayName?: string; tableProps?: TableProps };
export type Match = {
  initial13?: Initial13;
  botSeats?: number[];
  quickPlayJoinBy?: number;
  mode?: "friends_vs_bots";
  /** Chaos friend room: one random house rule per round, never rated. */
  chaos?: true;
  chaosRule?: ChaosRule | null;
  id: string;
  version: number;
  status: Status;
  owner: string;
  players: Player[];
  hands: TileId[][];
  board: BoardTile[];
  turn: number | null;
  deadline: number | null;
  requiredDouble: number;
  firstOfSet: boolean;
  previousWinner: number | null;
  opening: boolean;
  carry: number;
  setScores: [number, number];
  matchWins: [number, number];
  target: 3 | 5 | 6 | number;
  round: number;
  sequence: number;
  nextSet: boolean;
  pendingExtensionVote: boolean;
  continued: boolean[];
  lastRound: Record<string, unknown> | null;
  winner: 0 | 1 | null;
  completedAt: number | null;
  finalizationId: string | null;
  vote: (boolean | null)[];
  voteDeadline: number | null;
  expiresAt: number;
};
export const CHAOS_RULES = ["double_stakes", "blitz", "big_bonus"] as const;
export type ChaosRule = (typeof CHAOS_RULES)[number];
/** Blitz turns are short; a turn with no legal tile keeps the normal pass delay. */
export const CHAOS_BLITZ_SECONDS = 7;
export const CHAOS_BIG_BONUS = 25;
/** Applies the round's chaos rule to a won round's award. */
export function chaosAward(rule: ChaosRule | null | undefined, kind: "normal" | "locked" | "tie", award: number): number {
  if (rule === "double_stakes") return award * 2;
  if (rule === "big_bonus" && kind === "normal") return award + CHAOS_BIG_BONUS;
  return award;
}
export type Action = {
  type:
    | "join_match"
    | "select_seat"
    | "set_table_props"
    | "set_ready"
    | "start_match"
    | "play_tile"
    | "pass_turn"
    | "start_next_round"
    | "vote_extension"
    | "leave_match";
  seat?: number;
  ready?: boolean;
  tableProps?: Partial<Record<keyof TableProps, unknown>>;
  target?: number;
  tileId?: number;
  side?: Side;
  vote?: boolean;
};
export class MatchError extends Error {
  constructor(public code: string) {
    super(code);
  }
}
const fail = (code: string): never => {
  throw new MatchError(code);
};
export const createMatch = (id: string, owner: string, now: number): Match => ({
  initial13: newInitial13(),
  id,
  version: 0,
  status: "waiting",
  owner,
  players: [{ userId: owner, seat: null, ready: false }],
  hands: [[], [], [], []],
  board: [],
  turn: null,
  deadline: null,
  requiredDouble: 1,
  firstOfSet: true,
  previousWinner: null,
  opening: false,
  carry: 0,
  setScores: [0, 0],
  matchWins: [0, 0],
  target: 6,
  round: 0,
  sequence: 0,
  nextSet: false,
  pendingExtensionVote: false,
  continued: [false, false, false, false],
  lastRound: null,
  winner: null,
  completedAt: null,
  finalizationId: null,
  vote: [null, null, null, null],
  voteDeadline: null,
  expiresAt: now + 8 * 3600000,
});
const seatOf = (m: Match, user: string): number => {
  const p = m.players.find((x) => x.userId === user);
  if (!p || p.seat === null) fail("not_seated");
  return p!.seat!;
};
/** Ephemeral presentation channel: never applies an Action or modifies Match. */
export function socialEvent(m: Match, user: string, social: SocialMessage, now: number) {
  const player = m.players.find(p => p.userId === user);
  if (!player) fail("not_member");
  if (player!.seat === null) fail("not_seated");
  if (now >= m.expiresAt) fail("match_expired");
  if (social.type === "rematch_offer") {
    // Only a finished match can offer the next table, and never to itself.
    if (m.status !== "completed") fail("invalid_phase");
    if (social.roomId === m.id) fail("invalid_target");
    return { v: 1, type: "social", matchId: m.id, seat: player!.seat!, social };
  }
  if (m.status === "completed" || m.status === "abandoned") fail("invalid_phase");
  if (social.type === "table_gift") {
    if (!["playing", "round_completed", "extension_vote"].includes(m.status)) fail("invalid_phase");
    if (social.toSeat === player!.seat) fail("social_self_denied");
    if (!m.players.some(p => p.seat === social.toSeat)) fail("not_seated");
  }
  return { v: 1, type: "social", matchId: m.id, seat: player!.seat!, social };
}
/** Sliding window is separate from gameplay state and survives socket replacement. */
export function reactionWindow(history: number[], now: number): number[] | null {
  const recent = history.filter(time => time > now - 30000);
  if (recent.length >= 5 || recent.some(time => now - time < 2000)) return null;
  return [...recent, now];
}
const timer = (m: Match, now: number) => {
  if (m.turn === null) {
    m.deadline = null;
    return;
  }
  const hand = m.hands[m.turn],
    legal = hasMove(m.board, hand);
  if (m.botSeats?.includes(m.turn)) {
    m.deadline = now + 600 + secureRandom(1201);
    return;
  }
  const seconds = legal ? (m.chaosRule === "blitz" ? CHAOS_BLITZ_SECONDS : hand.length >= 4 ? 15 : 30) : 5;
  m.deadline = now + seconds * 1000;
};
function beginRound(m: Match, now: number, random: (max: number) => number) {
  if (m.nextSet) {
    m.setScores = [0, 0];
    m.carry = 0;
    m.nextSet = false;
  }
  m.status = "dealing";
  m.hands = deal(random);
  if (m.chaos) {
    // Never the same rule twice in a row.
    const choices = CHAOS_RULES.filter((rule) => rule !== m.chaosRule);
    m.chaosRule = choices[random(choices.length)];
  }
  m.board = [];
  m.opening = true;
  m.round++;
  m.sequence = 0;
  m.turn = (m.initial13?.active || m.firstOfSet)
    ? m.hands.findIndex((h) =>
        h.includes(tile(m.initial13?.active ? 1 : m.requiredDouble, m.initial13?.active ? 1 : m.requiredDouble)),
      )
    : m.previousWinner;
  if (m.turn === null || m.turn < 0) fail("invalid_starter");
  m.status = "playing";
  timer(m, now);
}
function afterReview(m: Match, now: number, random: (max: number) => number) {
  if (m.pendingExtensionVote) {
    m.pendingExtensionVote = false;
    m.status = "extension_vote";
    m.deadline = null;
    m.vote = Array.from({ length: 4 }, (_, seat) => m.botSeats?.includes(seat) ? true : null);
    m.voteDeadline = now + 15000;
    return;
  }
  m.status = "starting_next_round";
  beginRound(m, now, random);
}
function settle(m: Match, actor: number, now: number) {
  const carryIn=m.carry;
  let winner: 0 | 1 | null = null,
    kind: "normal" | "locked" | "tie" | null = null,
    base = 0;
  if (m.hands[actor].length === 0) {
    winner = team(actor);
    kind = "normal";
    base = m.hands.reduce(
      (n, h, s) => n + (team(s) !== winner ? scoreHand(h) : 0),
      0,
    );
  } else if (!m.hands.some((h) => hasMove(m.board, h))) {
    const scores: [number, number] = [0, 0];
    m.hands.forEach((h, s) => (scores[team(s)] += scoreHand(h)));
    if (scores[0] === scores[1]) {
      kind = "tie";
      m.carry = Math.max(m.carry, scores[0] + scores[1]);
    } else {
      winner = scores[0] < scores[1] ? 0 : 1;
      kind = "locked";
      base = scores[1 - winner];
    }
  }
  if (!kind) return;
  const award = winner === null ? 0 : m.chaos ? chaosAward(m.chaosRule, kind, base + m.carry) : base + m.carry;
  // Old persisted states predate GAME-003. Existing official scores keep it inactive.
  const gate=initial13Award(m.initial13??newInitial13(),winner,award,m.setScores);
  m.initial13=gate;
  if (winner !== null) {
    m.carry = 0;
    if (award <= 0) fail("zero_award");
    m.setScores[winner] += gate.officialAward;
  }
  m.lastRound = {
    kind,
    winner,
    award,
    base,
    carry: m.carry,
    carryIn,
    actor,
    setScores: [...m.setScores],
    round: m.round,
    initial13: {...gate},
    players: m.hands.map((hand,seat)=>({seat,points:scoreHand(hand),pips:hand.reduce((sum,id)=>sum+pips(id)[0]+pips(id)[1],0)})),
  };
  m.turn = null;
  m.deadline = null;
  m.status = "round_completed";
  m.nextSet = false;
  m.continued = Array.from({ length: 4 }, (_, seat) => m.botSeats?.includes(seat) ?? false);
  m.pendingExtensionVote = false;
  if (kind === "normal" || kind === "tie") m.previousWinner = actor;
  else m.previousWinner = team(actor) === winner ? actor : (actor + 2) % 4;
  m.firstOfSet = false;
  if (winner !== null && m.setScores[winner] >= 101) {
    m.matchWins[winner] = Math.min(
      m.target,
      m.matchWins[winner] + (m.setScores[1 - winner] === 0 ? 2 : 1),
    );
    if (m.matchWins[winner] >= m.target) {
      m.status = "completed";
      m.winner = winner;
      m.completedAt = now;
      m.finalizationId = `${m.id}:final:v1`;
      m.expiresAt = now + 7 * 86400000;
    } else {
      m.nextSet = true;
      m.requiredDouble = (m.requiredDouble + 1) % 7;
      m.firstOfSet = true;
      m.previousWinner = null;
      m.carry = 0;
      if (m.matchWins[0] === m.target - 1 && m.matchWins[1] === m.target - 1)
        m.pendingExtensionVote = true;
    }
  }
  if (m.status === "round_completed") m.deadline = now + 30000;
}
function play(
  m: Match,
  seat: number,
  id: number,
  side: Side,
  now: number,
  random: (max: number) => number,
) {
  if (m.status !== "playing") fail("invalid_phase");
  if (m.turn !== seat) fail("not_your_turn");
  if (now >= m.deadline!) fail("turn_expired");
  if (!validTile(id) || !m.hands[seat].includes(id)) fail("tile_not_owned");
  if (side !== "left" && side !== "right") fail("invalid_side");
  if (
    m.opening &&
    (m.initial13?.active || m.firstOfSet) &&
    id !== tile(m.initial13?.active ? 1 : m.requiredDouble, m.initial13?.active ? 1 : m.requiredDouble)
  )
    fail("required_double");
  if (!canPlace(m.board, id, side)) fail("illegal_placement");
  if (
    m.board.length &&
    !allowedByTieGate(m.board, m.hands, seat, id, side, m.carry)
  )
    fail("tie_lock_forbidden");
  m.board = place(m.board, id, side, m.sequence++);
  m.hands[seat].splice(m.hands[seat].indexOf(id), 1);
  m.turn = (seat + 1) % 4;
  if (m.opening) {
    m.opening = false;
    const next = (seat + 1) % 4,
      partner = (next + 2) % 4;
    if (
      !m.initial13?.active && !m.firstOfSet &&
      !hasMove(m.board, m.hands[next]) &&
      !hasMove(m.board, m.hands[partner])
    ) {
      m.round--;
      beginRound(m, now, random);
      return;
    }
  }
  settle(m, seat, now);
  if (m.status === "playing") timer(m, now);
}
function pass(m: Match, seat: number, now: number) {
  if (m.status !== "playing" || m.opening) fail("invalid_phase");
  if (m.turn !== seat) fail("not_your_turn");
  if (now >= m.deadline!) fail("turn_expired");
  if (hasMove(m.board, m.hands[seat])) fail("legal_move_exists");
  m.turn = (seat + 1) % 4;
  settle(m, seat, now);
  if (m.status === "playing") timer(m, now);
}
export function apply(
  m: Match,
  user: string,
  action: Action,
  now: number,
  random: (max: number) => number = secureRandom,
): Match {
  const n: Match = structuredClone(m);
  if (
    now >= n.expiresAt &&
    n.status !== "completed" &&
    n.status !== "abandoned"
  )
    fail("match_expired");
  if (n.status === "completed" || n.status === "abandoned")
    fail("invalid_phase");
  const p = n.players.find((x) => x.userId === user);
  if (action.type === "join_match") {
    if (n.status !== "waiting" && n.status !== "lobby_ready")
      fail("invalid_phase");
    if (p) fail("already_member");
    if (n.players.length >= (n.mode === "friends_vs_bots" ? 2 : 4)) fail("match_full");
    n.players.push({ userId: user, seat: n.mode === "friends_vs_bots" ? 2 : null, ready: n.mode === "friends_vs_bots" });
  } else {
    if (!p) fail("not_member");
    switch (action.type) {
      case "select_seat":
        if (n.mode === "friends_vs_bots") fail("invalid_phase");
        if (n.status !== "waiting" && n.status !== "lobby_ready")
          fail("invalid_phase");
        if (
          !Number.isInteger(action.seat) ||
          action.seat! < 0 ||
          action.seat! > 3
        )
          fail("invalid_seat");
        if (n.players.some((x) => x !== p && x.seat === action.seat))
          fail("seat_taken");
        if (p!.seat === action.seat) fail("no_state_change");
        p!.seat = action.seat!;
        p!.ready = false;
        break;
      case "set_table_props": {
        if (p!.seat === null) fail("not_seated");
        const { drink, snack, hookah } = sanitizeTableProps(action.tableProps);
        const old = p!.tableProps;
        if (drink === (old?.drink ?? "") && snack === (old?.snack ?? "") &&
          hookah === (old?.hookah ?? "")) return m;
        if (drink || snack || hookah) p!.tableProps = { drink, snack, hookah };
        else delete p!.tableProps;
        return n; // Cosmetics have no effect on the gameplay revision.
      }
      case "set_ready":
        if (n.mode === "friends_vs_bots") fail("invalid_phase");
        if (n.status !== "waiting" && n.status !== "lobby_ready")
          fail("invalid_phase");
        if (p!.seat === null || typeof action.ready !== "boolean")
          fail("invalid_ready");
        if (p!.ready === action.ready) fail("no_state_change");
        p!.ready = action.ready!;
        break;
      case "start_match":
        if (user !== n.owner) fail("owner_required");
        if (n.mode === "friends_vs_bots" && n.status === "lobby_ready" && n.players.length === 2) {
          n.botSeats = [1, 3];
          for (const seat of n.botSeats)
            n.players.push({ userId: crypto.randomUUID(), seat, displayName: "Bot", ready: true });
        }
        if (
          n.status !== "lobby_ready" ||
          n.players.length !== 4 ||
          n.players.some((x) => x.seat === null || !x.ready)
        )
          fail("lobby_not_ready");
        if (![3, 5, 6].includes(action.target ?? 6)) fail("invalid_target");
        n.target = action.target ?? 6;
        beginRound(n, now, random);
        break;
      case "play_tile":
        play(n, seatOf(n, user), action.tileId!, action.side!, now, random);
        break;
      case "pass_turn":
        pass(n, seatOf(n, user), now);
        break;
      case "start_next_round":
        if (n.status !== "round_completed") fail("invalid_phase");
        if (n.continued[seatOf(n, user)]) fail("already_continued");
        n.continued[seatOf(n, user)] = true;
        if (n.continued.every(Boolean)) afterReview(n, now, random);
        break;
      case "vote_extension":
        if (n.status !== "extension_vote") fail("invalid_phase");
        if (typeof action.vote !== "boolean") fail("invalid_vote");
        if (n.vote[seatOf(n, user)] !== null) fail("already_voted");
        n.vote[seatOf(n, user)] = action.vote!;
        if (action.vote === false || n.vote.every((v) => v === true)) {
          if (n.vote.every((v) => v === true)) n.target++;
          n.voteDeadline = null;
          beginRound(n, now, random);
        }
        break;
      case "leave_match":
        if (n.status !== "waiting" && n.status !== "lobby_ready")
          fail("invalid_phase");
        if (n.status === "waiting" || n.status === "lobby_ready") {
          n.players = n.players.filter((x) => x.userId !== user);
          if (user === n.owner) {
            if (n.mode === "friends_vs_bots") n.players = [];
            n.owner = n.players[0]?.userId ?? "";
          }
          if (!n.players.length) {
            n.status = "abandoned";
            n.expiresAt = now + 3600000;
          }
        }
        break;
      default:
        fail("invalid_action");
    }
  }
  if (n.status === "waiting" || n.status === "lobby_ready")
    n.status =
      n.players.length === (n.mode === "friends_vs_bots" ? 2 : 4) &&
      n.players.every((x) => x.seat !== null && x.ready)
        ? "lobby_ready"
        : "waiting";
  n.version++;
  return n;
}
export function onDeadline(
  m: Match,
  now: number,
  random: (max: number) => number = secureRandom,
): Match | null {
  const n = structuredClone(m) as Match;
  if (
    now >= n.expiresAt &&
    n.status !== "completed" &&
    n.status !== "abandoned"
  ) {
    n.status = "abandoned";
    n.turn = null;
    n.deadline = null;
    n.voteDeadline = null;
    n.expiresAt = now + 3600000;
    n.version++;
    return n;
  }
  if (n.status === "playing" && n.deadline !== null && now >= n.deadline) {
    const seat = n.turn!;
    if (!hasMove(n.board, n.hands[seat])) {
      n.turn = (seat + 1) % 4;
      settle(n, seat, now);
      if (n.status === "playing") timer(n, now);
    } else {
      let opts: { id: number; side: Side }[] = [];
      for (const id of n.hands[seat])
        for (const side of (n.board.length
          ? ["left", "right"]
          : ["left"]) as Side[])
          if (
            canPlace(n.board, id, side) &&
            (!n.opening ||
              !(n.initial13?.active || n.firstOfSet) ||
              id === tile(n.initial13?.active ? 1 : n.requiredDouble, n.initial13?.active ? 1 : n.requiredDouble)) &&
            (!n.board.length ||
              allowedByTieGate(n.board, n.hands, seat, id, side, n.carry))
          )
            opts.push({ id, side });
      if (!opts.length) fail("no_auto_move");
      // Rank only filtered legal moves; left precedes right for the same tile.
      opts.sort((a, b) => {
        const [al, ar] = pips(a.id), [bl, br] = pips(b.id);
        return (
          bl + br - (al + ar) ||
          Number(bl === br) - Number(al === ar) ||
          a.id - b.id ||
          (a.side === b.side ? 0 : a.side === "left" ? -1 : 1)
        );
      });
      const choice = opts[0];
      n.deadline = now + 1000;
      play(n, seat, choice.id, choice.side, now, random);
    }
    n.version++;
    return n;
  }
  if (
    n.status === "round_completed" &&
    n.deadline !== null &&
    now >= n.deadline
  ) {
    afterReview(n, now, random);
    n.version++;
    return n;
  }
  if (
    n.status === "extension_vote" &&
    n.voteDeadline !== null &&
    now >= n.voteDeadline
  ) {
    n.target++;
    n.voteDeadline = null;
    beginRound(n, now, random);
    n.version++;
    return n;
  }
  return null;
}
// Explicit resume, never catch up elapsed turns or reset authentication clocks.
export function resumeTimers(m: Match, now: number): Match {
  const n = structuredClone(m);
  if (n.status === "playing") timer(n, now);
  else if (n.status === "round_completed") n.deadline = now + 30000;
  else if (n.status === "extension_vote") n.voteDeadline = now + 15000;
  n.expiresAt = Math.max(n.expiresAt, now + 2 * 3600000);
  n.version++;
  return n;
}
function publicLastRound(
  value: Record<string, unknown> | null,
): Record<string, unknown> | null {
  if (!value) return null;

  // An allowlisted key is not sufficient: persisted data may put a private
  // object/array inside a normally numeric field. Fail closed on malformed
  // known fields instead of forwarding them through HTTP or WSS projections.
  const count = (v: unknown) => typeof v === "number" && Number.isSafeInteger(v) && v >= 0;
  const seat = (v: unknown) => count(v) && (v as number) < 4;
  const team = (v: unknown) => v === null || v === 0 || v === 1;
  if (!["normal", "locked", "tie"].includes(value.kind as string) ||
      !count(value.round) || value.round === 0 || !team(value.winner) ||
      !seat(value.actor) ||
      !["award", "base", "carry"].every(key => count(value[key])) ||
      (value.carryIn !== undefined && !count(value.carryIn)) ||
      !Array.isArray(value.setScores) || value.setScores.length !== 2 || !value.setScores.every(count)) return null;

  const initial13 = value.initial13;
  const reasons = new Set(["new_match", "non_scoring", "normal", "first_official", "interrupted", "phantom_added", "phantom_expired"]);
  if (initial13 !== undefined && initial13 !== null) {
    if (typeof initial13 !== "object" || Array.isArray(initial13)) return null;
    for (const [key, field] of Object.entries(initial13)) {
      if (["active", "committed", "wasInitial"].includes(key) && typeof field !== "boolean") return null;
      if (["points", "hands", "officialAward"].includes(key) && !count(field)) return null;
      if (key === "phantomTeam" && !team(field)) return null;
      if (key === "reason" && (typeof field !== "string" || !reasons.has(field))) return null;
    }
  }
  const publicInitial13 =
    initial13 && typeof initial13 === "object" && !Array.isArray(initial13)
      ? Object.fromEntries(
          [
            "active",
            "committed",
            "phantomTeam",
            "points",
            "hands",
            "officialAward",
            "wasInitial",
            "reason",
          ]
            .filter((key) => key in initial13)
            .map((key) => [key, (initial13 as Record<string, unknown>)[key]]),
        )
      : null;

  // Durable Object state can outlive a Worker deployment. Project through an
  // allowlist so snapshots from older versions cannot re-emit saved raw hands
  // or any unrecognized identity/token fields.
  const players = Array.isArray(value.players)
    ? value.players.map((entry) => {
        const player =
          entry && typeof entry === "object" && !Array.isArray(entry)
            ? (entry as Record<string, unknown>)
            : {};
        return {
          seat: player.seat,
          points: player.points,
          pips: player.pips,
        };
      })
    : [];
  if (value.players !== undefined && (!Array.isArray(value.players) || players.length !== 4 ||
      !players.every((player, index) => player.seat === index && count(player.points) && count(player.pips)))) return null;

  const projected: Record<string, unknown> = {
    kind: value.kind,
    winner: value.winner,
    award: value.award,
    base: value.base,
    carry: value.carry,
    actor: value.actor,
    setScores: [...value.setScores],
    round: value.round,
  };
  // These fields were added after early matches were persisted. Keep them
  // optional so old snapshots still satisfy the existing client contract.
  if (typeof value.carryIn === "number") projected.carryIn = value.carryIn;
  if (publicInitial13) projected.initial13 = publicInitial13;
  if (Array.isArray(value.players)) projected.players = players;
  return projected;
}

/** includeModes: true for room-mode clients; "chaos" for clients that also read chaos rooms. */
export type ModeLevel = boolean | "chaos";
export const publicState = (m: Match, includeTableProps = true, includeModes: ModeLevel = false) => ({
  ...(includeModes && m.mode ? { mode: m.mode } : {}),
  ...(includeModes && m.botSeats ? { bot_seats: m.botSeats } : {}),
  ...(includeModes === "chaos" && m.chaos ? { chaos: true, chaosRule: m.chaosRule ?? null } : {}),
  id: m.id,
  version: m.version,
  status: m.status,
  ownerSeat: m.players.find((p) => p.userId === m.owner)?.seat ?? null,
  players: m.players.map((p) => ({
    seat: p.seat, ready: p.ready,
    ...(p.displayName ? { displayName: p.displayName } : {}),
    ...(includeTableProps && p.seat !== null && p.tableProps ? { tableProps: p.tableProps } : {}),
  })),
  board: m.board,
  ends: m.board.length ? [m.board[0].left, m.board.at(-1)!.right] : null,
  handCounts: m.hands.map((h) => h.length),
  turn: m.turn,
  deadline: m.deadline,
  requiredDouble: m.opening && (m.initial13?.active || m.firstOfSet) ? (m.initial13?.active ? 1 : m.requiredDouble) : null,
  opening: m.opening,
  setScores: m.setScores,
  matchWins: m.matchWins,
  target: m.target,
  round: m.round,
  lastRound: publicLastRound(m.lastRound),
  continued: m.status === "round_completed" ? m.continued : null,
  winner: m.winner,
  completedAt: m.completedAt,
  vote: m.status === "extension_vote" ? m.vote : null,
  voteDeadline: m.voteDeadline,
});
export const privateState = (m: Match, user: string, includeTableProps = true, includeModes: ModeLevel = false) => ({
  public: publicState(m, includeTableProps, includeModes),
  seat: m.players.find((p) => p.userId === user)?.seat ?? null,
  hand: (() => {
    const s = m.players.find((p) => p.userId === user)?.seat;
    return s === null || s === undefined ? [] : [...m.hands[s]];
  })(),
});
export const finalResult = (m: Match) =>
  m.status === "completed"
    ? {
        matchId: m.id,
        ...(m.mode ? { mode: m.mode } : {}),
        ...(m.botSeats ? { bot_seats: m.botSeats } : {}),
        ...(m.chaos ? { chaos: true } : {}),
        finalizationId: m.finalizationId,
        players: m.players.filter(p => !m.mode || !m.botSeats?.includes(p.seat!)).map((p) => ({
          userId: p.userId,
          seat: p.seat,
          team: team(p.seat!),
        })),
        finalSetScores: m.setScores,
        matchWins: m.matchWins,
        winner: m.winner,
        loser: 1 - m.winner!,
        completedAt: m.completedAt,
      }
    : null;
