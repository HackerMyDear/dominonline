import { finalResult, type Match } from "../match/MatchEngine";

export type TrustedResult = NonNullable<ReturnType<typeof finalResult>>;
export type Attestation = { payload: TrustedResult; signature: string };
const bytes = (value: string) => new TextEncoder().encode(value);
function canonical(p: TrustedResult): string {
  if (
    !p ||
    !/^[0-9a-f]{32}$/.test(p.matchId) ||
    p.finalizationId !== `${p.matchId}:final:v1` ||
    ![0, 1].includes(p.winner!) ||
    p.loser !== 1 - p.winner! ||
    !Number.isSafeInteger(p.completedAt) ||
    p.completedAt! <= 0 ||
    p.players.length !== 4 ||
    new Set(p.players.map((x) => x.userId)).size !== 4 ||
    p.players.some(
      (x) =>
        !/^[0-9a-f-]{36}$/i.test(x.userId) ||
        x.seat === null ||
        x.seat < 0 ||
        x.seat > 3 ||
        x.team !== x.seat % 2,
    ) ||
    new Set(p.players.map((x) => x.seat)).size !== 4 ||
    [p.finalSetScores, p.matchWins].some(
      (x) => x.length !== 2 || x.some((v) => !Number.isSafeInteger(v) || v < 0),
    ) ||
    p.matchWins[p.winner!] <= p.matchWins[p.loser]
  )
    throw Error("invalid_authoritative_result");
  return JSON.stringify({
    schema: 1,
    matchId: p.matchId,
    finalizationId: p.finalizationId,
    players: [...p.players]
      .sort((a, b) => a.seat! - b.seat!)
      .map((x) => ({ userId: x.userId, seat: x.seat, team: x.team })),
    finalSetScores: p.finalSetScores,
    matchWins: p.matchWins,
    winner: p.winner,
    loser: p.loser,
    completedAt: p.completedAt,
  });
}
async function hmac(secret: Uint8Array) {
  if (secret.byteLength !== 32) throw Error("invalid_authority_key");
  return crypto.subtle.importKey(
    "raw",
    secret as BufferSource,
    { name: "HMAC", hash: "SHA-256" },
    false,
    ["sign", "verify"],
  );
}
/** Internal authority seam only: never accept a client's Match or expose this signer over HTTP. */
export async function attestAuthorityMatch(
  match: Match,
  secret: Uint8Array,
): Promise<Attestation> {
  const payload = finalResult(match);
  if (!payload) throw Error("match_not_complete");
  return attestAuthorityFinalization(payload, secret);
}
/** Trusted outbox consumers only. A client GET /result response is not a trust source. */
export async function attestAuthorityFinalization(payload: TrustedResult, secret: Uint8Array): Promise<Attestation> {
  const signature = await crypto.subtle.sign(
    "HMAC",
    await hmac(secret),
    bytes(canonical(payload)),
  );
  return {
    payload: structuredClone(payload),
    signature: Array.from(new Uint8Array(signature), (x) =>
      x.toString(16).padStart(2, "0"),
    ).join(""),
  };
}
export async function verifyAuthorityResult(
  a: Attestation,
  secret: Uint8Array,
): Promise<string> {
  const text = canonical(a.payload);
  if (
    !/^[0-9a-f]{64}$/.test(a.signature) ||
    !(await crypto.subtle.verify(
      "HMAC",
      await hmac(secret),
      Uint8Array.from(a.signature.match(/../g)!, (x) => parseInt(x, 16)),
      bytes(text),
    ))
  )
    throw Error("forged_result");
  return text;
}
// Existing SQL policy seeds: winning completion 15 XP, other completion 10 XP;
// online coins are disabled. This is an isolated policy-v1 foundation, not live config.
export function awardFor(p: TrustedResult, user: string) {
  const member = p.players.find((x) => x.userId === user);
  if (!member) throw Error("not_participant");
  return { policy: 1, xp: member.team === p.winner ? 15 : 10, coins: 0 };
}
export function levelForXp(xp: number, thresholds: readonly number[]): number {
  if (
    !Number.isSafeInteger(xp) ||
    xp < 0 ||
    thresholds[0] !== 0 ||
    thresholds.some(
      (n, i) =>
        !Number.isSafeInteger(n) || n < 0 || (i > 0 && n <= thresholds[i - 1]),
    )
  )
    throw Error("invalid_progression");
  return thresholds.filter((n) => n <= xp).length;
}
