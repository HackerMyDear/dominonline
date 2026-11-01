# MASTER AUTONOMOUS PERFECTION REPORT — Dominonline

**Date:** 2026-10-30 · **Engine:** Unreal Engine 5.8.3 · **Targets:** Win64 Development Editor, Android ARM64 Development (ASTC)

All results below come from commands run in this session. Physical-device installation, the HTTPS/WSS handshake on a real phone, and authenticated four-player gameplay remain **UNTESTED**. They need someone to test them on a device.

---

## 1. Verification summary

| Gate | Result |
|---|---|
| Localization audit (`audit_master102_localization.py`) | `missingCount = 0` (1,150 catalogue entries) |
| Android staging isolation (`test_master94_android_isolation.ps1`) | PASS, 25/25 checks |
| Shipping isolation (`verify_master103_shipping.ps1`) | PASS, 6/6 DevQA files preprocess to 0 native lines |
| `DominonlineQASafety.h` under `/EP /DUE_BUILD_SHIPPING=1` | 0 native lines |
| Win64 `DominonlineEditor` Development build | Succeeded |
| Headless UE5 automation (28 suites, `-NullRHI`) | **92/92 PASS** (83 clean, 9 with warnings, 0 failed) |
| Win64 D3D11 ES3.1 mobile lighting validation | PASS, 2/2 tests, 6 world-only captures |
| Isolated `Dominonline.Master10_3.Runtime` (`-game -DominoNetworkFixture`) | PASS, 1/1 |
| Android `BuildCookRun` (ARM64, ASTC, Development) | BUILD SUCCESSFUL (340.8 s) |
| APK verifier (`verify_master106_apk.py`) | **PASS, 23/23 checks** |
| `install_and_verify_android.ps1 -PreflightOnly` | PASS |
| Backend `npm run check` / `npm test` | exit 0 / **148/148 PASS** |

**Total UE5 automation: 95/95 passing.**

---

## 2. Android artifact

| Field | Value |
|---|---|
| Path | `Saved/AutonomousPerfection/AndroidDevelopment/Dominonline-arm64.apk` |
| Bytes | 210,603,458 |
| SHA-256 | `1ED9CEA25AA07728BCACFD727AA2A1D8579A4AC603326EA7B19DAC5876EC856F` |
| Package | `com.YourCompany.Dominonline` · versionCode 1 · versionName 1.0 |
| SDK | min 26 · target 36 · `arm64-v8a` only · debuggable (Development) |
| Native build ID | `3DBEE9D5E34B3CF90677096DAA57BB3D7C61787C` (matches fresh `Binaries/Android`) |
| Embedded OBB SHA-256 | `DC70726A2E6B97C95C8ECCA89CBE2B65012869938761FB2CD17DCA73E6D0D8A8` |

The 23 verifier checks cover: package metadata, the `INTERNET` and `ACCESS_NETWORK_STATE` permissions, v2 signature, 16 KiB zip alignment, zip CRC, the packaged network security policy (TLS only, system trust store, exact staging hosts with `includeSubdomains="false"`), ARM64 ELF with 16 KiB `LOAD` alignment, the native build ID, compiled staging endpoints, the mobile fill-light markers, OBB/container parity with the stage, cooked Stitch OFL fonts, the CA bundle matching the engine's, staging config, the virtual joystick being disabled, native TLS verification, the mobile exposure renderer policy, and the lighting/touch source audit.

`tools/install_and_verify_android.ps1` now defaults to this APK and expects this SHA-256 hash.

---

## 3. Phase results

### Phase 1A — Android connectivity and transport recovery
- **Manifest:** `DominonlineNetwork_Android.xml` declares `INTERNET` and `ACCESS_NETWORK_STATE` unconditionally and binds `@xml/dominonline_network_security_config`.
- **Network security config:** `cleartextTrafficPermitted="false"`. Allows `workers.dev` and `supabase.co` with subdomains, plus the exact staging hosts.
- **Root cause of the stall:** `HandleWebSocketConnectionError` and `HandleWebSocketClosed` left the dead `IWebSocket` attached and kept `OnlineConnectionDeadline` set. `TickOnlineRecovery` then waited on a socket that would never complete.
- **Fix:** Both handlers now call `StopActiveTransport()`. Room sessions started with `BeginOnlineRoom` set `bOnlineSessionAutoRecover`, which moves timeouts and socket failures into `MatchRecoveryPending` with exponential backoff of 1, 2, 4, 8, 15, 15 s.
- **Recovery triggers:** A 0.25 s `FTSTicker` and the `ApplicationHasEnteredForegroundDelegate` drive recovery, so it continues after the app is backgrounded. Close code `4008` keeps `bOnlineFlow` set and enforces a cooldown of at least 5 s.
- Synthetic transport tests that never call `BeginOnlineRoom` still get `ConnectionFailed` plus a manual retry. All Master105 and Master6 transport tests pass.

