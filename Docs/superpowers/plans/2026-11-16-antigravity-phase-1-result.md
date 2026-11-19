# Antigravity — Faza 1 İcra Paketi Hesabatı (Oxuma Rejimi)

**Tarix:** 2026-11-18  
**İş qovluğu (workspace):** `D:\Games\Unreal Projects\Dominonline` (köhnə layihə qalığı: `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline`)  
**Əsas plan sənədləri:** [2026-11-16-audit-roadmap.md](2026-11-16-audit-roadmap.md), [2026-11-16-antigravity-audit.md](2026-11-16-antigravity-audit.md)  
**Rejim və sərhəd:** Yalnız oxuma rejimində inventar və asılılıq yoxlaması aparılıb. Mövcud mənbə kodu, `.uproject`, `.ps1`, `Content/`, `Saved/`, köhnə `.md` faylları dəyişdirilməyib, silinməyib və köçürülməyib; `git commit` və `git push` edilməyib.

---

## 0. Başlanğıc Git Statusu

**Yoxlama komandası:**
```powershell
Set-Location 'D:\Games\Unreal Projects\Dominonline'
git status --short --branch
```

**Faktiki nəticə:**
- Aktiv branch: `## master...origin/master`
- İzlənən (tracked) fayllarda **heç bir dəyişiklik (modified / staged)** yoxdur.
- İzlənməyən (`??`) girişlər:
  - `?? .claude/`
  - `?? .wrangler/`
  - `?? ArtSource/Blender/Scripts/__pycache__/`
  - `?? Content/Polyphoria/`
  - `?? Docs/superpowers/plans/2026-11-16-antigravity-audit.md`
  - `?? Docs/superpowers/plans/2026-11-16-antigravity-launch-prompt.md`
  - `?? Docs/superpowers/plans/2026-11-16-audit-roadmap.md`
  - `?? c1.bat`
  - `?? c1.ps1`
  - `?? c2.bat`
  - `?? c2.ps1`
  - `?? tools/__pycache__/`

---

## 1. `Content/Polyphoria` və Hər İki Diskdəki `Saved` Qovluqlarının İnventarı

### 1.1. `D:\Games\Unreal Projects\Dominonline\Content\Polyphoria`

**Yoxlama komandası:** PowerShell `Get-ChildItem -Recurse -File` və `Group-Object Extension`.

| Yol | Fayl sayı | Həcm (MB) | Həcm (Bayt) | Təsnifat |
|---|---:|---:|---:|---|
| `Content/Polyphoria` (ümumi) | **363** | **1,031.12** | **1,081,210,849** | **Arxiv namizədi** |
| └─ `Content/Polyphoria/Polyphoria/Base` | 213 | 433.73 | — | Arxiv namizədi |
| └─ `Content/Polyphoria/Polyphoria/Paladin` | 150 | 597.40 | — | Arxiv namizədi |

- **Fayl növləri:** 362 ədəd `.uasset` (1,031.01 MB) + 1 ədəd `.umap` (0.11 MB).
- **Qeyd:** Qovluq Git tərəfindən izlənmir (`?? Content/Polyphoria/`).

---

### 1.2. `D:\Games\Unreal Projects\Dominonline\Saved`

**Ümumi ölçü:** **99,354 fayl**, **30,870,735,442 bayt (29,440.63 MB / ~28.75 GB)**.

#### A) Saxlanmalı — Aktiv beta paketləri, cari stage/cook və yerli konfiqurasiya/sessiya (~2,272.77 MB / ~2.22 GB)

