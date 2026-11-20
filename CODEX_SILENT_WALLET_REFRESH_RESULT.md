# Silent wallet refresh

Confirmed coin transactions now refresh the authoritative profile in the background. The account stays Ready with its previous balance until the profile, role, and progression all validate. A second refresh request queues one follow-up. Token renewal also runs in the background and persists rotated credentials. Network failures preserve the displayed balance, and failed token renewal retries with backoff. An expired access token and a rejected refresh credential return the player to the sign-in flow.

## Files

- `DominonlineAccountSubsystem.h/.cpp` adds the silent refresh API and `OnProfileRefreshed`. Sign-in, saved-session restore, and explicit retry retain their normal loading flow.
- `DominonlineAdsSubsystem.cpp`, `DominonlineDailySubsystem.cpp`, `DominonlineGiftSubsystem.cpp`, `DominonlineInventorySubsystem.cpp`, `DominonlineRewardSubsystem.cpp`, `DominonlineSocialGifts.cpp`, `DominonlineTournamentSubsystem.h/.cpp`, and `DominonlineTournamentOperationsSubsystem.h/.cpp` switch post-transaction refreshes to the silent path. Gift history, inventory, and tournament listeners use the profile event.
- `DominoMainMenuWidget.h/.cpp` refreshes the open Daily and Free Coins controls on the profile event. `DominoClubMenu.cpp` removes the ad-only visibility workaround.
- `DominonlineAccountWidget.h/.cpp` and `DominonlineInventoryWidget.cpp` update the displayed balance on the profile event. `DominoPlayerController.h` gives the automation fixture access to bind the real menu camera rig.

## Automation coverage

- `DominoAdsWidgetTest.cpp` updates `Dominonline.Ads.UI.Daily` to expect Ready and one profile request after a grant.
- `DominoAdsWidgetTest.cpp` adds `Dominonline.Account.UI.WalletRefreshKeepsMenuOpen`. It exercises a real Daily claim and rewarded-ad grant with fake server replies, checks that each leaves the Daily panel open and the camera intro skipped, and verifies the balance after each wallet response.
- `DominonlineAccountTest.cpp` adds `Dominonline.Account.Unit.SilentProfileRefreshCoalesces` for one initial request, one queued follow-up, and publication only after the full profile snapshot validates.
- `DominonlineAccountTest.cpp` adds `Dominonline.Account.Unit.SilentProfileRefreshFailureAndRenewal` for network failures, token rotation, retry, and ignoring a late profile response after logout.

`git diff --check` passed. Unreal build and automation execution remain for Claude. No commit was created.
