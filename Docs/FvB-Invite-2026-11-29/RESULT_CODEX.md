# FvB invite UI result

Implemented the UI work in `CODEX_TASK_UI.md`. No commit was made and UnrealBuildTool was not run.

Changed files:

- `Source/Dominonline/DominoMainMenuWidget.cpp` / `.h`: shared FvB panel now renders up to six accepted friends, online first with an `onlayn` chip. Each `Oyna` action carries the friend user ID, starts the existing create flow, then queues the invite if that flow started. Added the empty state and friends-sheet action, secondary `Otaq aç`, guest sign-in hint, and signed-in `Kodla qoşul` toggle. Refreshes friends on panel opening, updates on social/account changes, and disables create/join/play during connection; failure and cancellation restore actions. Removes the social delegate on destruction.
- `Source/Dominonline/DominoSeatLobbyWidget.cpp`: available signed-in FvB hosts open the friends sheet from `Dostu dəvət et`; guest hosts retain copy-invitation behavior. Updated the FvB waiting hint. Preserved pre-existing lobby changes.
- `Source/Dominonline/DominoPrototypeHUDWidget.h`: added only the lobby invite handler declaration.
- `Source/Dominonline/DominonlineSocialWidget.cpp`: FvB-specific inviter caption and Azerbaijani disabled-invite tooltip; existing banner and join widget names retained.
- `Source/Dominonline/DominoSocialWidgetTest.cpp`: added banner construction, FvB/ordinary caption switching and expiry coverage; updated disabled-invite tooltip coverage.
- `Source/Dominonline/DominoFvbInviteUiTest.cpp` (new): builds the real shared panel with mocked availability/friend snapshots. Covers accepted-only filtering, online-first ordering before the six-row cutoff, user-ID payload, collapsed/toggled code fallback, empty state, guest code controls/hint, and connection disable/re-enable behavior.

`DominoCafeMenu.cpp` required no edit: both menu layouts already call the shared `BuildFriendsVsBotsControls` implementation. No backend, account, social subsystem/types, dependency, or build configuration files were edited by this task.

Validation:

- Scoped `git diff --check` passed.
- Scanned added `TEXT("...")` strings, including the new test file, for question-mark corruption: none found. Azerbaijani letters remain intact.
- Reviewed the UI API calls, delegate add/remove lifecycle, preserved widget names and shared café integration.
- Unreal compilation, automation tests, and visual/runtime checks were not run. Per the task, Claude must build and run `Dominonline.Social` (including the new `FriendsVsBots` tests) and the existing widget tests. The mock snapshot tests do not exercise real HTTP/push delivery or the room-creation-to-invite integration.

Open questions: none about the requested UI behavior. Build/test execution and a two-account end-to-end invite/push check remain for Claude.