| Yol (`D:\...\Saved\...`) | Fayl sayı | Həcm (MB) | Son dəyişiklik | Status / Səbəb |
|---|---:|---:|---|---|
| `Beta\20261116T103656Z-4ca7013da9574b5392fe9bab08a4af2d` | 10 | 1,017.02 | 2026-11-16 14:40 | **SAXLANMALI** — Ən son aktiv Shipping beta paketi (`Dominonline-Android-Shipping-upload-signed.aab` 216.92 MB, `Dominonline-Android-Shipping.aab` 216.92 MB, `..._universal.apk` 144.71 MB, `...-arm64.apk` 134.57 MB) |
| `Beta\20261116T084416Z-d875dfba7a3141a6a5ea587010bec9f3` | 10 | 1,017.01 | 2026-11-16 12:47 | **SAXLANMALI (ehtiyat)** — Eyni günün əvvəlki Shipping beta buraxılışı (rollback ehtiyatı) |
| `StagedBuilds\Android_ASTC` | 14 | 79.98 | 2026-11-16 14:38 | **SAXLANMALI** — Cari Android ASTC stage qovluğu |
| `StagedBuilds\Android_ASTC.obb` | 1 | 79.52 | 2026-11-16 14:38 | **SAXLANMALI** — Cari Android ASTC OBB paketi |
| `Cooked\Android_ASTC` | 44 | 53.39 | 2026-11-07 14:07 | **SAXLANMALI** — Son Android ASTC cook nəticəsi |
| `Shaders` | 16 | 23.89 | 2026-11-07 14:07 | **SAXLANMALI** — Aktiv shader keşi |
| `Autosaves` | 7 | 1.74 | 2026-10-28 01:21 | **SAXLANMALI** — Editor autosave |
| `Config` | 19 | 0.22 | 2026-10-28..11-16 | **SAXLANMALI** — `WindowsEditor`, `CrashReportClient`, `WorldState`, `ConsoleHistory.ini` |
| `Accounts\Session.dpapi` | 1 | 0.00 (280 B) | 2026-11-04 15:54 | **SAXLANMALI** — Şifrələnmiş yerli hesab sessiya faylı |

