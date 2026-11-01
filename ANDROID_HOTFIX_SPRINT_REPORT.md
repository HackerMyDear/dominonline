# DOMINONLINE Android hotfix sprint

Project: `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline`.
Engine: Unreal Engine 5.8.3. Baseline HEAD: `86e9d8d61a5cb13744fddf5e84e7f16f3dd25821`.

## Scope and evidence boundary

This sprint addresses Android authentication layout, gameplay orientation,
email/password signup confirmation codes and the local player's red sleeve.
The owner reported that the previous APK installed and worked on a physical
phone, with moderate warmth and no reported freezing. That is owner evidence
for the previous package. This hotfix's keyboard, Android rotation, live email
confirmation, rendering and performance require a fresh owner phone test.
No ADB deployment or new software installation is part of this sprint.

## Defects and implementation

### Portrait authentication and menus

The previous authentication surface scaled a fixed 1280×720 layout into portrait.
It did not reserve space for the Android keyboard. Authentication and profile
utilities now use SafeZone, a vertical ScrollBox and viewport/DPI-constrained
cards. Width-only card scaling maintains readable text and targets while the
scroll height remains natural. Login, registration, signup-code verification
and the existing authenticated password-change utility share that behavior.
Independent password visibility buttons remain available.

The widget subscribes to the platform virtual-keyboard shown/hidden events and
viewport-resize notifications. It reserves the keyboard overlap, scrolls the
focused input into view, and restores the full layout when the keyboard closes.
These events run on Unreal's game thread. There is no new per-frame auth poll.
The compact portrait profile summary has an HESAB control for scrollable profile
utilities; the desktop profile position remains at the top right.

The V2 main menu, gameplay HUD and hand-end score review use a 720-wide portrait
design whose height follows the actual viewport aspect ratio. Safe zones remain
in place. All seven private-hand faces retain separate touch targets. Landscape
restores the existing 1280×720 authored presentation.

### Gameplay orientation

`Config/Android/AndroidEngine.ini` sets Android startup orientation to Portrait.
Authentication and the frontend request Portrait. On Android, Play opens an
Azerbaijani 9:16 / 16:9 chooser before starting the game. The local preference
uses `[Dominonline.MobilePresentation] GameplayOrientation` in the existing
GameUserSettings.ini, with the working landscape gameplay default.

The in-game Menu opens local settings. The engine's
`UBlueprintPlatformLibrary::SetAllowedDeviceOrientation` requests Portrait or
LandscapeSensor through the existing Android GameActivity implementation.
No new JNI bridge, plugin or engine change is needed. Actual viewport dimensions,
rather than an assumed successful rotation, activate camera and HUD changes.
Portrait has distinct camera framing and maintains horizontal scene coverage;
the authored landscape camera transforms are restored on return.

Switching does not call OpenLevel, restart a match, rebuild authoritative state
or send gameplay RPCs. Existing timers continue while settings are visible.
Small dimension comparisons run inside existing presentation ticks; no new Tick
component or per-frame material work was introduced.

### Supabase signup confirmation OTP

The previous signup requested email/password registration but provided no in-app
confirmation-code endpoint. The confirmation email's link used the remote
redirect configuration and opened localhost. The client now verifies the email
over HTTPS inside the application:

- Signup retains the original `/auth/v1/signup`, password and metadata contract.
- A signup without a session opens the six-digit confirmation screen.
- Verification posts `email`, `token`, `type: "signup"` to `/auth/v1/verify`.
- Resend posts `email`, `type: "signup"` to `/auth/v1/resend`, with a 60-second
  elapsed-time cooldown and numeric HTTP Retry-After support for rate limits.
- Invalid/expired and network failures retain the confirmation screen. Supabase
  may use `otp_expired` for either an incorrect or expired code, so the UI reports
  that ambiguity accurately in Azerbaijani.
- Verification reuses the existing session, own-profile, role and progression
  flow. UUIDs come from authenticated responses. No profile schema, RLS policy,
  database identity or economy record is changed.
