import { serviceHeaders } from "../supabase/ServiceHeaders";
import { socialMatchId } from "../match/SocialRoster";
import { pilotActive, UUID, type PilotEnv } from "../pilot/policy";
import type { Match } from "../match/MatchEngine";

export type TournamentEnv = {
  SUPABASE_URL?: string;
  SUPABASE_SERVICE_ROLE_KEY?: string;
  TOURNAMENT_HOSTING?: string;
  TOURNAMENT_WORKER_HOST?: string;
  TOURNAMENT_TICK_FALLBACK?: string;
};
export type PendingTournament = {
  session_id: string;
  tournament_id: string;
  tournament_match_id: string;
  expected_player_count: 4;
  expires_at: string;
  players: { user_id: string; seat: number; team: number }[];
};
type ServerPlayer = {
  user_id: string;
  seat_index: number;
  team_index: number;
  tournament_team_id: string;
  assignment_status: string;
};
type Registration = {
  session: {
    id: string;
    status: string;
    expected_player_count: number;
    expires_at: string;
  };
  match: {
    id: string;
    game_session_id: string;
    match_instance_id: string;
    server_result_reference: string;
    team_a_id: string;
    team_b_id: string;
  };
  team_mode: string;
  players: ServerPlayer[];
};
export type TournamentHostState = {
  pending: PendingTournament;
  instance_id: string;
  startup_nonce: string;
  server_proof: string;
  host: string;
  claimed: boolean;
  registration?: Registration;
  admissions: Record<
    string,
    { admission_id: string; tokenHash: string; expiresAt: number }
  >;
  disconnecting: string[];
  nextAt: number;
  startupRetryUntil: number;
  done?: boolean;
};
type Storage = Pick<DurableObjectStorage, "get" | "put" | "setAlarm">;
export const TOURNAMENT_KEY = "tournament_host";
export const TOURNAMENT_HEARTBEAT = 30000;
// SQL's dedicated-server port check excludes 443. For G7 this value identifies
// the Worker transport; use https/wss on the normal TLS port, not UE UDP :8443.
export const WORKER_TRANSPORT_PORT = 8443;

