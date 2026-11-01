# MASTER 9.4 Android APK Build Report

Date: 2026-10-19  
Target: Unreal Engine 5.8.3, Android Development, ARM64, ASTC, SDK 36, NDK r27c, JDK 21

## Result

**PASS — the authorized Android Development APK was built and archived.** Gradle reported `BUILD SUCCESSFUL`; Unreal AutomationTool exited with code 0 after **0h 5m 19s** (`BuildCookRun` 318.74 s). No APK was installed or launched.

| Artifact | Verified value |
|---|---|
| APK | `Saved/Master9/AndroidDevelopmentRetry3/Dominonline-arm64.apk` |
| Size | 210,029,961 bytes (200.30 MiB) |
| SHA-256 | `A1A656A27ACA7C8451E4174B6F5143F4183EF72598D05260FB012EB9D7214592` |
| Package | `com.YourCompany.Dominonline`, version code 1, version name 1.0 |
| Android metadata | min SDK 26; target/compile SDK 36; `arm64-v8a` only; debuggable Development APK; portrait orientation |
| Archive comparison | Archived APK and `Binaries/Android/Dominonline-arm64.apk` have identical SHA-256 |
| Verification | `apksigner verify --verbose` PASS (v2 signature, one signer); `zipalign -c -P 16 4` PASS |

## Root cause and fix

The earlier report incorrectly attributed the Gradle failure to cFosSpeed or a general Windows loopback filter and recommended an endpoint-security exception. A minimal Java test isolated the failing operation: Java 21 `Selector.open()` failed with `UnixDomainSockets.connect: Invalid argument` when its AF_UNIX wakeup socket used the default AppData temporary directory. It succeeded when only the Java Unix-domain socket directory moved outside that subtree. The exact underlying reason Windows rejects that AppData socket path is **UNRESOLVED**; the evidence does not establish cFosSpeed as the cause.

`tools/prepare_master9_android.ps1` now creates `%USERPROFILE%\.gradle\dominonline-unix-sockets` and sets `JAVA_TOOL_OPTIONS=-Djdk.net.unixdomain.tmpdir="<that directory>"` only for the Turnkey/BuildCookRun process tree. The script restores the caller's `JAVA_TOOL_OPTIONS` and `PATH` in `finally`. Internal quotes are needed because the Windows user path contains a space. No global TEMP/TMP, Windows networking, firewall, WFP, Defender, cFosSpeed, registry, or JDK installation was changed. The optional `-ArchiveDirectory` guard prevents overwriting an existing build archive.

`-Djava.io.tmpdir` alone did not repair `Selector.open()`. `org.gradle.daemon=false` and `--no-daemon` can still start a single-use daemon when Gradle needs its JVM settings; the successful tests and APK build both reported one. The socket-directory override reaches that child process through `JAVA_TOOL_OPTIONS`.

## Previous working environment compared with this build

Prior successful build records exist at `Saved/AndroidTestBuild/Hotfix/BuildResult.json` (2026-10-11, exit 0) and `Saved/AndroidSmoke_20261017/BuildResult.json` (2026-10-17, exit 0), with archived APKs in their respective `Archive` folders. Both `BuildCookPackage.stdout.log` files show successful Gradle 8.13 runs, and each APK's `META-INF/com/android/build/gradle/app-metadata.properties` records Android Gradle Plugin **8.13.0**. Their scripts selected Android OpenJDK **17.0.14** and applied a local `PipeImpl` class patch to force TCP loopback; the Oct 11 toolchain audit records UE **5.8.3**, SDK **36**, and NDK **27.2.12479018 / r27c**. Previous APK success already depended on a process-local Java socket workaround. It was not evidence that unmodified Java 21 AF_UNIX selector sockets worked on this host.

This build used Microsoft OpenJDK **21.0.12.1** with the narrower socket-directory property and no class patch. Generated Android files selected Gradle **8.13**, Android Gradle Plugin **8.13.0**, `org.gradle.daemon=false`, and `org.gradle.jvmargs=-XX:MaxHeapSize=4096m -Xmx9216m`. `GRADLE_USER_HOME` was unset, so Gradle used its normal user home. Both Microsoft and Temurin JDK 21 reproduced the failure before the property was applied; changing the JDK distribution alone was not a fix.

## Validation

| Check | Result | Evidence |
|---|---|---|
| Minimal Java selector under default AppData temp | FAIL, expected reproduction | `UnixDomainSockets.connect: Invalid argument` |
| Minimal Java selector with private socket directory | PASS | `Selector.open()` completed without host changes |
| Empty Gradle 8.13 project with Java 21 and property | PASS | `help --offline --no-daemon`: `BUILD SUCCESSFUL in 3s`; single-use daemon completed |
| Windows PowerShell 5.1 script parse/preview | PASS | `prepare_master9_android.ps1` preview completed without building |
| Android staging isolation preflight | PASS | `tools/tests/test_master94_android_isolation.ps1`: 23/23 under Windows PowerShell 5.1 and during build |
| Android SDK/NDK Turnkey verification | PASS | SDK valid; NDK r27c verified before BuildCookRun |
| Unreal cook/stage/pak and Gradle assembly | PASS | Gradle 80/80 actionable tasks executed; APK assembled and archived |
| APK signing and alignment | PASS | `apksigner` and 16 KiB page alignment check returned 0 |
| Device installation, launch, input, render, reconnection | NOT TESTED | Installation/launch was not authorized |

The preflight pinned Android Development to the staging Worker `https://dominonline-multiplayer-staging.poslandika.workers.dev`, Supabase project `hlqwjmijgnodkrzsabpm`, and separate Android Keystore/SharedPreferences staging session namespaces. The staged Android `AndroidGame.ini` inside `Dominonline-Android_ASTC.pak` was extracted and confirmed to contain `Environment=Staging` and that exact HTTPS origin, with no production Supabase project reference. The APK's `assets/main.obb.png` has the same SHA-256 as the generated Android asset. Native account and endpoint checks are covered by the 23 static preflight assertions. Live Android sign-in and network behavior remain **NOT TESTED**.

## Warnings and limits

Gradle emitted nonfatal warnings about a duplicate `PROPERTY_COMPAT_ALLOW_RESTRICTED_RESIZABILITY` manifest entry, SDK XML version 4 versus a parser that understands version 3, deprecated Java APIs, and Gradle features incompatible with a future Gradle 9. These did not prevent this Gradle 8.13 build. The APK manifest declares Internet and network-state permissions, portrait orientation, and an existing `com.android.vending.BILLING` permission; no billing setting or feature was activated during this task. HONOR Magic5 Pro touch dragging, P0 preview, visuals, scaling, lifecycle, and reconnection require a separately authorized installation and device test. Four-client independent-network gameplay also remains **NOT TESTED**.

The complete UAT log is at `%APPDATA%\Unreal Engine\AutomationTool\Logs\C+Program+Files+Epic+Games+UE_5.8\Log.txt`. The archived APK is the handoff artifact; the generated install/uninstall batch files were **not** run. Production, pilot, Cloudflare, Supabase, billing, and Android device state were not modified.

One temporary, non-secret config extraction remains at `C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\Saved\Master9\ApkValidationRetry3\Dominonline\Config\Android\AndroidGame.ini`. UnrealPak interpreted a relative validation output path from its executable directory. Automatic approval review blocked its removal; no Engine executable or configuration was edited.