- Pending email is in memory. Entered codes and signup passwords are not written
  to disk or logs. Existing Android Keystore/Windows DPAPI refresh-token storage
  remains in use. Unfinished signup can resume through an unconfirmed-user login
  and resend, without a second signup request.

This is email/password signup confirmation, not passwordless login. No localhost
server or public domain is required by this flow.

**Required owner dashboard action:** keep Confirm email enabled, set Email OTP
length to **6**, and replace **Authentication → Email Templates → Confirm signup**
with the supplied Azerbaijani HTML containing literal `{{ .Token }}`. Rendering
that placeholder alone does not control the code length. Remote settings were
not inspected or changed in this session. Request a fresh email after saving.
Mail-provider restrictions, rate limits and any CAPTCHA policy still apply.

Exact instructions and official API references:
`Docs/AndroidHotfix/SUPABASE_SIGNUP_OTP.md`. Ready-to-copy email:
`Docs/AndroidHotfix/confirm_signup_az.html`.

### Local-player sleeve

Inspection covered both original Blender LODs, materials, UVs, influences,
rest bones and frozen approved animation poses. The original source was closed
and manifold, with valid cloth colors. Genuine rendered shuffle captures exposed
underlying skin where the long sleeve and partial underarm shell did not provide
continuous coverage during deformation. This is reproducible on Windows D3D11;
it is not evidence of an Android-only shader defect.

The derivative replaces only the local owner arm mesh's under-sleeve coverage
with a continuous opaque, matched-weight red shell and removes hidden skin under
the sleeve. Original shirt geometry, UVs and weights, retained hand geometry and
anchors, the 101-bone rest skeleton, existing two material slots and approved
animation clips are preserved. The source LOD triangle counts decrease from
7,824 / 4,066 to 6,858 / 3,574. No texture or material is added.

`DominoCharacterPresentation.cpp` selects the new mesh only for the owner's
shuffle arms. `SK_Ref_ShuffleArms` remains the fallback. All three opponent
identities and their meshes remain unchanged.

Reproduction sources are under `ArtSource/Blender/Working/AndroidHotfix/Sleeve`,
FBX exports and invariant manifest under
`ArtSource/Blender/Exports/AndroidHotfix/Sleeve`, with generator and importer
`ArtSource/Blender/Scripts/create_android_hotfix_sleeve.py` and
`import_android_hotfix_sleeve.py`. The Unreal mesh is
`/Game/Art/V2/AndroidHotfix/Sleeve/SK_AH_OwnerArms`.

Reproduce from the project root in PowerShell:

```powershell
& 'C:\Program Files\Blender Foundation\Blender5.2\blender.exe' -b -t 2 -P 'ArtSource/Blender/Scripts/create_android_hotfix_sleeve.py'
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor-Cmd.exe' 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject' -unattended -nosound -nop4 -EnablePlugins=PythonScriptPlugin,PythonAutomationTest -ExecCmds="py C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\ArtSource\Blender\Scripts\import_android_hotfix_sleeve.py"
```

The generator records source/invariant hashes and closed-manifold topology in
`sleeve_manifest.json`; the importer saves only the new mesh. Native regression
verifies the imported triangle counts, original two sections, compatible skeleton
and inherited LOD settings.

## Validation and delivery

Status: **READY FOR OWNER PHONE TESTING**. Build/cook/stage/package/archive all
completed successfully. No physical-device success is inferred from desktop
captures or controlled HTTP mocks.

### Build and automated tests

