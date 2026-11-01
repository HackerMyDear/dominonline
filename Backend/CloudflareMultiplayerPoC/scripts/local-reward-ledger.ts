// Local-only durable receipt proof. No network endpoint and no Supabase credentials.
// A future trusted service must supply attested Worker-owned finalizations. A listen
// host is not that authority. This tool never updates the game's profile/balance.
import { DatabaseSync } from "node:sqlite";
import {
  awardFor,
  verifyAuthorityResult,
  type Attestation,
} from "../src/results/TrustedResult";
export class LocalRewardLedger {
  private db: DatabaseSync;
  constructor(
    path: string,
    private key: Uint8Array,
  ) {
    this.db = new DatabaseSync(path);
    this.db.exec(
      "PRAGMA busy_timeout=5000; CREATE TABLE IF NOT EXISTS results(match TEXT PRIMARY KEY, canonical TEXT NOT NULL); CREATE TABLE IF NOT EXISTS rewards(match TEXT NOT NULL,user TEXT NOT NULL,xp INTEGER NOT NULL,coins INTEGER NOT NULL,PRIMARY KEY(match,user));",
    );
  }
  async record(a: Attestation, failAfterFirst = false): Promise<boolean> {
    const canonical = await verifyAuthorityResult(a, this.key),
      p = a.payload;
    this.db.exec("BEGIN IMMEDIATE");
    try {
      const old = this.db
        .prepare("SELECT canonical FROM results WHERE match=?")
        .get(p.matchId);
      if (old) {
        if (old.canonical !== canonical) throw Error("conflicting_result");
        this.db.exec("COMMIT");
        return false;
      }
      this.db
        .prepare("INSERT INTO results VALUES(?,?)")
        .run(p.matchId, canonical);
      for (const [i, player] of p.players.entries()) {
        const award = awardFor(p, player.userId);
        this.db
          .prepare("INSERT INTO rewards VALUES(?,?,?,?)")
          .run(p.matchId, player.userId, award.xp, award.coins);
        if (i === 0 && failAfterFirst)
          throw Error("local_persistence_interruption");
      }
      this.db.exec("COMMIT");
      return true;
    } catch (error) {
      this.db.exec("ROLLBACK");
      throw error;
    }
  }
  ownReceipt(match: string, session: { user: string; expires: number }) {
    if (!Number.isFinite(session.expires) || session.expires <= Date.now())
      throw Error("auth_expired");
    const row = this.db
      .prepare("SELECT match,xp,coins FROM rewards WHERE match=? AND user=?")
      .get(match, session.user);
    if (!row) throw Error("receipt_unavailable");
    return row;
  }
  get count() {
    return this.db.prepare("SELECT COUNT(*) AS n FROM rewards").get()!.n;
  }
  /** Local profile projection derived from the atomic receipt ledger; never a provider profile. */
  ownLocalProfile(session: {user:string;expires:number}) {
    if(!Number.isFinite(session.expires)||session.expires<=Date.now())throw Error("auth_expired");
    return this.db.prepare("SELECT COALESCE(SUM(xp),0) AS xp,COALESCE(SUM(coins),0) AS coins FROM rewards WHERE user=?").get(session.user)!;
  }
  close() {
    this.db.close();
  }
}
