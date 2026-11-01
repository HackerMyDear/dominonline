# MASTER 9.5 — Android login and guest-mode P0 report

Date: 2026-10-20 (Asia/Baku). Target: HONOR Magic5 Pro, Unreal Engine 5.8.3, Android Development, ARM64/ASTC, isolated staging only.

## Outcome

**PASS — replacement APK built and verified locally.** **NOT TESTED — real-device login and guest touch/gameplay.** No APK was installed or launched in this task. The observed HONOR failure cannot be declared fixed on-device until the user tests the replacement.

APK: `Saved/Master95/AndroidDevelopmentP0Retry1/Dominonline-arm64.apk`  
Size: **210,030,821 bytes** (200.30 MiB)  
SHA-256: `1986FA02390636371ED2C78F4907D39FEFF3B9E572B7A7C0931234D8CE1AF23E`  
Build duration: **144.82 seconds**; Unreal AutomationTool exit **0**, Gradle **BUILD SUCCESSFUL**.

## Diagnosis and fix

| Path | Evidence and root cause | Change |
| --- | --- | --- |
| Account login | The exact Azerbaijani error is emitted only by `UDominonlineAccountSubsystem::CheckConfiguration()` when configuration, transport, or protected store is unavailable. It happens **before** an HTTP login request. Android provider construction uses Unreal HTTP and the isolated protected-store bridge; the original Android Development settings depended on a packaged INI read/merge. The failed device's individual predicate was not captured, because no device was attached for logcat. | Android Development now initializes the exact staging Supabase URL/publishable key, OAuth redirect and password policy from reviewed client-safe compiled settings. Its Worker and transport origin are pinned to `https://dominonline-multiplayer-staging.poslandika.workers.dev` independently of INI merge order. Development logs report only Boolean readiness predicates; no URL key, credential, JWT, or session data is logged. No production fallback is permitted in this build. |
| Guest | The button was bound to `OnClicked`, but its old handler called remote anonymous signup and the same account configuration gate. The isolated staging profile/role contract has only four approved test profiles and the multiplayer Worker allowlist contains only those four IDs; anonymous signup could not yield authorized online readiness. The local error appeared in general status text, which could be out of view. Actual HONOR pointer delivery was not measurable here. | Guest entry is now an explicit **offline** state. It cancels an in-flight account request, clears in-memory and protected staging sessions, cancels pending restore, creates **no** Auth request/JWT, and opens local vs-computer navigation. Failure to clear protected storage blocks entry and shows nearby feedback. Online rooms, tournaments, cosmetics and remote transport remain gated by authenticated `IsReady()`. A visible “HESABA DAXİL OL” control returns to login. Late login responses and OAuth callbacks cannot replace the offline guest. Development-only pressed/released/click/entry logs distinguish touch delivery from session cleanup/navigation failure. |

The controller enables touch events and selects UI input mode in the menu. The guest button remains a hit-testable UMG child under the account gate; its parent layer uses `SelfHitTestInvisible` so child controls can receive input. The automation test broadcasts the click callback directly, so it does **not** prove Android Slate pointer hit testing. On-device logcat remains necessary to separate a blocked touch target from a callback/cleanup issue if the replacement still appears inert.

## Validation