| Validation | Actual result | Evidence under `Saved/AndroidTestBuild/Hotfix/` |
| --- | --- | --- |
| Win64 Development Game | PASS, exit 0 | `WindowsBuildResults.json`, `Dominonline-Win64.stdout.log` |
| Win64 Development Editor | PASS, exit 0 | `WindowsBuildResults.json`, `DominonlineEditor-Win64.stdout.log` |
| Offline automation/regression | 118 PASS, 0 FAILED, 0 test warnings, exit 0 | `RegressionResults.json`, `RegressionReport/index.json` |
| Rendered runtime UI/orientation fixture | PASS | `VisualReport/index.json`, `Visual.log` |
| Rendered sleeve before/after fixture | PASS | `VisualReport/index.json`, `Sleeve/Native/NativePoseInventory.csv` |
| Final derivative import | PASS, exit 0 | `Sleeve/ImportResult.json`, `Sleeve/Import.log` |
| Android BuildCookRun | PASS, exit 0, 3m47s | `BuildResult.json`, `BuildCookPackage.stdout.log`, `BuildCommand.json` |
| APK identity/signature/alignment/content | PASS | `ApkValidation.json`, `aapt-manifest.txt`, `apksigner-verify.txt`, `zipalign-16kb-check.txt` |

The offline suite includes the 111 existing regression/presentation tests and
seven new mobile/auth/sleeve tests. Signup mocks cover new signup, successful
verification, invalid and expired codes, resend, rate limits, already-confirmed
email, existing login, restoration, logout/login and network interruption.
These are controlled transport tests, not live Supabase email evidence.

The native runtime fixture starts the existing VS COMPUTER flow, then freezes a
disposable test world and checks hands, domino chain, turn, team scores and timer
snapshots while changing viewport orientation repeatedly. The sleeve fixture
uses actual production actors, materials, approved clips and seat transforms.
It explicitly updates and asserts the predicted LOD, not just the filename.
Before/after hand anchors match within 0.001 cm at every sampled pose. Neither
fixture changes persistent gameplay or live authentication data.

### Genuine Unreal screenshot evidence

All 57 final PNGs were inspected. `CaptureInventory.json` records actual PNG
dimensions, file sizes and SHA-256; there are zero dimension mismatches.

Primary captures are in `Saved/AndroidTestBuild/Hotfix/Screens/`:

| File | Observation |
| --- | --- |
| `01_Login_Portrait_540x960.png` | Login, validation area and password visibility control fit. |
| `02_Registration_Portrait_540x960.png` | All five fields and submit fit; vertical scrolling remains available. |
| `03_Registration_Tall_540x1170.png` | 9:19.5 form complete without cropping. |
| `04_Registration_Tall_540x1200.png` | 9:20 form complete; control size remains stable. |
| `05_Registration_SimulatedKeyboard_540x1200.png` | Synthetic keyboard rectangle reserves bottom space and scrolling exposes confirmation/submit. This is not a physical Android keyboard test. |
| `06_OTP_Portrait_540x960.png` | Instructions, code field, confirm, resend cooldown and Back are visible. |
| `07_MainMenu_Portrait_540x960.png` | Profile/HESAB, branding and menu controls have no overlap. |
| `08_OrientationChooser_540x960.png` | Both orientation choices, selection state, Start and Back are readable. |
| `09_Gameplay_Immersive_Portrait_540x960.png` | Centered table and three opponent heads are visible; private-hand faces have separate readable targets. |
| `10_Gameplay_Classic_Portrait_540x960.png` | Whole table/chair layout and hand HUD fit in the portrait framing. |
| `11_Gameplay_Left_Portrait_540x960.png` | Left look preserves HUD/hand; the scene edge naturally leaves the view. |
| `12_Gameplay_Right_Portrait_540x960.png` | Right look preserves HUD/hand; center control restores the gameplay framing. |
| `13_Gameplay_Immersive_Landscape_1280x720.png` | Existing seated landscape framing restored. |
| `14_Gameplay_Classic_Landscape_1280x720.png` | Existing classic landscape framing restored. |
| `15_Gameplay_Landscape_854x480.png` | HUD and hand remain complete at the lower landscape resolution. |
| `16_Gameplay_Portrait_Tall_540x1200.png` | Tall gameplay score, opponent cards and hand remain separated. |
| `17_Gameplay_OrientationSettings_540x1200.png` | In-game orientation controls and return actions fit. |

