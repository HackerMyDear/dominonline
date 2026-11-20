# Codex task: menu "freezes and reloads" after collecting coins (2026-11-19)

Owner report (Azerbaijani): "When I collect coins from Daily or from ads, the menu seems to freeze and reload from the start."
Do NOT build or run Unreal; Claude builds and tests. Do not commit. Another change (coach bubble in DominoCafeHUD.cpp,
DominoGame002BVisualTest.cpp, DominoOnboarding.cpp, DominoPrototypeHUDWidget.*, DominoTextCatalog.inl) is uncommitted
in the tree: leave it alone.

## Cause
After any server-confirmed coin change, subsystems call `UDominonlineAccountSubsystem::FetchOwnProfile()`:
Daily claim (`DominonlineDailySubsystem.cpp:200`), rewarded ad grant (`DominonlineAdsSubsystem.cpp:432`), gifts,
inventory purchases, rewards, social gifts, tournaments. `BeginProfileFetch()` calls `ClearBackendPresentation()` and
`SetState(LoadingProfile)` (then role fetch → Ready). The main menu's `HandleAccountState` (`DominoMainMenuWidget.cpp:163`)
then collapses `MainMenuSurface`, the account widget shows "Profil yüklənir…", and on Ready `!bWasVisible` replays
`StartMenuIntro()` — the visible "freeze + reload". `IsDailyAdProfileRefreshing()` (`DominoClubMenu.cpp:277`) only
papers over the case Daily panel + ad Granted.

## Fix
1. Add a silent wallet/profile refresh to the account subsystem, e.g. `RefreshOwnProfileSilently()`:
   - Only when already `Ready` with a session; otherwise fall back to `FetchOwnProfile()`.
   - Keeps auth state `Ready` throughout; does NOT call `ClearBackendPresentation()`; keeps the old profile until the
     new one parses; on success replaces profile/progression (and role if that is part of it) and broadcasts a
     profile-updated event (add a delegate such as `OnProfileRefreshed` if none exists; the existing profile/coins UI
     must update — find what currently re-reads coins on state change and make it also listen to this).
   - On a needed token refresh, refresh the session silently too (or fall back to the normal path only if the token
     actually expired and the silent refresh fails). Network failure: keep Ready + old balance, no error screen.
   - Coalesce concurrent calls (one in flight; a second request sets a "refresh again" flag).
2. Switch all post-transaction callers listed above to the silent refresh. Keep `FetchOwnProfile()` for sign-in /
   explicit retry / app start (`DominonlineAccountSubsystem.cpp:560`).
3. Remove the now-unneeded `IsDailyAdProfileRefreshing()` special case if nothing else needs it (or reduce it to
   the silent-refresh flag) and make sure the Daily and Free-coins panels refresh on the new event
   (`HandleAccountState` currently refreshes Daily/Ads on Ready when the DAILY panel is open).
4. Tests: update `DominoAdsWidgetTest.cpp:241` ("Grant refetches the profile" expects LoadingProfile) and any Daily /
   Account tests to the new behaviour; add a test that after a Daily claim and after an ad grant the auth state stays
   `Ready`, `MainMenuSurface` stays visible, the menu intro is not restarted, and the coin label shows the new balance
   once the fake profile response arrives. Also a test that two quick refreshes send one request then one follow-up.

## Done when
Changes made, tests updated/added, summary in CODEX_SILENT_WALLET_REFRESH_RESULT.md (files, test names).