export function tournamentEnabled(env: TournamentEnv & PilotEnv): boolean {
  return (
    pilotActive(env) &&
    env.TOURNAMENT_HOSTING === "on" &&
    !!env.SUPABASE_SERVICE_ROLE_KEY &&
    !!env.SUPABASE_URL &&
    /^[a-zA-Z0-9.-]{1,253}$/.test(env.TOURNAMENT_WORKER_HOST ?? "")
  );
}
export function pendingTournament(
  value: unknown,
  now = Date.now(),
): PendingTournament | null {
  const p = value as PendingTournament | null;
  if (
    !p ||
    !UUID.test(p.session_id) ||
    !UUID.test(p.tournament_id) ||
    !UUID.test(p.tournament_match_id) ||
    p.expected_player_count !== 4 ||
    !Number.isFinite(Date.parse(p.expires_at)) ||
    Date.parse(p.expires_at) <= now ||
    !Array.isArray(p.players) ||
    p.players.length !== 4 ||
    p.players.some(
      (x) =>
        !x ||
        !UUID.test(x.user_id) ||
        !Number.isInteger(x.seat) ||
        x.seat < 0 ||
        x.seat > 3 ||
        x.team !== x.seat % 2,
    ) ||
    new Set(p.players.map((x) => x.user_id)).size !== 4 ||
    new Set(p.players.map((x) => x.seat)).size !== 4
  )
    return null;
  return { ...p, players: [...p.players].sort((a, b) => a.seat - b.seat) };
}
export function tournamentObjectName(sessionId: string): string {
  return sessionId.replaceAll("-", "").toLowerCase();
}
async function rpc(
  env: TournamentEnv,
  name: string,
  body: unknown,
): Promise<any> {
  if (!env.SUPABASE_SERVICE_ROLE_KEY || !env.SUPABASE_URL)
    throw Error("tournament_unavailable");
  const endpoint = new URL(`/rest/v1/rpc/${name}`, env.SUPABASE_URL);
  if (endpoint.protocol !== "https:") throw Error("tournament_unavailable");
  // Never reflect an upstream response/error containing proof, keys or tokens.
  try {
    const r = await fetch(endpoint, {
      method: "POST",
      headers: serviceHeaders(env.SUPABASE_SERVICE_ROLE_KEY),
      body: JSON.stringify(body),
      signal: AbortSignal.timeout(5000),
      redirect: "manual",
    });
    if (!r.ok) throw Error();
    const result = await r.json();
    if (!result || typeof result !== "object") throw Error();
    return result;
  } catch {
    throw Error("tournament_unavailable");
  }
}
export function tournamentCommand(
  env: TournamentEnv,
  host: TournamentHostState,
  action: string,
  payload: unknown = {},
) {
  return rpc(env, "match_server_command", {
    session_id: host.pending.session_id,
    instance_id: host.instance_id,
    server_proof: host.server_proof,
    action,
    payload,
  });
}
export async function saveTournament(
  storage: Storage,
  host: TournamentHostState,
) {
  await storage.put(TOURNAMENT_KEY, host);
}
function validRegistration(
  host: TournamentHostState,
  r: Registration,
): boolean {
  return (
    !!r?.session &&
    r.session.id === host.pending.session_id &&
    r.session.expected_player_count === 4 &&
    r.team_mode === "team_2v2" &&
    r.match?.id === host.pending.tournament_match_id &&
    r.match.game_session_id === host.pending.session_id &&
    r.match.match_instance_id === host.instance_id &&
    UUID.test(r.match.server_result_reference) &&
    UUID.test(r.match.team_a_id) &&
    UUID.test(r.match.team_b_id) &&
    r.match.team_a_id !== r.match.team_b_id &&
    Array.isArray(r.players) &&
    r.players.length === 4 &&
    host.pending.players.every((p) =>
      r.players.some(
        (x) =>
          x.user_id === p.user_id &&
          x.seat_index === p.seat &&
          x.team_index === p.team &&
          x.tournament_team_id ===
            (p.team === 0 ? r.match.team_a_id : r.match.team_b_id),
      ),
    )
  );
}
export async function refreshTournament(
  storage: Storage,
  env: TournamentEnv,
  host: TournamentHostState,
) {
  if (!host.claimed) {
    const claim = await rpc(env, "claim_match_server", {
      session_id: host.pending.session_id,
      instance_id: host.instance_id,
      startup_nonce: host.startup_nonce,
      server_proof: host.server_proof,
    });
    if (
      claim.id !== host.pending.session_id ||
      claim.server_instance_id !== host.instance_id ||
      claim.expected_player_count !== 4 ||
      claim.build_version !== "dominonline-2" ||
      claim.protocol_version !== 2
    )
      throw Error("tournament_unavailable");
    host.claimed = true;
    await saveTournament(storage, host);
  }
  const registration = await tournamentCommand(env, host, "register", {
    startup_nonce: host.startup_nonce,
    build_version: "dominonline-2",
    protocol_version: 2,
    encryption: "aes-256-gcm",
    map: "/Game/Maps/CafeGameplay_V2",
    host: host.host,
    port: WORKER_TRANSPORT_PORT,
  });
  if (!validRegistration(host, registration))
    throw Error("tournament_roster_mismatch");
  host.registration = registration;
  await saveTournament(storage, host);
}
export async function bootstrapTournament(
  storage: Storage,
  env: TournamentEnv,
  pending: PendingTournament,
): Promise<TournamentHostState> {
  let host = await storage.get<TournamentHostState>(TOURNAMENT_KEY);
  if (host && JSON.stringify(host.pending) !== JSON.stringify(pending))
    throw Error("tournament_roster_mismatch");
  if (!host) {
    const proof = Array.from(crypto.getRandomValues(new Uint8Array(32)), (x) =>
      x.toString(16).padStart(2, "0"),
    ).join("");
    host = {
      pending,
      instance_id: crypto.randomUUID(),
      startup_nonce: crypto.randomUUID(),
      server_proof: proof,
      host: env.TOURNAMENT_WORKER_HOST!,
      claimed: false,
      admissions: {},
      disconnecting: [],
      startupRetryUntil: Math.min(
        Date.now() + 180000,
        Date.parse(pending.expires_at),
      ),
      nextAt: Date.now() + TOURNAMENT_HEARTBEAT,
    };
    // Both the credentials and retry alarm precede the first network call. A
    // successful claim is intentionally absent from the next pending query.
    await saveTournament(storage, host);
    await storage.setAlarm(host.nextAt);
  }
  await refreshTournament(storage, env, host);
  return host;
}
export async function tournamentScheduler(
  env: TournamentEnv & PilotEnv & { MATCHES: DurableObjectNamespace },
) {
  if (!tournamentEnabled(env)) return;
  if (env.TOURNAMENT_TICK_FALLBACK === "on") {
    // Həftəsonu Çay Kuboku first, so a cup that starts this minute is allocated by the same tick.
    try {
      await rpc(env, "weekly_cup_tick", {});
    } catch {
      console.error("WEEKLY_CUP_TICK_FAILED");
    }
    try {
      await rpc(env, "tournament_tick", {});
    } catch {
      console.error("TOURNAMENT_TICK_FAILED");
    }
  }
  const rows = await rpc(env, "list_pending_tournament_sessions", {
    p_limit: 20,
  });
  if (!Array.isArray(rows)) throw Error("tournament_unavailable");
  for (const row of rows.slice(0, 20)) {
    const pending = pendingTournament(row);
    if (!pending) {
      console.warn("TOURNAMENT_PENDING_SKIPPED", row?.expected_player_count);
      continue;
    }
    try {
      const r = await env.MATCHES.getByName(
        tournamentObjectName(pending.session_id),
      ).fetch("https://internal/tournament-bootstrap", {
        method: "POST",
        body: JSON.stringify(pending),
      });
      if (!r.ok)
        console.error("TOURNAMENT_BOOTSTRAP_RETRY", pending.session_id);
    } catch {
      console.error("TOURNAMENT_BOOTSTRAP_RETRY", pending.session_id);
    }
  }
}
const digest = async (value: string) =>
  Array.from(
    new Uint8Array(
      await crypto.subtle.digest("SHA-256", new TextEncoder().encode(value)),
    ),
    (x) => x.toString(16).padStart(2, "0"),
  ).join("");