Sleeve evidence is in `Saved/AndroidTestBuild/Hotfix/Sleeve/Native/`.
Every combination of `Before` / `After`, `Neutral` / `Shuffle` / `Reach` /
`Placement` / `Return`, `LOD0` / `LOD1`, and `1280` / `854` exists, with names such
as `Before_Shuffle_LOD0_1280.png` and `After_Shuffle_LOD0_1280.png`.
These are 40 genuine frames at 1280×720 and 854×480. Pale forearm triangles and
the original LOD1 cuff patches disappear in the inspected after frames on both
arms. Hand/reach silhouettes match. Small dark cloth creases remain at some
cuffs; there are no observed pale holes in these samples. Full animation
continuity and Android GPU rendering still need the phone test.

Captures use Windows D3D11. A process-only automation startup threshold of 5 FPS
allowed this machine's offscreen fixture to begin; its normal 10 FPS gate had
stalled on the integrated GPU. This is a test-start gate, not a renderer/quality
change or Android performance measurement. Earlier failed/corrected attempts
are retained under the Hotfix evidence directory.

### APK delivery

| Property | Verified value |
| --- | --- |
| Exact path | `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Saved\AndroidTestBuild\Hotfix\Dominonline-Android-Hotfix-arm64.apk` |
| Size | 185,743,054 bytes; 177.14 MiB; 185.74 MB decimal |
| SHA-256 | `13F8B7BA7469A3BAAF7383362313A3D6CB1FEBF9AAF148DB894CC4396E2E45D8` |
| Package ID | `com.YourCompany.Dominonline`, unchanged |
| Version | 1.0 / versionCode 1, unchanged |
| Minimum | SDK 26 / Android 8.0; ARM64 device with ASTC support |
| Target / compile SDK | 36 / 36 |
| Build | Android Development, ASTC, arm64-v8a only |
| Startup | `/Game/Maps/CafeGameplay_V2`; `com.epicgames.unreal.SplashActivity` |
| Signature | APK Signature Scheme v2, RSA-2048 Android Debug certificate; verification exit 0 |
| Alignment | Standard 4-byte and 16 KB native page checks pass, both exit 0 |
| Data | `assets/main.obb.png` embedded, 66,635,660 bytes; no external OBB required |

The copied APK has exactly the archived UAT APK's SHA-256. All five embedded
Pak/IoStore containers match the inspected staged containers byte-for-byte by
SHA-256. IoStore inventory confirms the V2 map, hero walnut instance, armrest
chair, approved domino pack, portraits, new owner sleeve, original fallback and
approved Shuffle/Play clips. Native library inventory contains only arm64-v8a,
including `libUnreal.so`.

The fresh APK declares Portrait (`screenOrientation=1`) for both SplashActivity
and GameActivity. GameActivity's configuration-change flags include orientation
and screen size. Internet/network permissions are present. Existing engine/plugin
permissions remain: Wi-Fi state, wake lock, audio settings, vibrate, vending
license/billing, foreground-service/data-sync, notifications and the package's
signature receiver permission. No permission-setting rewrite was made.

The previous working APK remains unchanged at its original path, SHA-256
`108EB84355CE13A71B7F992C30D7639B5806474BD926C39A7ECC4C01C91AD615`.
Both APKs use certificate SHA-256
`08e2113303453f0ab65910546326832675ea840525a4a4ffcb09f832880b6336`.
Same package, version and certificate support installing this APK over the
previous test build while retaining application data. Actual update/install and
protected-session restoration remain owner phone checks.

### Toolchain, warnings and corrections

No software was installed. Installed UE 5.8.3 Android support, SDK/compile 36,
Build Tools 37.0.0, NDK r27c (27.2.12479018), Clang 18.0.3 and JDK 17.0.14 were
used. Build commands override JAVA_HOME only for the child process; host JDK 21
and desktop configuration remain intact. Existing Vulkan and ES3.1 support and
embedded-data settings were retained; only Android startup orientation was added.