### Phase 1B — Cloudflare 180 s inactivity watchdog
- `MatchDurableObject.ts` and `PilotGuard.ts` end abandoned matches after 180,000 ms of inactivity and release `active=1` reservations.
- Covered by `test/inactivity-watchdog.test.ts`, part of the 148/148 backend pass. No remote Worker, Supabase, billing, or XP/Coin state was touched.

### Phase 1C — Guest mode safety
- Notice text: `"Qonaq rejimində aktiv deyil"` (AZ) / `"Not available in Guest mode"` (EN).
- `UDominonlineFriendRoomSubsystem::CanRequest()` and the main menu's `HandleOnlineCreate`/`HandleOnlineJoin` reject offline Guest sessions before any network call.
- Automated proof: zero HTTP requests from Guest friend-room, shop, and tournament actions. The open Guest modal switches AZ ↔ EN live without being reopened.

### Phase 2 — Stitch UI, localization, touch targets
- Live `OnCultureChanged` refresh of the panel title and body. The active language button is highlighted in the menu and in in-game settings. 62 new catalogue pairs were added, with no duplicate keys.
- `UDominoStitchBackdrop` was added behind Shop/Inventory and Tournaments. Inputs use the Stitch input style. Shop category filters wrap to 2 rows in portrait and stay on 1 row in landscape.
- Touch targets of at least 68 design units (45.3 px at 854×480): in-game settings, HandEnd Continue, account fields, OTP, password toggles, and the landscape profile-settings button (68×68).
- Tested at 1280×720, 854×480, 540×960, 540×1070, and 720×1070. Font sizes showed no drift after 6 orientation flips.

### Phase 3 — Lighting, camera, post-process (MASTER 10.6)
- Exposure: Histogram auto-exposure, −0.30 EV on mobile, 0.03–16.0 cd/m², 55–94 % histogram window, physical camera exposure off.
- Lights: table fill 680 lm at 4250 K, seated fill 250 lm, left and right wrap fills 210 lm each.
- All 5 camera states (Lounge, Overhead/Classic, Hero seated, Left −24°, Right +24°) return valid views, and no camera overrides the scene's auto-exposure.
- ES3.1 capture metrics, all with 0 face clipping:

  | Capture | Mean luma | Clipped |
  |---|---|---|
  | Menu | 0.323 | 0.97 % |
  | Overhead | 0.368 | 0.06 % |
  | Seated | 0.301 | 0.88 % |

  | Face close-up | Lit-to-shadow cheek ratio |
  |---|---|
  | Left | 1.33 |
  | Across | 1.01 |
  | Right | 1.49 |

- The virtual joystick and touch interface are disabled at runtime and in the packaged INI files.

### Phase 4 — Dev panel shipping isolation
- `DominonlineQASafety.h` is wrapped in `#if !UE_BUILD_SHIPPING`. Its include in the QA test moved inside the matching guard.
- The `DominoDevQA` plugin and project allowlist is `["Development"]` only, and `CanContainContent` is false. `CanOpen(..., bShippingBuild=true)` returns false.

### Phase 5 — New automation suite
`Source/Dominonline/DominoAutonomousPerfectionTest.cpp` adds 5 tests under `Dominonline.AutonomousPerfection.*` (`Phase1.TransportAndNetworkConfig`, `Phase1.GuestModeSafety`, `Phase2.StitchLocalizationAndResponsiveTouch`, `Phase3.CameraRigsAndMobileLightingLock`, `Phase4.ShippingIsolation`). All 5 pass.

It needed test-only `friend struct FDominoAutonomousPerfectionAccessor;` declarations (inside `#if WITH_DEV_AUTOMATION_TESTS`) in 8 headers.

---

## 4. Issues found during execution

| Issue | Resolution |
|---|---|
| The first parallel compile failed with `C3859`/`C1076` (paging file too small for PCH) on an unactivated XGE executor | Rebuilt with `-NoXGE -NoUBA -MaxParallelActions=2`. There were no source errors. |
| The new test used the wrong `FDominoPublicHandResult` field names | Changed to `Serial`/`Points` and filled in `Summary`. |
| Three assertions in the new test didn't match production behaviour (canvas slot vs. size-box override, a recovery attempt counted at dispatch rather than at scheduling, widget names) | Fixed the test assertions. Production code was not changed for these. |
| `Master10_3.Runtime` fails under `-NullRHI` by design | Ran it separately as the isolated `-game -DominoNetworkFixture` launch it requires. It passes. |

---

## 5. Safety boundary
- No remote production or pilot Worker, remote Supabase state, billing, or real XP/Coin balance was touched. The backend ran only local tests.
- No secrets or tokens were logged. Test fixtures use `example.invalid` accounts with scripted transports.
- Unreal processes were always run one at a time.
- Existing uncommitted work was preserved, and CRLF line endings were kept in the files that use them.

## 6. Remaining manual verification
1. Install the APK on the HONOR ARM64 device with `tools/install_and_verify_android.ps1`, without `-PreflightOnly`.
2. Confirm on the device: staging login, Guest notices, the online room HTTPS/WSS handshake, and reconnect after airplane mode and after backgrounding.
3. Do a visual check of face and table brightness on the device's real panel.
