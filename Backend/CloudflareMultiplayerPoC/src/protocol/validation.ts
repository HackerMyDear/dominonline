import type { Action } from "../match/MatchEngine";
import { validTile } from "../match/DominoRules";
export type SocialMessage = { type: "reaction"; reactionId: number } |
  { type: "table_gift"; eventId: string; toSeat: number; itemKey: string } |
  { type: "rematch_offer"; roomId: string };
export const tableGiftKeys = new Set(["drink_classic_tea", "drink_lemon_tea", "drink_turkish_coffee"]);
export const socialHeader = "X-Domino-Social";
export function parseSocialHello(value: unknown): void {
  if (!value || typeof value !== "object" || Array.isArray(value))
    throw Error("malformed_message");
  const e = value as Record<string, unknown>;
  if (e.v !== 1 || e.type !== "social_hello" ||
      Object.keys(e).some(k => !["v", "type"].includes(k)))
    throw Error("malformed_message");
}
export function parseSocialEnvelope(value: unknown): SocialMessage {
  if (!value || typeof value !== "object" || Array.isArray(value))
    throw Error("malformed_message");
  const e = value as Record<string, unknown>;
  if (e.v !== 1 || e.type !== "social" ||
      Object.keys(e).some(k => !["v", "type", "social"].includes(k)))
    throw Error("malformed_message");
  const social = e.social as Record<string, unknown> | null;
  if (!social || typeof social !== "object" || Array.isArray(social))
    throw Error("malformed_message");
  if (social.type === "rematch_offer") {
    // A finished table invites its players to a fresh room the sender created.
    if (Object.keys(social).some(k => !["type", "roomId"].includes(k)) ||
        typeof social.roomId !== "string" || !/^[0-9a-f]{32}$/.test(social.roomId))
      throw Error("malformed_message");
    return { type: "rematch_offer", roomId: social.roomId };
  }
  if (social.type === "table_gift") {
    if (Object.keys(social).some(k => !["type", "eventId", "toSeat", "itemKey"].includes(k)) ||
        typeof social.eventId !== "string" || !/^[0-9a-f]{8}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{4}-[0-9a-f]{12}$/i.test(social.eventId) ||
        social.eventId === "00000000-0000-0000-0000-000000000000" ||
        !Number.isInteger(social.toSeat) || Number(social.toSeat) < 0 || Number(social.toSeat) > 3 ||
        typeof social.itemKey !== "string" || !tableGiftKeys.has(social.itemKey)) throw Error("malformed_message");
    return { type: "table_gift", eventId: social.eventId.toLowerCase(), toSeat: social.toSeat as number, itemKey: social.itemKey };
  }
  if (
      Object.keys(social).some(k => !["type", "reactionId"].includes(k)) ||
      social.type !== "reaction" || !Number.isInteger(social.reactionId) ||
      Number(social.reactionId) < 0 || Number(social.reactionId) > 7)
    throw Error("malformed_message");
  return { type: "reaction", reactionId: social.reactionId as number };
}
const actionTypes = new Set([
  "join_match",
  "select_seat",
  "set_table_props",
  "set_ready",
  "start_match",
  "play_tile",
  "pass_turn",
  "start_next_round",
  "vote_extension",
  "leave_match",
]);
export function parseAction(value: unknown): Action {
  if (!value || typeof value !== "object" || Array.isArray(value))
    throw Error("malformed_message");
  const a = value as Record<string, unknown>;
  if (typeof a.type !== "string" || !actionTypes.has(a.type))
    throw Error("malformed_message");
  const keys: Record<string, string[]> = {
    join_match: [],
    select_seat: ["seat"],
    set_table_props: ["tableProps"],
    set_ready: ["ready"],
    start_match: ["target"],
    play_tile: ["tileId", "side"],
    pass_turn: [],
    start_next_round: [],
    vote_extension: ["vote"],
    leave_match: [],
  };
  if (
    Object.keys(a).some(
      (k) => k !== "type" && !keys[a.type as string].includes(k),
    )
  )
    throw Error("malformed_message");
  if (
    a.type === "select_seat" &&
    (!Number.isInteger(a.seat) || !([0, 1, 2, 3] as unknown[]).includes(a.seat))
  )
    throw Error("malformed_message");
  if (a.type === "set_ready" && typeof a.ready !== "boolean")
    throw Error("malformed_message");
  if (a.type === "set_table_props") {
    const props = a.tableProps;
    if (!props || typeof props !== "object" || Array.isArray(props) ||
      Object.keys(props).some(k => !["drink", "snack", "hookah"].includes(k)))
      throw Error("malformed_message");
  }
  if (
    a.type === "start_match" &&
    a.target !== undefined &&
    ![3, 5, 6].includes(a.target as number)
  )
    throw Error("malformed_message");
  if (
    a.type === "play_tile" &&
    (!validTile(a.tileId) || !["left", "right"].includes(a.side as string))
  )
    throw Error("malformed_message");
  if (a.type === "vote_extension" && typeof a.vote !== "boolean")
    throw Error("malformed_message");
  return a as Action;
}
export function parseEnvelope(value: unknown): {
  moveId: string;
  expectedVersion: number;
  action: Action;
} {
  if (!value || typeof value !== "object" || Array.isArray(value))
    throw Error("malformed_message");
  const e = value as Record<string, unknown>;
  if (
    Object.keys(e).some(
      (k) => !["v", "type", "moveId", "expectedVersion", "action"].includes(k),
    )
  )
    throw Error("malformed_message");
  if (
    e.v !== 1 ||
    e.type !== "action" ||
    typeof e.moveId !== "string" ||
    !/^[-\w]{8,80}$/.test(e.moveId) ||
    !Number.isSafeInteger(e.expectedVersion) ||
    Number(e.expectedVersion) < 0
  )
    throw Error("malformed_message");
  return {
    moveId: e.moveId,
    expectedVersion: e.expectedVersion as number,
    action: parseAction(e.action),
  };
}
export async function readLimited(
  request: Request,
  maxBytes = 4096,
): Promise<string> {
  const reader = request.body?.getReader();
  if (!reader) return "";
  const chunks: Uint8Array[] = [];
  let total = 0;
  while (true) {
    const { done, value } = await reader.read();
    if (done) break;
    total += value.byteLength;
    if (total > maxBytes) {
      await reader.cancel();
      throw Error("message_too_large");
    }
    chunks.push(value);
  }
  const all = new Uint8Array(total);
  let offset = 0;
  for (const chunk of chunks) {
    all.set(chunk, offset);
    offset += chunk.length;
  }
  try {
    return new TextDecoder("utf-8", { fatal: true }).decode(all);
  } catch {
    throw Error("malformed_message");
  }
}

/** Create has no client-selected authority fields. The optional mode selects the private two-player lobby. */
export async function validateCreateRequest(request: Request): Promise<"friends_vs_bots" | "chaos" | undefined> {
  const body = await readLimited(request);
  if (!body.trim()) return;
  let value: unknown;
  try {
    value = JSON.parse(body);
  } catch {
    throw Error("malformed_message");
  }
  if (
    !value ||
    typeof value !== "object" ||
    Array.isArray(value)
  ) throw Error("malformed_message");
  const keys = Object.keys(value);
  if (!keys.length) return;
  if (keys.length === 1 && keys[0] === "mode" && (value as { mode?: unknown }).mode === "friends_vs_bots")
    return "friends_vs_bots";
  if (keys.length === 1 && keys[0] === "mode" && (value as { mode?: unknown }).mode === "chaos")
    return "chaos";
  throw Error("malformed_message");
}