> **SaveGame (`.sav`) yoxlaması:** Hər iki diskdə (`D:\...\Saved` və `C:\...\Saved`) `*.sav` axtarışı **0 ədəd `.sav` faylı** qaytardı. Lokal oyun vəziyyəti/sessiya izi yalnız `Saved\Accounts\Session.dpapi` (280 bayt) və `Saved\Config\` daxilindədir.

#### B) Saxlanmalı — Aktiv sınaq sübutları və reproduksiya logları (205.02 MB)

| Yol (`D:\...\Saved\...`) | Fayl sayı | Həcm (MB) | Son dəyişiklik | Status / Səbəb |
|---|---:|---:|---|---|
| `Logs` | 263 | 79.25 | 2026-11-16 14:38 | **SAXLANMALI** — Ən son runtime və build/cook logları |
| `Automation` | 310 | 25.10 | 2026-11-16 14:36 | **SAXLANMALI** — Avtomatlaşdırılmış test hesabatları (`index.json`) |
| `Master10_8_UnifiedTheme` | 95 | 42.48 | 2026-10-31 02:59 | **SAXLANMALI (sübut)** — `VISUAL3D_SPRINT3_REPORT.md` tərəfindən istinad olunur |
| `TableProps` | 35 | 36.58 | 2026-11-04 00:25 | **SAXLANMALI (sübut)** — Son masa əşyaları sprint sübutu |
| `TablePropsB` | 13 | 0.09 | 2026-11-03 15:38 | **SAXLANMALI (sübut)** — Faza B yük/şəbəkə sübutu |
| `Visual3D_Sprint3` | 73 | 7.13 | 2026-11-02 17:22 | **SAXLANMALI (sübut)** — `VISUAL3D_SPRINT3_REPORT.md` və `CODEX_SPRINT4_REPORT.md` logları |
| `Social` | 70 | 6.37 | 2026-11-04 13:52 | **SAXLANMALI (sübut)** — `CODEX_SOCIAL_REPORT.md` sübutları |
| `StoreAssets` | 7 | 5.83 | 2026-11-07 15:16 | **SAXLANMALI (sübut)** — `ADS_PLAN.md` / `GOOGLE_PLAY_BETA_CHECKLIST.md` mağaza ekran şəkilləri |
| `CombinedCheck` | 4 | 1.06 | 2026-11-01 12:40 | **SAXLANMALI (sübut)** — `AUDIT_2026-11-01_POST_SPRINT.md` 27/27 test logu |
| `MaterialStats` | 39 | 1.03 | 2026-11-07 14:22 | **SAXLANMALI (sübut)** — Son material statistikası |
| `Features2026` | 6 | 0.10 | 2026-11-04 02:13 | **SAXLANMALI (sübut)** — `FEATURES_2026_11_REPORT.md` sübutu |

#### C) Arxiv və təmizlik namizədləri (~26,962.84 MB / ~26.33 GB)

1. **Köhnə `Saved\Beta` buraxılışları (2,306.53 MB):**
   - `Beta\20261103T050929Z-e486259184d649e195332c6c283f46f2` — 12 fayl, **1,289.11 MB** (2026-11-03, köhnə AAB/APK nüsxələri)
   - `Beta\20261107T111053Z-f00a1ecc1417413e8bdf78c7472a4d0d` — 10 fayl, **1,017.02 MB** (2026-11-07, köhnə AAB/APK nüsxələri)
   - 3 ədəd uğursuz/kiçik 2–3 noyabr `Beta\20261102T...` qovluğu — cəmi 6 fayl, **0.40 MB**
2. **Köhnə Android Development APK/OBB və simvol qovluqları (16,324.16 MB / ~15.94 GB):**
   - `AndroidTestBuild` (495 fayl, **2,490.05 MB** — daxilində 5 köhnə APK)
   - `ArchivedBuilds` (22 fayl, **2,457.21 MB** — 4 köhnə APK + 1 köhnə `.obb`)
   - `Master10_3` (154 fayl, **1,955.94 MB** — 3 APK), `Master10_5` (40 fayl, **1,290.14 MB** — 2 APK), `PlayerHostedAndroidBuild` (22 fayl, **791.49 MB** — 2 APK)
   - `Master10_7_TranslucentMenu` (47 fayl, **661.86 MB**), `AutonomousPerfection` (31 fayl, **653.10 MB**), `Master10_6_MobileLightingBalance` (45 fayl, **652.55 MB**), `AdsTest` (7 fayl, **649.50 MB**, 2026-11-07 Development APK 206.41 MB + simvollar)
   - `Master9` (**646.50 MB**), `MenuBlackTransparency` (**645.54 MB**), `Master10_1` (**643.45 MB**), `Master95` (**643.43 MB**), `Master9_8` (**642.17 MB**), `AndroidSmoke_20261017` (**628.00 MB**), `AndroidPhysicalTest_20261014_145200` (**614.63 MB**)
   - Köhnə non-ASTC qovluqları: `StagedBuilds\Android` (22 fayl, **152.76 MB**), `StagedBuilds\Android.obb` (**63.23 MB**), `Cooked\Android` (44 fayl, **42.61 MB**)
3. **Shader debug keşi və köhnə oktyabr/noyabr validation/render qovluqları (~8,332.15 MB):**
   - `ShaderDebugInfo` (81,525 fayl, **1,932.27 MB**, 2026-10-28) — təkbaşına ~81.5 min xırda fayl tutur
   - `Validation` (3,878 fayl, **1,587.84 MB** — oktyabr vizual testləri + 2 köhnə `.obb`)
   - `GAME002B` (1,484 fayl, **1,459.05 MB**), `Master10_2` (1,410 fayl, **755.45 MB**)
   - `UsabilityValidation` (320 fayl, **538.93 MB** — daxilində 4 ədəd 121.38 MB-lıq `CachedAssetRegistry` dublikatı = 485.52 MB)
   - `TablePropsVerify` (286 fayl, **480.05 MB**), `Master8` (**267.96 MB**), `Master10_0` (**257.87 MB**), `Crashes` (243 fayl, **132.88 MB**), `Visual3D_Sprint2` (**130.97 MB**), `Master7` (**100.91 MB**)
   - `PremiumVisual4` (66.14 MB), `PhaseBHeroChairs` (64.66 MB), `Master6` (54.47 MB), `PhaseBHeroWalnut` (42.40 MB), `Master5` (42.02 MB), `Visual3D_Sprint` (38.10 MB), `P0DragPreview` (33.68 MB), `GoogleSignin` (26.73 MB), `DedicatedServerValidation` (20.81 MB), `Master10_5_ExposureHotfix` (20.53 MB), `BrandingValidation` (18.17 MB), `StitchFonts` (17.21 MB), `PhaseBCafeAudit` (15.72 MB), `MasterFix001` (13.55 MB), `PaletteValidation` (13.08 MB), `FriendRoomsValidation` (10.98 MB) və 37 ədəd <10 MB-lıq oktyabr validation/menu qovluğu (~105.7 MB)
   - `Saved` kökündə qalan 48 ədəd `.tmp` faylı (~52.50 MB, 5–6 oktyabr), 26 ədəd köhnə `.png` (~29.4 MB), 2 `.json` (`FabAudit.json`, `SittingPeopleAudit.json`), 3 `.py` skripti və `Untitled_1.umap` (0.01 MB) + 6 boş qovluq (`CameraValidation`, `TestAccountProvisioning`, `Tests`, `Interchange`, `TournamentServer`, `Collections`).

> **Qeyd:** Köhnə sprint hesabatlarında (`GAME002B_RENDERED_QA.md`, `CODEX_SPRINT4_REPORT.md`, `VISUAL3D_SPRINT3_REPORT.md` və s.) `Saved\Master10_2\`, `Saved\GAME002B\` və `Saved\Validation\` qovluqlarına linklər var. Onları tam silməzdən əvvəl layihədən kənar arxivə çıxarmaq və ya tarixi sübutları ayrıca qorumaq tövsiyə olunur.

---

### 1.3. `C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Saved`

**Ümumi ölçü:** **59 fayl**, **675,557,984 bayt (644.26 MB)**. Aktiv beta paketi və `.sav` faylı yoxdur.

| Alt-qovluq | Fayl sayı | Həcm (MB) | Həcm (Bayt) | Son dəyişiklik | Təsnifat / İzah |
|---|---:|---:|---:|---|---|
| `Master10_5_ExposureHotfix\AndroidDevelopment_20261023T135756Z` | 6 | 643.38 | 674,636,472 | 2026-10-23 18:04 | **Arxiv namizədi** — Köhnə Development APK (`Dominonline-arm64.apk` 200.81 MB) + `libUnreal.so` (442.57 MB) + 4 `.bat`/`.sha256` faylı |
| `ShaderDebugInfo` | 17 | 0.80 | 836,596 | 2026-10-19 16:38 | **Təmizlik namizədi** — `WorldGridMaterial` üçün OpenGL/Vulkan Android shader debug faylları |
| `CodexSprint3Scratch` | 36 | 0.08 | 84,916 | 2026-11-01..02 | **Arxiv namizədi** — Sprint 3/4 müvəqqəti `.ps1`, `.py`, `.patch` skriptləri |

---

## 2. `Content/Polyphoria` Unreal Asset İstinadlarının Yoxlanması

**Yoxlama üsulu və komandaları:**
1. `Source/`, `Config/` və `Plugins/` qovluqlarında mətn axtarışı (`Select-String -Pattern 'Polyphoria' -SimpleMatch`).
2. Nəzarət yoxlaması (`Content/Polyphoria`-dakı 3 nümunə `.uasset` faylında `/Game/Polyphoria` sətirinin binary cədvəldən oxunması) + `Content/Polyphoria`-dan kənardakı **bütün 296 ədəd** `.uasset`/`.umap` faylında `Polyphoria` və `Paladin` sözlərinin binary ad cədvəli (Name Table) üzrə skanı.
3. Layihədəki bütün `*AssetRegistry*.bin` fayllarında `Polyphoria` varlığının yoxlanması.

**Faktiki nəticələr:**
- `Source/`, `Config/`, `Plugins/` daxilində `Polyphoria` istinadı: **0 uyğunluq**.
- Nəzarət testi (3 Polyphoria `.uasset` faylı): `/Game/Polyphoria` üzrə **8 uyğunluq** (binary Name Table skanının işlədiyini sübut edir).
- `Content/` daxilində `Polyphoria`-dan kənar **296 ədəd** `.uasset` və `.umap` faylı: `Polyphoria` üzrə **0 uyğunluq**, `Paladin` üzrə **0 uyğunluq** — **heç bir sərt (hard) və ya yumşaq (soft) asset istinadı tapılmadı**.
- **Cooked `AssetRegistry.bin` yoxlaması:**
  - `Saved\Cooked\Android_ASTC\Dominonline\AssetRegistry.bin` (0.23 MB, 2026-11-07) — `ContainsPolyphoria = False`
  - `Saved\Cooked\Android_ASTC\Dominonline\Metadata\DevelopmentAssetRegistry.bin` (0.62 MB, 2026-11-07) — `ContainsPolyphoria = False`
  - `Saved\Cooked\Android\Dominonline\AssetRegistry.bin` (0.21 MB) və `DevelopmentAssetRegistry.bin` (0.57 MB) — `ContainsPolyphoria = False`
  - `Intermediate\CachedAssetRegistryDiscovery.bin` (0.29 MB) — `ContainsPolyphoria = False`
- **Editor keşi:** Yalnız `Intermediate\CachedAssetRegistry\CachedAssetRegistry_0_B3274D8D45083F37E8115D95A0064C99.bin` (121.42 MB, 2026-11-07) və köhnə `Saved\UsabilityValidation\Network2\User0..3` keşlərində `Polyphoria` var (qovluq `Content/` altında yerləşdiyinə görə Editor skaneri tərəfindən indekslənib).

**Açıq qalan boşluq:** Bu oxuma sessiyasında canlı Unreal Editor GUI pəncərəsində **Reference Viewer** açılmayıb. Lakin `.uasset`/`.umap` binary Name Table skanı və cooked `AssetRegistry.bin` yoxlaması xarici asılılıq olmadığını yüksək əminliklə göstərir.

---

## 3. `Dominonline.uproject` Editor Plugin Asılılıqlarının Yoxlanması

`Dominonline.uproject` daxilində aktiv olan **11 plugin** `C:\Program Files\Epic Games\UE_5.8\Engine\Plugins\...` və `Plugins\DominoDevQA\DominoDevQA.uplugin` üzrə yoxlanılıb; bütün layihə (`Source/`, `Config/`, `Plugins/`, 296 qeyri-Polyphoria `Content/` faylı) üzrə istinadları axtarılıb.

| Plugin adı | Növ / Modul tipləri | `.uplugin` asılılıqları | Layihədə istifadə sübutu | Qərar və Faza 2 sınağı |
|---|---|---|---|---|
| `DominoDevQA` | Project (`RuntimeNoCommandlet`, yalnız `Development`, `Game`/`Editor`) | Yoxdur | **716 uyğunluq.** `DominoAutonomousPerfectionTest.cpp` (812–841) `.uproject`-də bu plugin-i yoxlayır | **SAXLANMALI** (toxunulmur) |
| `AESGCMHandlerComponent` | Engine Runtime (`Runtime`) | `PlatformCrypto` | **4 uyğunluq.** `DominonlineTransport.Build.cs` və `DominonlineTransport.cpp` birbaşa `#include` edir | **SAXLANMALI** (toxunulmur) |
| `ModelingToolsEditorMode` | Engine Editor (`Editor`, `TargetAllowList: ["Editor"]`) | `MeshModelingToolset`, `MeshModelingToolsetExp`, `MeshLODToolset`, `ToolPresets`, `StylusInput` | `Source`/`Config`/`Content` daxilində **0 uyğunluq** (standart Editor modelləşdirmə aləti) | **SAXLANMALI (ixtiyari)** — yalnız Editor-dur, performans problem yaratmırsa qala bilər |
| `AllToolsets` | Engine Experimental (modulsuz meta-plugin) | **21 plugin-i qoşur:** `AIModuleToolset`, `AnimationAssistantToolset`, `AutomationTestToolset`, `ConfigSettingsToolset`, `ConversationToolset`, `DataRegistryToolset`, `DataflowAgent`, `EditorToolset`, `GameFeaturesToolset`, `GameplayTagsToolset`, `GASToolsets`, `MCPClientToolset`, `NiagaraToolsets`, `PCGToolset`, `PhysicsToolsets`, `PluginToolset`, `SemanticSearchToolset`, `SlateInspectorToolset`, **`StateTreeToolset`**, `UMGToolSet`, `WorldConditionsToolset` | **0 uyğunluq.** `AUDIT_2026-11-01_POST_SPRINT.md` T1-də qeyd olunan **`StateTreeToolset` Python plugin xətasının** birbaşa səbəbidir | **DEAKTİV NAMİZƏDİ (Qrup 1)** — digər toolset-lərlə birlikdə söndürülməlidir |
| `AIAssistant` | Engine Experimental (`Editor`) | `PythonScriptPlugin`, `EditorScriptingUtilities`, `ToolsetRegistry` | **0 uyğunluq** | **DEAKTİV NAMİZƏDİ (Qrup 1)** |
| `AnimationAssistantToolset` | Engine Experimental (`Editor`) | `ControlRig`, `ToolsetRegistry`, `LevelSequenceEditor`, `SequencerScripting` | **0 uyğunluq** | **DEAKTİV NAMİZƏDİ (Qrup 1)** |
| `AIModuleToolset` | Engine Experimental (`Editor`) | `ToolsetRegistry` | **0 uyğunluq** | **DEAKTİV NAMİZƏDİ (Qrup 1)** |
| `MCPClientToolset` | Engine Experimental (`Editor`) | `ToolsetRegistry` | **0 uyğunluq** | **DEAKTİV NAMİZƏDİ (Qrup 1)** |
| `Terminal` | Engine Experimental (`Editor`, `TerminalTests`) | Yoxdur | **0 plugin uyğunluğu** (`Source/`-dakı 32 hit `TerminalOffset` və `TerminalFailuresCannotRetry` domino məntiqinə aiddir) | **DEAKTİV NAMİZƏDİ (Qrup 1)** |
| `ModelContextProtocol` | Engine Experimental (**2 `Runtime`** + 1 `Editor` + 3 test modulu) | `EngineAssetDefinitions`, `ToolsetRegistry` | **0 uyğunluq.** `.uproject`-də `TargetAllowList` olmadığı üçün `Runtime` modulları paketi böyüdə bilər | **DEAKTİV NAMİZƏDİ (Qrup 2)** |
| `GameplayBehaviors` | Engine Experimental (**`Runtime`** + `UncookedOnly` + `Editor`) | `GameplayAbilities` | **0 uyğunluq.** `GameplayAbilities` və `Runtime` modulunu yükləyir | **DEAKTİV NAMİZƏDİ (Qrup 2)** |

