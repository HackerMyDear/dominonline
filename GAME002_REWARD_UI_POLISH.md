# GAME-002 Reward UI Polish

## Implementation

- Reuses the actual GAME-001 `UDominonlineRewardWidget` and `UDominonlineRewardSubsystem`.
- Adds separate XP and Coin cards for server-provided pending/claimed values and for the explicitly marked visual preview.
- Keeps the existing reward request/claim/retry behavior and level-up animation. Preview XP progression now computes the current-level threshold and remainder from the fixture's before/after level ranges rather than assuming every level spans 100 XP.
- Uses the shared safe-zone layout; portrait result content scrolls in a taller card.
- Preview continues to hide claim, ad, retry and back/gameplay actions. It cannot replay or return to the menu, and it makes no profile, SaveGame or HTTP request.
- The normal hand-summary widget remains the source for authoritative hand outcomes. GAME-001 reward responses do not contain the match score or winner label, so the production reward surface does not invent them.

## Validation

Existing no-mutation preview automation remains in place. The rendered reward test was extended to assert separate server receipt cards. Test execution and screenshot status are listed in [GAME002_TEST_RESULTS.md](GAME002_TEST_RESULTS.md) and [GAME002_RENDERED_VALIDATION.md](GAME002_RENDERED_VALIDATION.md).
