// Local-only real Durable Object alarm smoke test (about 17 seconds).
export {};
const base = "http://127.0.0.1:8787",
  users = [1, 2, 3, 4].map(
    (i) =>
      `00000000-0000-4000-8000-${(900 + i).toString(16).padStart(12, "0")}`,
  );
async function call(
  path: string,
  user: string,
  method = "GET",
  body?: unknown,
) {
  const r = await fetch(base + path, {
    method,
    headers: { "x-test-user": user, "content-type": "application/json" },
    body: body ? JSON.stringify(body) : undefined,
  });
  const j = (await r.json()) as any;
  if (!r.ok) throw Error(JSON.stringify(j));
  return j;
}
const c = await call("/matches", users[0], "POST");
let v = 0;
const act = async (user: string, action: Record<string, unknown>) => {
  const r = await call(`/matches/${c.matchId}/action`, user, "POST", {
    v: 1,
    type: "action",
    moveId: crypto.randomUUID(),
    expectedVersion: v,
    action,
  });
  v = r.stateVersion;
};
for (let seat = 0; seat < 4; seat++) {
  if (seat) await act(users[seat], { type: "join_match" });
  await act(users[seat], { type: "select_seat", seat });
  await act(users[seat], { type: "set_ready", ready: true });
}
await act(users[0], { type: "start_match", target: 3 });
const before = await call(`/matches/${c.matchId}/snapshot`, users[0]);
await new Promise((resolve) => setTimeout(resolve, 17000));
const after = await call(`/matches/${c.matchId}/snapshot`, users[0]);
if (
  after.stateVersion !== before.stateVersion + 1 ||
  after.payload.public.board.length !== 1
)
  throw Error(
    `alarm failed: ${JSON.stringify({ before: before.stateVersion, after: after.stateVersion, board: after.payload.public.board.length })}`,
  );
console.log(
  JSON.stringify({
    kind: "local_alarm",
    before: before.stateVersion,
    after: after.stateVersion,
    boardTiles: after.payload.public.board.length,
    passed: true,
  }),
);
