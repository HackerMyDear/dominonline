import { finalResult, type Match } from "../match/MatchEngine";

// Isolated test adapter. Production rewards require a trusted Supabase RPC.
export class MockFinalizer {
  private completed = new Map<
    string,
    NonNullable<ReturnType<typeof finalResult>>
  >();
  finalize(match: Match): boolean {
    const result = finalResult(match);
    if (!result) throw Error("match_not_complete");
    if (this.completed.has(result.finalizationId!)) return false;
    this.completed.set(result.finalizationId!, result);
    return true;
  }
  get(id: string) {
    return this.completed.get(id);
  }
  get count() {
    return this.completed.size;
  }
}