| Check | Result | Evidence |
| --- | --- | --- |
| Unreal Win64 Development editor compile/link | **PASS** | `Saved/Master95/UnrealEditorBuildLocal.log`; final up-to-date check in `Saved/Master95/UnrealEditorBuildFinalCheck.log` |
| Focused Unreal automation: account, guest, endpoint, menu, vs-computer, bot | **PASS** | `Saved/Master95/UnrealFocusedFinal/index.json`: 17 succeeded, 0 failed, 0 not run. Two expected warnings come from deliberate protected-store cleanup-failure fixtures. |
| Cloudflare backend TypeScript check and tests | **PASS** | `Saved/Master95/BackendValidation.log`: TypeScript exit 0; 111 tests passed, 0 failed. No backend code or deployed Worker changed. |
| Android staging isolation preflight on Windows PowerShell 5.1 | **PASS** | `tools/tests/test_master94_android_isolation.ps1`: 25/25, including the compiled Android Worker pin and staging session-clear JNI bridge. |
| Host HTTPS/TLS reachability | **PASS (host only)** | Staging Worker `/health` returned HTTP 200 and Supabase Auth returned expected HTTP 401 without an API key; TLS verification returned 0. This does not establish Android HTTP behavior. |
| Android native build/cook/pak/Gradle/UAT | **PASS** | `Saved/Master95/AndroidBuildRetry1.log`; AutomationTool exit 0; ARM64 ASTC Development archive generated. |
| APK metadata, signing and alignment | **PASS** | `aapt`: `arm64-v8a` only, min SDK 26, target/compile SDK 36, debuggable, Internet/network-state permissions. `apksigner verify --verbose`: v2 signature, one signer. `zipalign -c -P 16 4`: exit 0. |
| Packaged staging configuration | **PASS** | Extracted `AndroidGame.ini` under `Saved/Master95/PackageInspection/` contains `Environment=Staging` and the exact HTTPS Worker origin, with no production Supabase reference. Generated `GameActivity.java` contains staging session/OAuth clear methods. APK packaged asset hash matches the generated staged asset. Native Android Development account and Worker pins compiled successfully. |
| HONOR Magic5 Pro email login, guest touch, local match, lifecycle | **NOT TESTED** | `adb devices -l` listed no attached device. Replacement APK was not installed or launched. |

The first Android build attempt stopped at a Clang unreachable-code error in the new endpoint guard; the branch was corrected. A standalone native compile then passed C++ but reached the known Java loopback failure because that standalone command omitted the build script's process-local socket-directory override. The final authorized build used `tools/prepare_master9_android.ps1 -ExecuteAuthorizedBuild -ArchiveDirectory Saved/Master95/AndroidDevelopmentP0Retry1` and passed. Failure evidence remains in `Saved/Master95/AndroidBuild.log` and `Saved/Master95/AndroidNativeCompileRetry.log`; prior APK archives remain untouched.

Cook emitted a nonfatal warning for an obsolete `/Game/Maps/GAME` entry in packaging settings. The configured game default map is `/Game/Maps/CafeGameplay_V2`, and the final package completed. This warning should be cleaned up separately if map packaging is revised.

Project files changed for this fix: `DominoOnlineEndpoint.h/.cpp`, `DominoOnlineTransport.cpp`, `DominonlineAccountServices.cpp`, `DominonlineAccountTypes.h`, `DominonlineAccountSubsystem.h/.cpp`, `DominonlineAccountWidget.h/.cpp`, `DominoMainMenuWidget.h/.cpp`, `DominoCafeMenu.cpp`, `DominonlineAccountTest.cpp`, `DominoPaletteVisualTest.cpp`, the new `DominoMaster95AccountConfigTest.cpp`, and `tools/tests/test_master94_android_isolation.ps1`. Existing unrelated working-tree changes were preserved.

## Device acceptance still required

Installation and launch require separate authorization. After that, test on the HONOR Magic5 Pro: tap guest and confirm the menu opens; start/finish a vs-computer game; return to account sign-in; sign in privately with a staging test account; verify profile/role load and online entry; suspend/resume and reconnect; confirm guest cannot enter an online room. If any step fails, capture **only sanitized** lines tagged `DominonlineAccount:`, `DominonlineGuest:`, or `Android Development account readiness:` from logcat. Do not share passwords, tokens, full Auth HTTP bodies, or unrestricted logs. `OnPressed` without `OnClicked` would indicate a pointer/release issue; `OnClicked` followed by a cleanup warning would indicate the Android protected-store bridge; `provider_unavailable` logs identify which local readiness predicate failed.

No production or pilot resource, Cloudflare/Supabase configuration, billing setting, production economy, Shipping build, AAB, Play publication, or Android device state was changed.
