**Dominonline player gifting and shop foundation — 2026-10-09 (Asia/Baku)**

Implemented against checkpoint `d3232d395dd8cabc99edfa0a95f5a72a51c58da1`, Supabase project `cgrwidizrbruqaturueb`, pinned CLI 2.120.0 and Unreal Engine 5.8.3. No Git commit or staging was performed.

1. Migration `20261008200803_gifting_shop_foundation.sql` was created through the CLI, rehearsed inside a rollback transaction, dry-run checked and applied remotely. The filename reflects the CLI's UTC clock. All four previous migrations remain unchanged.
2. `public.gift_transactions` has UUID identity, Auth sender/recipient foreign keys, item foreign key, original recipient username/item key, nonnegative Coin cost and historical balance, ledger/inventory references, request UUID, plain optional message, timestamps and reserved pending/completed/rejected/refunded statuses. This implementation creates completed gifts only. Clients cannot insert, update or delete audit rows. Auth account deletion cascades relevant gift audit; durable audit after account deletion would require a separate retention design.
3. `lookup_gift_recipient(exact_username)` performs one exact case-insensitive username match and returns only UUID, username, display name and level. No prefix/wildcard search, email, metadata, inventory or session data is returned. At most ten successful lookups per user per minute, including empty results, are allowed.
4. `gift_cosmetic(recipient_username, cosmetic_key, gift_reference, gift_message)` derives sender from `auth.uid()`. The narrow public invoker wrappers call private definers with explicit authentication/ownership checks and an empty search path. Both profile rows lock in UUID order, preventing mutual gift lock inversion. Existing `apply_coins` and service-only `grant_cosmetic` perform debit and recipient grant inside the same transaction. Successful new sends are bounded to five per sender per minute; this is an abuse foundation, not distributed anti-bot moderation.
5. Sender level must meet the catalog requirement. Gold Name currently requires Level 5 and costs 1000 Coins. Existing Level/XP definitions and reward values are unchanged.
6. Recipient may receive below the required level. A Level 1 recipient received Gold; existing equip validation denied using it until Level 5. Receiving never changes recipient XP, Level or Coins.
7. Unique `(sender_user_id, request_id)` plus profile locks prevents double charges/grants. Identical retries return the original completed receipt, even after catalog price/level/giftability changes. Reusing a UUID with another recipient, item or message is rejected. Unreal persists the confirmed request before HTTP and reloads it after restart; Retry uses the original UUID. Unknown/network/5xx outcomes retain the intent. A corrupted intent blocks new gifting instead of inventing a fresh payment UUID.
8. Live HTTP A started with 3000 Coins and finished gifting with 2000: one `purchase` ledger debit of exactly -1000. Historical receipt balances never overwrite the fresh Unreal profile.
9. B gained exactly one Gold inventory ownership with `acquisition_source='gift'`; A's existing ownership is never transferred or removed. Transactional tests also gave A its own Gold first and verified that original row remained unchanged after gifting.
10. Self gifting rejected in SQL, live HTTP and the Unreal selected-recipient guard.
11. Already-owned non-stackable recipient rejected, without another debit or grant.
12. Non-giftable, inactive, admin-only and default tournament-exclusive items rejected. Tournament Coin override must be explicitly present in the catalog before Buy/Gift appears.
13. Insufficient balance rejected. Clients still cannot directly update Coins, XP or Level or call unrestricted grants.
14. Sent history shows only the current sender's relevant gifts and recipient identity, item, cost, status and UTC date.
15. Received history shows only the current recipient's relevant gifts, sender identity, item, date and optional message. `mark_gift_read` accepts only the recipient. Unread count persists across login. Combined history returns the latest 50 relevant transactions; deeper pagination and push notifications are future work.
16. Dedicated `UDominonlineGiftSubsystem` owns lookup/send/history/read requests, durable intents, receipt parsing, sanitized errors, account generation guards and UI delegates. Tokens remain private in the Account subsystem. Logout clears presentation while preserving unresolved confirmed intents on disk for the same authenticated owner.
17. Native UMG Shop/My Items plus Sent/Received views are implemented. Five existing category filters remain. Cards show rarity, level, price, ownership/equipment/lock/gift/tournament states and eligible actions. Unowned Shop items appear before owned items. Owned items can still be gifted as a new recipient copy.
18. Gift flow is exact username lookup, explicit identity selection, price/current/after balance confirmation, optional message, Send/Cancel and receipt success. Widget code performs no HTTP. Buy now opens confirmation; Cancel spends nothing. Live Unreal also confirmed one actual self purchase through the confirmation handler after the gift test.
19. Gold cards render the player's display name with warm gold and a subtle static font outline. Existing catalog metadata contains no premium badge asset/alias, so no asset was invented. Known future badge aliases remain supported. No bloom, animated shader or new 3D asset was added.
20. Remote gifting/security tests: **49 passed**. Existing inventory regression: **52 passed**. Tests cover own RLS, anonymous/direct mutations denied, hidden receipt internals, exact lookup, throttling, message limits, rejection reasons, low-level receiving/equip denial, ledger/ownership counts, original sender ownership, altered-payload replay and induced grant failure rolling the prior debit back.
21. Live HTTP fixtures: **20 checks passed**, including two simultaneous identical UUID calls, fresh login replay, both histories, B relogin ownership and negative cases. Live Unreal A/B: **1 automation test passed with zero test warnings/errors**, plus six runner checks. It validated gifting 3000→2000 and then an independent confirmed self purchase 2000→1000. Final remote counts were one gift, two total debits, B two owned items (Standard + gifted Gold), A two owned items (Standard + separately bought Gold). Both disposable accounts, their inventories/audits and isolated intent/session files were removed. Real Admin Auth confirmation, profile, role, economy and inventory compared identical before/after; real encrypted session bytes compared identical.
22. Win64 Editor Development build: **Succeeded**. Existing engine FontFace deprecation and newer-than-preferred MSVC notices remain. Engine Experimental Python Toolsets startup errors remain in launcher logs outside the captured tests. No toolchain changes were made.
23. Unreal Automation: **18 succeeded, zero warnings, zero failures** across Account (6), Inventory (5), Reward (3), Gift (4). New grouped tests cover lookup/privacy, level/balance/gift rules and errors, history, confirmation arithmetic, premium preview, double click, durable restart/retry, old receipt balance, failed persistence and late logout response. The two existing test files were namespaced/renamed only to eliminate Unity build symbol collisions caused by the added sources.
24. Separately inspected all eight final 1280×720 game screenshots: Shop, My Items, Gold preview, Buy confirmation, recipient search, Gift confirmation, Gift success and Received gift. Initial below-fold Gold and wrapping confirmation-button captions were corrected and recaptured. Final glyphs, input contrast, identity, amounts, Send/Cancel and history notification were inspected visually. Search has a scrollable form and its fixed Back button also cancels. This is a manual image inspection plus automated callback-flow validation; it does not assert physical mouse/keyboard testing.
25. Android physical touch: **pending**. `adb devices -l` showed no device. UI uses large buttons, readable static text, scaling and no hover-dependent behavior; no Android package/device validation is claimed.
26. Scoped tracked-file diff check and new-file whitespace check: **clean**. Full working-tree `git diff --check` still flags the pre-existing `Config/DefaultEditor.ini:6` blank line at EOF; it was preserved.
27. Git: **28 modified entries, 182 untracked entries, zero staged**, using collapsed `git status --porcelain=v1`. Baseline was 20 modified/172 untracked. Counts include unrelated pre-existing assets and gameplay work. HEAD remains `d3232d3`.
28. Exact task file inventory: eight existing source files changed and ten files created, listed below. Ignored validation logs/reports/screenshots are under `Saved/GiftingValidation`.
29. Baseline SHA-256 comparison found changes only in the eight listed source files. Existing gameplay, domino/scoring/turn/bots/network architecture, Pack Rev 1, tea glow, café/character assets, Android settings/toolchain, Auth security, Admin model, XP and Coin reward values remain unchanged by this task. Unrelated working-tree edits are preserved.
30. **No commit, staging, reset, clean or restore was performed.**
31. Recommended next task: **TOURNAMENT / CHAMPIONSHIP FOUNDATION**, using trusted server results and the existing reward/inventory primitives.

