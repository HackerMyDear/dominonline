export type Side = "left" | "right";
export type TileId = number; // canonical id: smaller pip * 7 + larger pip
export const tile = (a: number, b: number): TileId =>
  Math.min(a, b) * 7 + Math.max(a, b);
export const pips = (id: TileId): [number, number] => [
  Math.floor(id / 7),
  id % 7,
];
export const deck = (): TileId[] => {
  const d: number[] = [];
  for (let a = 0; a <= 6; a++) for (let b = a; b <= 6; b++) d.push(tile(a, b));
  return d;
};
export const validTile = (id: unknown): id is TileId =>
  Number.isInteger(id) &&
  typeof id === "number" &&
  id >= 0 &&
  id < 49 &&
  Math.floor(id / 7) <= id % 7 &&
  id % 7 <= 6;
export const scoreHand = (hand: TileId[]): number =>
  hand.length === 1 && hand[0] === tile(0, 0)
    ? 10
    : hand.reduce((n, id) => {
        const [a, b] = pips(id);
        return n + a + b;
      }, 0);
export const team = (seat: number): 0 | 1 => (seat % 2) as 0 | 1;
export function redeal(hand: TileId[]): boolean {
  if (
    hand.filter((id) => {
      const [a, b] = pips(id);
      return a === b;
    }).length >= 5
  )
    return true;
  for (let p = 0; p <= 6; p++) {
    const n = hand.filter((id) => pips(id).includes(p)).length;
    if (n >= 6 || (n === 5 && !hand.includes(tile(p, p)))) return true;
  }
  return false;
}
export function shuffle(
  source: TileId[],
  random: (max: number) => number,
): TileId[] {
  const d = [...source];
  for (let i = d.length - 1; i > 0; i--) {
    const j = random(i + 1);
    if (!Number.isInteger(j) || j < 0 || j > i) throw Error("invalid_random");
    [d[i], d[j]] = [d[j], d[i]];
  }
  return d;
}
export function secureRandom(max: number): number {
  const range = 0x100000000,
    limit = Math.floor(range / max) * max;
  const u = new Uint32Array(1);
  do {
    crypto.getRandomValues(u);
  } while (u[0] >= limit);
  return u[0] % max;
}
export function deal(
  random: (max: number) => number = secureRandom,
): TileId[][] {
  for (let attempt = 0; attempt < 100; attempt++) {
    const d = shuffle(deck(), random);
    const hands = [0, 1, 2, 3].map((s) => d.slice(s * 7, s * 7 + 7));
    if (!hands.some(redeal)) return hands;
  }
  throw Error("redeal_limit");
}
export type BoardTile = {
  id: TileId;
  left: number;
  right: number;
  side: Side;
  sequence: number;
};
export function ends(board: BoardTile[]): [number, number] | null {
  return board.length ? [board[0].left, board[board.length - 1].right] : null;
}
export function canPlace(board: BoardTile[], id: TileId, side: Side): boolean {
  if (!validTile(id)) return false;
  if (!board.length) return true;
  const [a, b] = pips(id),
    e = ends(board)!;
  return a === e[side === "left" ? 0 : 1] || b === e[side === "left" ? 0 : 1];
}
export function place(
  board: BoardTile[],
  id: TileId,
  side: Side,
  sequence: number,
): BoardTile[] {
  if (!canPlace(board, id, side)) throw Error("illegal_placement");
  const [a, b] = pips(id);
  if (!board.length) return [{ id, left: a, right: b, side, sequence }];
  const e = ends(board)!;
  if (side === "left") {
    const x = a === e[0] ? { left: b, right: a } : { left: a, right: b };
    return [{ id, ...x, side, sequence }, ...board];
  }
  const x = a === e[1] ? { left: a, right: b } : { left: b, right: a };
  return [...board, { id, ...x, side, sequence }];
}
export const hasMove = (board: BoardTile[], hand: TileId[]) =>
  hand.some(
    (id) => canPlace(board, id, "left") || canPlace(board, id, "right"),
  );
export function wouldLock(
  board: BoardTile[],
  hands: TileId[][],
  seat: number,
  id: TileId,
  side: Side,
): boolean {
  const next = place(board, id, side, board.length),
    copy = hands.map((h) => [...h]);
  copy[seat].splice(copy[seat].indexOf(id), 1);
  // Playing the last tile ends the hand as a normal win, never a lock.
  if (copy[seat].length === 0) return false;
  return !copy.some((h) => hasMove(next, h));
}
export function allowedByTieGate(
  board: BoardTile[],
  hands: TileId[][],
  seat: number,
  id: TileId,
  side: Side,
  carry: number,
): boolean {
  if (!carry || !wouldLock(board, hands, seat, id, side)) return true;
  return !hands[seat].some((other) =>
    (["left", "right"] as Side[]).some(
      (s) =>
        canPlace(board, other, s) && !wouldLock(board, hands, seat, other, s),
    ),
  );
}
