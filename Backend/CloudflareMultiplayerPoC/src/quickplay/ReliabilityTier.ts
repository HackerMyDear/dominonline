// "Ədalətli stol": quick play prefers reliable players without starving anyone.
export type ReliabilityTier = "good" | "normal" | "low";
type Tiered = { tier?: ReliabilityTier; joinedAt: number };
/** A "low" reliability ticket only meets other "low" tickets during its first seconds of waiting. */
export const LOW_TIER_SEPARATION = 10_000;
export const tierOf = (t: Tiered): ReliabilityTier => t.tier ?? "normal";
/** Reliable players are kept apart from frequent leavers while the leaver is still fresh in the queue. */
export const tiersCompatible = (a: Tiered, b: Tiered, now: number) =>
  (tierOf(a) === "low") === (tierOf(b) === "low") ||
  now - (tierOf(a) === "low" ? a : b).joinedAt >= LOW_TIER_SEPARATION;