**Exact local file inventory** (paths relative to the project root)

| Action | File | Purpose |
|---|---|---|
| Modified | `Source/Dominonline/DominonlineAccountServices.h` | Four narrow gift request kinds |
| Modified | `Source/Dominonline/DominonlineAccountServices.cpp` | Gift RPC endpoint mapping |
| Modified | `Source/Dominonline/DominonlineAccountSubsystem.h` | Private-token transport bridge declaration |
| Modified | `Source/Dominonline/DominonlineAccountSubsystem.cpp` | Authenticated gift bridge with generation guard |
| Modified | `Source/Dominonline/DominonlineInventoryWidget.h` | Views, confirmations and gift presentation hooks |
| Modified | `Source/Dominonline/DominonlineInventoryWidget.cpp` | Shop cards, previews, confirmations and inbox UI |
| Modified | `Source/Dominonline/DominonlineInventoryLiveTest.cpp` | Namespace/local-name Unity collision fixes |
| Modified | `Source/Dominonline/DominonlineRewardTest.cpp` | Isolate existing test symbols in named namespace |
| Created | `Source/Dominonline/DominonlineGiftTypes.h` | Gift identities, intents, receipts, history and store interface |
| Created | `Source/Dominonline/DominonlineGiftTypes.cpp` | Bounded parsers, rules, sanitized errors and atomic disk intent store |
| Created | `Source/Dominonline/DominonlineGiftSubsystem.h` | Service states, API and delegate |
| Created | `Source/Dominonline/DominonlineGiftSubsystem.cpp` | Secure gift orchestration and restart retry |
| Created | `Source/Dominonline/DominonlineGiftTest.cpp` | Four grouped unit tests |
| Created | `Source/Dominonline/DominonlineGiftLiveTest.cpp` | Real A/B, confirmations, relogin and screenshots |
| Created | `supabase/migrations/20261008200803_gifting_shop_foundation.sql` | Applied gifting schema and RPCs |
| Created | `supabase/tests/gifting.sql` | Rollback security/atomicity tests |
| Created | `supabase/tests/test_gifting_live.ps1` | Isolated fixture seed, HTTP/Unreal validation and guarded cleanup |
| Created | `GIFTING_FOUNDATION.md` | This report |

**Advisors and practical limits**

CLI security/performance advisors returned no new gifting issues and three pre-existing WARNs: anonymous and authenticated execution permission on `public.rls_auto_enable()`, and Auth leaked-password protection disabled. Their remediation belongs to a separate authorized Auth/project hardening change; this task preserves that security configuration. Evidence: `Saved/GiftingValidation/Advisors.json`.

Gift messages are optional trimmed plain text, at most 80 server characters; controls and angle brackets are rejected. No moderation/filtering service, refund/revoke endpoint, transfer of existing ownership, tournament delivery, real-money payment or new premium 3D asset is implemented. Service-role read access to the immutable audit and rate windows provides the future moderation foundation. No server secret or database password was written into Unreal source or this report.

Re-run backend tests with `npx.cmd --yes supabase@2.120.0 db query --linked --file supabase/tests/gifting.sql -o json`. Live disposable fixtures require the explicit script switch `-AllowFixtureSeed`; add `-Unreal` for the built live UI test. Use an isolated `DOMINONLINE_TEST_SLOT` when launching development automation so startup restore never consumes the player's saved session.