export async function admitTournament(
  storage: Storage,
  env: TournamentEnv,
  host: TournamentHostState,
  user: string,
  input: { join_token?: unknown; encryption_token?: unknown },
  now: number,
) {
  const player = host.pending.players.find((p) => p.user_id === user);
  if (!player) throw Error("not_member");
  if (
    typeof input.join_token !== "string" ||
    !/^[0-9a-f]{64}$/.test(input.join_token) ||
    typeof input.encryption_token !== "string" ||
    !input.encryption_token.startsWith(`${host.pending.session_id}.`) ||
    !UUID.test(input.encryption_token.slice(37))
  )
    throw Error("tournament_join_denied");
  const tokenHash = await digest(input.join_token);
  // A disconnect may have committed remotely while its ACK was lost locally.
  // Drain that old intent before validate_join can create a newer admission.
  await flushTournamentDisconnects(storage, env, host);
  const prior = host.admissions[user];
  if (prior?.tokenHash === tokenHash && prior.expiresAt > now) return;
  // WSS uses TLS instead of UE packet encryption. Consume the SQL encryption
  // reference gate, discard its key, then bind the ticket to the verified JWT user.
  await tournamentCommand(env, host, "encryption_key", {
    encryption_token: input.encryption_token,
  });
  const admission = await tournamentCommand(env, host, "validate_join", {
    join_token: input.join_token,
    encryption_token: input.encryption_token,
    user_id: user,
    seat_index: player.seat,
    team_index: player.team,
    build_version: "dominonline-2",
    protocol_version: 2,
  });
  if (
    admission.session_id !== host.pending.session_id ||
    admission.user_id !== user ||
    admission.seat_index !== player.seat ||
    admission.team_index !== player.team ||
    !UUID.test(admission.admission_id) ||
    !Number.isFinite(Date.parse(admission.expires_at)) ||
    Date.parse(admission.expires_at) <= now
  )
    throw Error("tournament_join_denied");
  host.admissions[user] = {
    admission_id: admission.admission_id,
    tokenHash,
    expiresAt: Math.min(Date.parse(admission.expires_at), now + 30000),
  };
  await saveTournament(storage, host);
}
export async function connectTournament(
  storage: Storage,
  env: TournamentEnv,
  host: TournamentHostState,
  user: string,
  now: number,
) {
  const admission = host.admissions[user];
  if (!admission || admission.expiresAt <= now)
    throw Error("tournament_join_required");
  // Register is idempotent and also recovers a connected ACK lost after the
  // upstream transaction committed; the connected command itself isn't idempotent.
  await refreshTournament(storage, env, host);
  const player = host.registration!.players.find((p) => p.user_id === user)!;
  if (player.assignment_status !== "connected") {
    const r = await tournamentCommand(env, host, "connected", {
      admission_id: admission.admission_id,
    });
    if (!validRegistration(host, r)) throw Error("tournament_unavailable");
    host.registration = r;
    await saveTournament(storage, host);
  }
}
export async function disconnectTournament(
  storage: Storage,
  env: TournamentEnv,
  host: TournamentHostState,
  user: string,
) {
  // Persist intent before I/O. Replaying disconnected is safe in SQL.
  if (!host.disconnecting.includes(user)) host.disconnecting.push(user);
  delete host.admissions[user];
  await saveTournament(storage, host);
  await flushTournamentDisconnects(storage, env, host);
}
export async function flushTournamentDisconnects(
  storage: Storage,
  env: TournamentEnv,
  host: TournamentHostState,
) {
  for (const user of [...host.disconnecting]) {
    const r = await tournamentCommand(env, host, "disconnected", {
      user_id: user,
    });
    if (!validRegistration(host, r)) throw Error("tournament_unavailable");
    host.registration = r;
    host.disconnecting = host.disconnecting.filter((u) => u !== user);
    await saveTournament(storage, host);
  }
}
export async function heartbeatTournament(
  storage: Storage,
  env: TournamentEnv,
  host: TournamentHostState,
  m: Match,
) {
  const r = host.registration!;
  const count = r.players.filter(
    (p) => p.assignment_status === "connected",
  ).length;
  const state =
    ["playing", "round_completed", "extension_vote", "completed"].includes(
      m.status,
    ) && r.session.status !== "completed"
      ? "in_progress"
      : r.session.status;
  const confirmation = await tournamentCommand(env, host, "heartbeat", {
    connected_player_count: count,
    state,
  });
  if (!validRegistration(host, confirmation))
    throw Error("tournament_unavailable");
  host.registration = confirmation;
  host.nextAt = Date.now() + TOURNAMENT_HEARTBEAT;
  await saveTournament(storage, host);
}
export async function completeTournament(
  storage: Storage,
  env: TournamentEnv,
  host: TournamentHostState,
  m: Match,
): Promise<boolean> {
  if (host.done) return true;
  const r = host.registration!;
  if (
    m.status !== "completed" ||
    (m.winner !== 0 && m.winner !== 1) ||
    socialMatchId(m.id) !== host.pending.session_id
  )
    throw Error("tournament_result_invalid");
  const receipt = await tournamentCommand(env, host, "result", {
    tournament_match_id: host.pending.tournament_match_id,
    authoritative_game_session_id: host.pending.session_id,
    match_instance_id: host.instance_id,
    server_result_reference: r.match.server_result_reference,
    winner_participant_id: null,
    winner_team_id: m.winner === 0 ? r.match.team_a_id : r.match.team_b_id,
    result_reason: "normal",
    result_metadata: {
      transport: "cloudflare_wss",
      finalization_id: m.finalizationId,
      final_set_scores: m.setScores,
      match_wins: m.matchWins,
    },
  });
  if (
    receipt.accepted !== true ||
    receipt.conflict === true ||
    receipt.match_id !== host.pending.tournament_match_id ||
    receipt.game_session_id !== host.pending.session_id ||
    receipt.server_result_reference !== r.match.server_result_reference
  )
    return false;
  const ack = await tournamentCommand(env, host, "completion_ack");
  if (
    ack.session_completed !== true ||
    ack.session_id !== host.pending.session_id
  )
    return false;
  host.done = true;
  await saveTournament(storage, host);
  return true;
}
