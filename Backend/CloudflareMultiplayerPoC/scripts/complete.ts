// Four deterministic fixture identities complete a real local Durable Object match.
import { canPlace, type Side } from "../src/match/DominoRules";
const base = process.env.LOCAL_MATCH_URL ?? "http://127.0.0.1:8787";
if (!["127.0.0.1", "localhost", "[::1]"].includes(new URL(base).hostname))
  throw Error("loopback only");
const users = [1, 2, 3, 4].map(
  (i) => `00000000-0000-4000-8000-${i.toString(16).padStart(12, "0")}`,
);
async function api(path: string, user: string, method = "GET", body?: unknown) {
  const r = await fetch(base + path, {
    method,
    headers: { "x-test-user": user, "content-type": "application/json" },
    body: body ? JSON.stringify(body) : undefined,
  });
  return { status: r.status, data: (await r.json()) as any };
}
const created = await api("/matches", users[0], "POST");
if (created.status !== 200) throw Error(JSON.stringify(created));
const id = created.data.matchId;
let version = 0,
  actions = 0,
  rounds = 0,
  rejected = 0;
async function act(user: string, action: Record<string, unknown>) {
  const r = await api(`/matches/${id}/action`, user, "POST", {
    v: 1,
    type: "action",
    moveId: crypto.randomUUID(),
    expectedVersion: version,
    action,
  });
  if (r.status === 200) {
    version = r.data.stateVersion;
    actions++;
  }
  return r;
}
for (let seat = 0; seat < 4; seat++) {
  if (seat) {
    const r = await act(users[seat], { type: "join_match" });
    if (r.status !== 200) throw Error(JSON.stringify(r));
  }
  for (const action of [
    { type: "select_seat", seat },
    { type: "set_ready", ready: true },
  ]) {
    const r = await act(users[seat], action);
    if (r.status !== 200) throw Error(JSON.stringify(r));
  }
}
const start = await act(users[0], { type: "start_match", target: 3 });
if (start.status !== 200) throw Error(JSON.stringify(start));
for (let step = 0; step < 3000; step++) {
  const sr = await api(`/matches/${id}/snapshot`, users[0]);
  if (sr.status !== 200) throw Error(JSON.stringify(sr));
  const pub = sr.data.payload.public;
  version = pub.version;
  rounds = Math.max(rounds, pub.round);
  if (pub.status === "completed") {
    console.log(
      JSON.stringify({
        kind: "local_full_match",
        matchId: id,
        actions,
        rounds,
        rejected,
        matchWins: pub.matchWins,
        winner: pub.winner,
        finalizationId: `${id}:final:v1`,
      }),
    );
    process.exit(0);
  }
  if (pub.status === "round_completed") {
    for (let seat = 0; seat < 4; seat++) {
      if (pub.continued?.[seat]) continue;
      const r = await act(users[seat], { type: "start_next_round" });
      if (
        r.status !== 200 &&
        r.data.error !== "stale_version" &&
        r.data.error !== "invalid_phase"
      )
        throw Error(JSON.stringify(r));
    }
    continue;
  }
  if (pub.status === "extension_vote") {
    for (let seat = 0; seat < 4; seat++) {
      const r = await act(users[seat], { type: "vote_extension", vote: true });
      if (r.status !== 200 && r.data.error !== "invalid_phase")
        throw Error(JSON.stringify(r));
      if (r.data.error === "invalid_phase") break;
    }
    continue;
  }
  if (pub.status !== "playing") throw Error(`unexpected phase ${pub.status}`);
  const seat = pub.turn;
  const own = await api(`/matches/${id}/snapshot`, users[seat]);
  version = own.data.stateVersion;
  const hand: number[] = own.data.payload.hand;
  const candidates: { tileId: number; side: Side }[] = [];
  for (const tileId of hand)
    for (const side of ["left", "right"] as Side[])
      if (
        canPlace(pub.board, tileId, side) &&
        (!pub.opening ||
          pub.requiredDouble === null ||
          tileId === pub.requiredDouble * 7 + pub.requiredDouble)
      )
        candidates.push({ tileId, side });
  if (!candidates.length) {
    const r = await act(users[seat], { type: "pass_turn" });
    if (r.status !== 200 && r.data.error !== "stale_version")
      throw Error(JSON.stringify(r));
    continue;
  }
  let accepted = false;
  for (const c of candidates) {
    const r = await act(users[seat], { type: "play_tile", ...c });
    if (r.status === 200) {
      accepted = true;
      break;
    }
    if (r.data.error === "tie_lock_forbidden") {
      rejected++;
      continue;
    }
    if (r.data.error === "stale_version") {
      accepted = true;
      break;
    }
    throw Error(JSON.stringify(r));
  }
  if (!accepted) throw Error("all legal moves rejected");
}
throw Error("step limit reached");