**Qrup 1 və Qrup 2 üçün tələb olunan Faza 2 sınaqları:**
- Hər qrup `.uproject`-də deaktiv edildikdən sonra:
  1. Unreal Editor açılışı (`StateTreeToolset` Python xətasının loglardan itməsi, açılış vaxtı və RAM).
  2. `DominonlineEditor Win64 Development` C++ build (PCH/compile xətası olmaması).
  3. Əsas avtomatlaşdırılmış testlər (`Dominonline.AutonomousPerfection` daxil).
  4. `Android_ASTC` cook / stage yoxlaması.

---

## 4. `c1.ps1` / `c2.ps1` Sintaksis Yoxlaması və Tarixi Sənədlərin Arxiv Partiyası

### 4.1. `c1.ps1` və `c2.ps1` PowerShell Parser Yoxlaması (İcrasız)

**Yoxlama komandası:**
```powershell
[System.Management.Automation.Language.Parser]::ParseFile($fullPath, [ref]$tokens, [ref]$errors)
$ast.FindAll({ param($n) $n -is [System.Management.Automation.Language.CommandAst] }, $true)
```

**Faktiki nəticə:**
- Hər iki faylda (`c1.ps1` və `c2.ps1`, hər biri 15 sətir) **1-ci sətirdə ```` ```powershell ````** və **15-ci sətirdə ```` ``` ````** Markdown kod hasarları mövcuddur (`c1.bat` və `c2.bat` bu `.ps1` fayllarını `-ExecutionPolicy Bypass -File` ilə çağırır).
- `Parser::ParseFile` xəta sayı `0` qaytarır, **lakin** AST təhlili göstərir ki, PowerShell backtick (`` ` ``) simvolunu escape kimi qəbul etdiyi üçün 1-ci və 15-ci sətirlər əmr çağırışı kimi parse olunur:
  - Sətir 1: `CommandName = '`powershell'` (`Extent = '```powershell'`)
  - Sətir 15: `CommandName = '``'` (`Extent = '```'`)
- Bu, skriptlər icra olunanda 1-ci və 15-ci sətirlərdə `CommandNotFoundException` xətası yaradır.
- **Təmizlənmiş halda yoxlama:** Markdown hasarları çıxarıldıqda `Parser::ParseInput` `errors.Count = 0` qaytarır və AST-də yalnız düzgün komandalar qalır (`Test-Path`, `New-Item`, `Out-Null`, `Set-Location`, `Write-Host`, `codex`).

---

### 4.2. Kökdəki Tarixi Sprint Sənədlərindən İlk Arxiv Partiyası və Düzəlməli Linklər

**Ümumi vəziyyət:** Layihə kökündə **164 ədəd `.md`** faylı var (`Source/`, `Config/`, `Docs/`, `tools/` daxilindən kökdəki `.md`-lərə **28 istinad**, kökdəki `.md`-lərin öz aralarında **206 sətir istinad** və **191 nisbi Markdown linki** aşkarlanıb).

#### Kökdə saxlanmalı (ilk partiyada köçürülməməli) əsas sənədlər
- Kod/konfiqurasiya istinadlı aktiv sənədlər: `ADS_PLAN.md`, `CODEX_ADS_PROMPT.md`, `CODEX_ADS_REPORT.md`, `CODEX_SOCIAL_PROMPT.md`, `CODEX_SOCIAL_REPORT.md`
- Yol xəritəsi və cari audit istinadlı sənədlər: `MOCAP_AND_CUSTOM_AUDIO_PLAN.md`, `SPECTATOR_DESIGN.md`, `GOOGLE_PLAY_BETA_CHECKLIST.md`, `AUDIT_2026-11-01_POST_SPRINT.md`, `THIRD_PARTY_ASSET_CREDITS.md`, `ROADMAP.md`, `BLENDER_PIPELINE.md`, `TABLE_PROPS_V1.md`, `TABLE_PROPS_B_REPORT.md`, `TABLE_PROPS_VERIFY_REPORT.md`
- Alət (`tools/run_master99_live_verification.ps1:9` və `tools/tests/verify_master99_tools.ps1:107`) istinadlı: `MASTER_9_9_LIVE_VERIFICATION_REPORT.md`
- `Docs/` altından istinad olunanlar: `MASTER_10_5_STITCH_NETWORK_REPORT.md`, `MASTER_10_5_EXPOSURE_HOTFIX_REPORT.md`, `ANDROID_HOTFIX_SPRINT_REPORT.md`, `MASTER_10_7_TRANSLUCENT_MENU_REPORT.md`

#### Təklif olunan İlk Arxiv Partiyası (`Docs/Archive/` altına — cəmi 67 fayl, 2 qapalı klaster)
Heç bir aktiv kod, `tools/` skripti və ya `Docs/superpowers/` planı bu fayllara istinad etmir:
1. **Partiya 1A — Phase 56 / Phase 7 / Phase 8 / Phase 9 seriyası (30 fayl):**
   - `PHASE56_57_6_INITIAL_AUDIT.md`, `PHASE7_MASTER_FINAL_REPORT.md`, `PHASE7A_*`..`PHASE7D_*` (8 fayl), `PHASE7E_8F_MASTER_REPORT.md`, `PHASE7E_*`..`PHASE7H_*` (4 fayl), `PHASE8A_*`..`PHASE8F_*` (6 fayl), `PHASE9_MASTER_REPORT.md`, `PHASE9A_*`..`PHASE9H_*` (8 fayl).
2. **Partiya 1B — GAME001 / GAME002 / GAME002B / GAME003 və QA001 seriyası (37 fayl):**
   - `GAME001_DEV_PREVIEW_REPORT.md`, `GAME002_*` (10 fayl), `GAME002B_*` (12 fayl), `GAME003_INITIAL_13_POINT_REPORT.md`, `QA001_*` (13 fayl).

#### Köçürüləndə düzəlməli olan nisbi linklər
1. **Mütləq düzəldilməli (5 link `GAME002B_RENDERED_QA.md` daxilində):**  
   Fayl `Docs/Archive/` altına köçürüləndə `Saved/...` linkləri `../../Saved/...` olmalıdır:
   - `[manifest](Saved/GAME002B/Rendered_20261016_195750/manifest.md)` → `[manifest](../../Saved/GAME002B/Rendered_20261016_195750/manifest.md)`
   - `[inventory](Saved/GAME002B/Rendered_20261016_195750/inventory.json)` → `[inventory](../../Saved/GAME002B/Rendered_20261016_195750/inventory.json)`
   - `[1280×720 main menu](Saved/GAME002B/Rendered_20261016_195750/1280x720_00_MainMenu.png)` → `[1280×720 main menu](../../Saved/GAME002B/Rendered_20261016_195750/1280x720_00_MainMenu.png)`
   - `[1280×720 game settings](Saved/GAME002B/Rendered_20261016_195750/1280x720_05_InGameSettings.png)` → `[1280×720 game settings](../../Saved/GAME002B/Rendered_20261016_195750/1280x720_05_InGameSettings.png)`
   - `[1920×1080 level-up preview](Saved/GAME002B/Rendered_20261016_195750/1920x1080_09_LevelUp.png)` → `[1920×1080 level-up preview](../../Saved/GAME002B/Rendered_20261016_195750/1920x1080_09_LevelUp.png)`
2. **Klaster daxili (sibling) 43 nisbi link:**  
   `PHASE7E_8F_MASTER_REPORT.md` (10), `GAME002_*.md` (9), `GAME002B_MASTER_REPORT.md` (11) və `QA001_*.md` (13) fayllarındakı 43 nisbi link hədəfləri də eyni `Docs/Archive/` qovluğuna köçürüldüyü üçün düz qalır. (Əgər `Docs/Archive/` altında ayrı alt-qovluqlara bölünsə, `QA001_REWARDS_AND_SAVEGAME.md` → `GAME001_DEV_PREVIEW_REPORT.md` və `QA001_UI_TESTING.md` → `GAME002_RENDERED_VALIDATION.md` linkləri də uyğunlaşdırılmalıdır.)
3. **Sonrakı arxiv partiyaları üçün qeydə alınan linklər:**  
   `MASTER_*`, `PREMIUM_*` və `VISUAL*` faylları sonrakı partiyada köçürülərsə, `Docs/STITCH_ANDROID_UI.md:80,89` (`../MASTER_10_5_*.md`), `PREMIUM_GAMEPLAY_TABLE_1_REPORT.md` (`THIRD_PARTY_ASSET_CREDITS.md` və `Saved/...`), `PREMIUM_MENU_3_1_ART_REPORT.md` (`THIRD_PARTY_ASSET_CREDITS.md`, `ArtSource/...`, `Saved/...`), `MASTER_7_0_RECONNECTION_REPORT.md` (`Docs/UDP_RECONNECT_PROTOCOL_V1.md`) və `MASTER_9_1_STAGING_DEPLOYMENT_REPORT.md` (`Backend/...`) linkləri də yenilənməlidir.

---

## 5. Faza 2 Üçün Konkret Növbəti Addımlar (İcra Ardıcıllığı)

1. **Paket 2.1 — `Content/Polyphoria` kənar arxivlənməsi və cook sınağı:**
   - `Content/Polyphoria/` (1,031.12 MB) layihə xaricində ehtiyat arxivə köçürülsün (məs. `D:\Archive\Dominonline\Polyphoria`).
   - `Intermediate\CachedAssetRegistry` yenilənməsi + xəritə yüklənməsi + `Android_ASTC` cook/build sınağı keçirilsin.
2. **Paket 2.2 — Hər iki diskdə `Saved` təmizliyi:**
   - Saxlanmalı siyahı (`Beta\20261116T*`, `StagedBuilds\Android_ASTC*`, `Cooked\Android_ASTC`, `Shaders`, `Accounts`, `Config`, `Autosaves`, aktiv loglar/sübutlar) toxunulmaz qalsın.
   - `D:\...\Saved` üzrə köhnə Development APK-ları, köhnə `Beta\20261103`/`20261107`, `ShaderDebugInfo` (81.5 min fayl) və `C:\...\Saved\Master10_5_ExposureHotfix` + `ShaderDebugInfo` təsdiqli şəkildə arxivlənib/silinsin (potensial ~27 GB boş yer).
3. **Paket 2.3 — `c1.ps1`/`c2.ps1` düzəlişi və Partiya 1 sənədlərinin `Docs/Archive/` köçürülməsi:**
   - `c1.ps1` və `c2.ps1` fayllarından 1-ci və 15-ci sətirdəki ```` ```powershell ```` / ```` ``` ```` hasarları təmizlənsin və `Parser::ParseFile` ilə sıfır `CommandAst` xətası təsdiqlənsin.
   - Yuxarıdakı **67** `PHASE*`, `GAME*`, `QA001*` faylı `Docs/Archive/` altına köçürülsün və `GAME002B_RENDERED_QA.md`-dəki 5 `Saved/` linki `../../Saved/` kimi yenilənsin.
4. **Paket 2.4 — `Dominonline.uproject` plugin təmizliyi:**
   - Əvvəl **Qrup 1** (`AllToolsets`, `AIAssistant`, `AnimationAssistantToolset`, `AIModuleToolset`, `MCPClientToolset`, `Terminal`) söndürülsün → Editor açılışı (`StateTreeToolset` xətasının getməsi), build, test və Android cook yoxlanılsın.
   - Sonra **Qrup 2** (`ModelContextProtocol`, `GameplayBehaviors`) söndürülsün → eyni build, test və Android cook yoxlaması təkrarlansın.
