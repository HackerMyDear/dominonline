# Inventory and premium name foundation

Target: Dominonline, Unreal Engine 5.8.3, linked Supabase project `cgrwidizrbruqaturueb`.
The migration is deployed; source changes are uncommitted. No files are staged.

## Backend contract

Migration: `supabase/migrations/20261008165501_inventory_cosmetic_foundation.sql`.
It was created with the pinned CLI, rehearsed with all security fixtures inside ROLLBACK,
dry-run checked, pushed with `--linked --skip-vault`, then tested on the deployed database.

Backend-controlled `cosmetic_categories` and `cosmetic_rarities` support future catalog
definitions without item-specific gameplay code. `cosmetic_items` carries level, price,
giftability, SKU, tournament/admin restrictions, stackability, quantity limit and JSON metadata.

`player_inventory` has one row per user/item. `player_equipped_cosmetics` normalizes slots
by category and has an ownership foreign key. Authenticated clients can read active catalog
data and their own inventory/equipment. They have no table write permissions.
Private acquisition and purchase receipts provide immutable operation references; clients
cannot read or mutate those ledgers.

| Item key | Category | Required Level | Coin price | Coin purchase / giftable |
|---|---|---:|---:|---|
| name_standard | name_style | 1 | 0 | Default permanent ownership |
| name_gold | name_style | 5 | 1000 | Yes / yes |
| drink_classic_tea | drink | 1 | 250 | Yes / yes |
| drink_cola | drink | 5 | 500 | Yes / yes |
| snack_semichka | snack | 10 | 750 | Yes / yes |
| prop_hookah_classic | smoking_prop | 20 | 2500 | Yes / yes |

The current progression definitions still stop at Level 5. Level 10/20 items remain locked
catalog data. Prop ownership/equip is implemented; production 3D prop assets are deferred.

### Trusted and player operations

`dominonline_private.grant_cosmetic(user,key,source,reference,quantity,expiry)` is service-only,
validates profile/item/category/quantity/source/expiration and deduplicates acquisition references.
Sources include default, coin purchase, gift, tournament, level, admin and real money.
The service credential never enters Unreal. The Admin role alone cannot call arbitrary grants.

New profiles receive and equip Standard in the same database transaction. The permanent
catalog anchor and name category cannot be deleted/disabled or changed into a level-locked
default. Existing profiles were safely backfilled, including the real Admin's new default
cosmetic rows. Admin Auth, confirmation, profile/economy fields and role remained unchanged.

Authenticated RPCs:

- `get_my_cosmetics()` returns a bounded, own-user snapshot. Invalid/expired equipped styles
  resolve to Standard in the effective snapshot. Inactive owned items remain in ownership history.
- `equip_cosmetic(cosmetic_key, slot_category)` derives `auth.uid()` and checks active catalog,
  ownership, category, level and expiry. No target user parameter exists.
- `unequip_cosmetic(slot_category)` removes that own slot; name_style resets to Standard.
- `purchase_cosmetic_with_coins(cosmetic_key, purchase_reference UUID)` derives `auth.uid()`,
  locks the player's profile, checks restrictions, uses the existing private `apply_coins`
  primitive with source `purchase`, grants ownership and records a receipt atomically.
  Repeating a UUID/item pair returns its immutable receipt; changing the item for that UUID fails.
  An owned non-stackable item cannot be accidentally bought with another UUID.

Only the narrow own-user functions are SECURITY DEFINER, in the private schema with an
empty search_path; public wrappers are SECURITY INVOKER. PUBLIC/anon execute is revoked.
All seven cosmetic tables have RLS and all foreign-key lookup columns are indexed.

### Future contracts

Gifting will buy a **new item** for a recipient, with a sender/payment/gift receipt linked
to the recipient's acquisition reference. It will not remove or transfer sender ownership.
No gifting endpoint/UI exists in this foundation.

Tournament-exclusive normal purchase is denied unless the catalog explicitly enables its
coin override. Admin-grant-only items always deny coin purchase. Trusted grants can support
future rewards. SKU and real-money flags are definitions only; no billing/verification flow exists.
Future stacking needs product-specific expiry/regrant policy and durable cross-launch pending
purchase intent before shipping stackable consumables. All six starter cosmetics are non-stackable.

## Unreal integration

`UDominonlineInventorySubsystem` owns snapshot fetching, purchase/equip/unequip, cache,
sanitized messages and change delegates. It uses a narrow Account transport bridge and
the existing private bearer token; widgets do not own HTTP or token access.
Request generations prevent callbacks from restoring state after logout. Purchases serialize
double clicks and reuse the same UUID after network/5xx retry. Successful receipts trigger an
authoritative profile/progression/inventory refresh; historical receipt balances never overwrite
the current profile. Logout clears all inventory/name-style presentation.

Structs cover catalog, owned rows, normalized equipped slots, purchase receipt and snapshot.
Parsers validate owner UUID, request UUID, exact non-negative int64 values, catalog/category
references, duplicate IDs, timestamps, expiry, array/text bounds and active/equipped ownership.
Unknown future categories appear under SPECIAL.

The Cosmetics screen has AD/MASA/İÇKİ/ÇƏRƏZ/XÜSUSİ filters, item states, server prices/levels,
Buy, Equip, Unequip, Retry and Back. The profile bar shows Level, XP, Coins and equipped style.
The Admin screen gains only a future Kosmetika management placeholder.

`DominonlineNameRenderer` reuses the existing font and applies static sRGB text color with
a bounded 0..2 pixel outline. No arbitrary path, material lookup, bloom or per-frame animation
is used. Badge/frame allowlists and bounded glow/animation metadata are reserved; those effects
are not rendered in this task. Gold is warm `#E8BE62` with a dark one-pixel outline.