The prior build's process-local JDK PipeImpl workaround is reused because this
Windows environment previously failed Java AF_UNIX selector startup. The saved
patch uses the matching JDK 17 source and TCP loopback pipe; no engine, SDK,
installed JDK or system setting was modified. The reproducible UAT wrapper and
environment are under ignored `Saved/AndroidTestBuild/Hotfix/`.

Final packaging retains non-fatal SDK XML version 3/4 tooling mismatch and the
engine/plugin duplicate `PROPERTY_COMPAT_ALLOW_RESTRICTED_RESIZABILITY` manifest
warning. Unreal also reports DefaultAccount.ini's existing unspecified staging
allow/deny policy. That config contains the public Supabase publishable key,
not a service-role key. No server credentials were introduced.
Optional profiler/trace/editor diagnostics remain in native logs; the final
automation reports contain zero test warnings and zero failed tests.

Initial Win64 attempts hit memory pressure and subsequently exposed compile/test
fixture errors. Final builds use two parallel compile actions. Corrected fixture
world-name collisions, strong-reference lifetime, paused camera blending and
explicit LOD refresh are test-scoped; final builds and tests were rerun.
The importer initially attempted an unexposed Python LODInfo property; it now
inherits metadata by duplicating only the new derivative and validates LOD
thresholds natively (1.000 / 0.450). Original assets were never overwritten.

### Manual installation and owner test checklist

1. Transfer the single Hotfix APK to the phone by any normal file-transfer method.
2. Open it in Files/Downloads; allow installation from that file app when Android
   requests it, then select Install/Update. ADB and USB debugging are unnecessary.
3. Keep the existing application installed so its local data can be retained.
   The package is self-contained; do not copy any OBB or run the archived ADB scripts.
4. Configure Supabase Confirm signup as documented before requesting a fresh code.

Pending phone checks:

- Login/register/OTP in portrait on 9:16 and taller displays, every focused input,
  password visibility, scrolling to submit/errors, keyboard dismissal and safe insets.
- Live signup, fresh six-digit code/paste, invalid/expired code, cooldown/resend,
  confirmed-user login, offline/network recovery, logout and restart/session restore.
- Choose each gameplay orientation; switch repeatedly from Menu mid-hand; verify
  chain, private hand, turn, score and timers survive without restarting. Confirm
  preference after relaunch and frontend return to portrait.
- Touch selection and direct table placement, left/center/right look, score breakdown
  and a complete VS COMPUTER hand in both orientations. Table pips are smaller in
  portrait and still require real screen/touch-readability assessment.
- Both sleeves during shuffle, reach, placement and return across natural LOD changes.
- Hero walnut/felt/chairs, approved tiles, background/resume behavior and notifications.
- At least 15–20 minutes of play: record device/Android/GPU, renderer, warming,
  stutters, battery and any crash. No FPS, memory or thermal improvement is claimed.

### Preservation and Git

Baseline was captured before edits in `PreflightBaseline.json` and
`PreflightGitStatus.txt`. HEAD remains
`86e9d8d61a5cb13744fddf5e84e7f16f3dd25821`; no staging or commit occurred.
All 1,191 protected existing files match their preflight SHA-256, including
original chair/table/felt/domino art, original character meshes, skeletons,
clips, Blender sources, DefaultGame.ini and DefaultEditor.ini. No existing file
is missing. Unrelated existing modified/untracked work is retained.

The `GameFeatureData` AlwaysCook line was already present as an uncommitted
DefaultGame.ini change at preflight; it is preserved byte-for-byte, not claimed
as a new hotfix or committed change. Scoped whitespace checks pass. Whole-tree
`git diff --check` still reports only the preserved `Config/DefaultEditor.ini:6`
blank-line-at-EOF warning.