## Verification

- 52 remote transactional inventory/security assertions passed before and after deployment.
- Live HTTP fixture passed Auth, default catalog/ownership, exact Gold purchase, replay,
  equip, session refresh, logout/login persistence, remote ledger counts and cleanup.
  Two simultaneous requests with the same UUID produced one purchase and one replay, with
  exactly one debit/receipt/Gold ownership row.
- Live Unreal Player fixture passed the actual Account/Inventory/HTTP path, Gold purchase,
  equip, profile refresh, token refresh, logout/login persistence, filters, safe unequip and cleanup.
- Win64 Editor Development build succeeded. Existing reward helper names were made unique
  after Unity compilation exposed collisions; reward behavior was unchanged.
- 14 Unreal unit/regression tests passed: five Inventory, six Account and three Reward.
  These cover all 14 requested inventory test topics through grouped assertions.
- All 61 existing remote reward/economy regression assertions passed with the new profile
  bootstrap present. Production XP/Coin rules remained byte-for-byte equal to preflight.
- Screenshots were separately inspected for default/Gold catalog, Gold profile, drink,
  locked snack and locked hookah states. No visual PASS is inferred solely from automation.
- Physical Windows Cosmetics validation: incomplete. The disposable interactive observer
  received no click sequence and was closed for the startup-isolation rebuild. No physical
  input PASS is claimed. Re-run `supabase/tests/test_inventory_live.ps1 -AllowFixtureSeed -Interactive`
  and click Gold Buy/Equip, all five filters and Back when an operator is available.
- Android device touch, packaged build and device GPU/font validation remain untested.
- Build logs contain the existing newer-than-preferred MSVC / engine FontFace deprecation
  notices. Game startup logs contain existing engine Python toolset initialization errors;
  the targeted automation reports have zero test warnings/errors.
- Advisors report no new cosmetic/security/performance issues. Three existing security WARNs
  remain: anon and authenticated execution of `public.rls_auto_enable`, and disabled leaked
  password protection. See [anonymous function remediation](https://supabase.com/docs/guides/database/database-linter?lint=0028_anon_security_definer_function_executable),
  [authenticated function remediation](https://supabase.com/docs/guides/database/database-linter?lint=0029_authenticated_security_definer_function_executable)
  and [Auth password protection](https://supabase.com/docs/guides/auth/password-security#password-strength-and-leaked-password-protection).
- Scoped whitespace check passes. Full-tree `git diff --check` still flags the pre-existing
  `Config/DefaultEditor.ini:6` blank line. Existing unrelated file hashes are preserved.

Validation artifacts are ignored under `Saved/InventoryValidation`: Preflight/Verify/Database/
Advisors JSON, build logs, unit/live/manual reports, screenshot files and preservation hashes.
Fixture runner SQL files are removed in finally; generated fixture passwords/tokens are never
saved or printed. Fixture startup now selects its isolated encrypted slot before the automatic
restore ticker runs. Earlier validation launches used ordinary startup restore before test-service
injection; that test isolation gap was found and corrected. Final live validation verifies the real
session file's hash remains unchanged without decrypting it.

## Exact task file inventory

New:

- `INVENTORY_FOUNDATION.md`
- `Source/Dominonline/DominonlineInventoryTypes.h`
- `Source/Dominonline/DominonlineInventoryTypes.cpp`
- `Source/Dominonline/DominonlineInventorySubsystem.h`
- `Source/Dominonline/DominonlineInventorySubsystem.cpp`
- `Source/Dominonline/DominonlineInventoryWidget.h`
- `Source/Dominonline/DominonlineInventoryWidget.cpp`
- `Source/Dominonline/DominonlineNameRenderer.h`
- `Source/Dominonline/DominonlineNameRenderer.cpp`
- `Source/Dominonline/DominonlineInventoryTest.cpp`
- `Source/Dominonline/DominonlineInventoryLiveTest.cpp`
- `supabase/migrations/20261008165501_inventory_cosmetic_foundation.sql`
- `supabase/preflight_inventory.sql`
- `supabase/verify_inventory.sql`
- `supabase/tests/inventory.sql`
- `supabase/tests/test_inventory_live.ps1`

Modified for narrow integration:

- `Source/Dominonline/DominonlineAccountServices.h`
- `Source/Dominonline/DominonlineAccountServices.cpp`
- `Source/Dominonline/DominonlineAccountSubsystem.h`
- `Source/Dominonline/DominonlineAccountSubsystem.cpp`
- `Source/Dominonline/DominonlineAccountWidget.h`
- `Source/Dominonline/DominonlineAccountWidget.cpp`
- `Source/Dominonline/DominonlineRewardTest.cpp` (helper identifier only)
- `Source/Dominonline/DominonlineRewardTypes.cpp` (helper identifiers only)

Gameplay, scoring, turn logic, bots, networking, Domino Pack Rev1, tea glow, café/characters,
Android configuration, Auth architecture, Admin permissions and Coin/XP reward rules are preserved.
No commit, staging, reset, clean or restore was performed. HEAD remains
`12db56c43c2891af3a7c9b5d55f5c67db266e75e`.

Working-tree status after this task: 28 modified entries, 188 untracked entries (directory
entries collapsed by standard git status), zero staged. Of these, this task adds 16 files and
modifies the eight integration/helper files above. The original 20 modified / 172 untracked
entries are preserved. All baseline file hashes outside those eight integration files match.

Next task: **PLAYER-TO-PLAYER GIFTING + COSMETIC SHOP POLISH**.