Exact task delta is 23 existing files modified and 18 new files (41 total),
relative to preflight rather than to HEAD. Full final status, path/size/hash
inventory and protected comparisons are in `FinalGitStatus.txt`,
`ChangedFileInventory.json` and `PreservationVerification.json` under Hotfix.
Final full working tree: 38 modified tracked files and 1,064 untracked files,
1,102 status entries total; staged files: 0. Preflight had 16 modified tracked
and 1,046 untracked files. The larger totals include earlier retained work.
Generated APKs, logs and screenshots are ignored by Git; preserve that Saved
directory separately when moving the project.

Recommended next sprint: owner physical Android acceptance and evidence collection,
then narrowly fix reproduced keyboard/rotation/OTP/render issues. Keep Phase C
armrest idle/IK work separate; no animations, authority, database schema, economy,
multiplayer or dedicated-server behavior was changed here.

## Exact task-owned file inventory

Paths below are relative to the project root. Modified means changed from the
captured preflight bytes; it does not imply the file was clean before this sprint.

### Modified existing files (23)

- `ROADMAP.md`
- `Source/Dominonline/DominoCafeHUD.cpp`
- `Source/Dominonline/DominoCafeMenu.cpp`
- `Source/Dominonline/DominoCharacterPresentation.cpp`
- `Source/Dominonline/DominoHandEndWidget.cpp`
- `Source/Dominonline/DominoHandEndWidget.h`
- `Source/Dominonline/DominoMainMenuWidget.cpp`
- `Source/Dominonline/DominoMainMenuWidget.h`
- `Source/Dominonline/DominonlineAccountServices.cpp`
- `Source/Dominonline/DominonlineAccountServices.h`
- `Source/Dominonline/DominonlineAccountSubsystem.cpp`
- `Source/Dominonline/DominonlineAccountSubsystem.h`
- `Source/Dominonline/DominonlineAccountTest.cpp`
- `Source/Dominonline/DominonlineAccountTypes.cpp`
- `Source/Dominonline/DominonlineAccountTypes.h`
- `Source/Dominonline/DominonlineAccountWidget.cpp`
- `Source/Dominonline/DominonlineAccountWidget.h`
- `Source/Dominonline/DominoPlayerController.cpp`
- `Source/Dominonline/DominoPlayerController.h`
- `Source/Dominonline/DominoPrototypeHUDWidget.cpp`
- `Source/Dominonline/DominoPrototypeHUDWidget.h`
- `Source/Dominonline/DominoViewRig.cpp`
- `Source/Dominonline/DominoViewRig.h`

### New files (18)

- `ANDROID_HOTFIX_SPRINT_REPORT.md`
- `ArtSource/Blender/Exports/AndroidHotfix/Sleeve/SK_AH_OwnerArms_LOD1.fbx`
- `ArtSource/Blender/Exports/AndroidHotfix/Sleeve/SK_AH_OwnerArms.fbx`
- `ArtSource/Blender/Exports/AndroidHotfix/Sleeve/sleeve_manifest.json`
- `ArtSource/Blender/Scripts/create_android_hotfix_sleeve.py`
- `ArtSource/Blender/Scripts/import_android_hotfix_sleeve.py`
- `ArtSource/Blender/Working/AndroidHotfix/Sleeve/SK_AH_OwnerArms_LOD1.blend`
- `ArtSource/Blender/Working/AndroidHotfix/Sleeve/SK_AH_OwnerArms.blend`
- `Config/Android/AndroidEngine.ini`
- `Content/Art/V2/AndroidHotfix/Sleeve/SK_AH_OwnerArms.uasset`
- `Docs/AndroidHotfix/confirm_signup_az.html`
- `Docs/AndroidHotfix/SUPABASE_SIGNUP_OTP.md`
- `Source/Dominonline/DominoAndroidHotfixVisualTest.cpp`
- `Source/Dominonline/DominoHotfixSleeveTest.cpp`
- `Source/Dominonline/DominoHotfixSleeveVisualTest.cpp`
- `Source/Dominonline/DominoMobilePresentation.cpp`
- `Source/Dominonline/DominoMobilePresentation.h`
- `Source/Dominonline/DominoMobilePresentationTest.cpp`
