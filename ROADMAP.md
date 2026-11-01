# DOMİNO ONLİNE UNREAL — PROJECT RECOVERY / ROADMAP

> **2026-10-12 — Android Google Sign-In source integration complete; device validation pending.**
> Supabase browser OAuth with S256 PKCE is integrated through the existing account/session/profile pipeline. The portrait login keeps password registration and six-digit OTP and adds an official Google-marked `Google ilə davam et` action. Win64 Development Game and Editor builds pass; the offline Unreal regression suite is 120/120 PASS, the rendered Android-hotfix UI fixture is PASS, and the local Google profile migration contract is 5/5 PASS. UE 5.8.3 reports Android SDK r27c valid, while the callback manifest/engine routing was checked statically. The hosted migration, Google/Supabase dashboard allowlist, and a real phone round trip remain **PENDING PHYSICAL DEVICE VALIDATION**. No APK/AAB/OBB was generated, no protected visual/gameplay asset changed, and no commit or staging was performed. See `GOOGLE_SIGNIN_ANDROID_REPORT.md`.

> **2026-10-11 — Phase B / Sprint 1: CafeGameplay_V2 audit completed; implementation remains proposed.**
> Current verified HEAD is `168463d` (`feat: complete global visual palette overhaul v2`). The existing working tree has substantial unrelated dirty/untracked work. `PHASE_B_CAFE_VISUAL_AUDIT.md` records the current scene/asset inventory, native Unreal evidence, Android measurement limits and a narrowly scoped hero-walnut material sprint. Original art, felt, approved dominoes and gameplay are preserved. Android production readiness has not been established. Older dated readiness/checkpoint statements below remain historical records.

> **2026-10-06 — Final Max Visual pass, uncommitted: NOT READY FOR CHECKPOINT.**
> Four seated background patrons now use independent lightweight skeletal animation; main hand poses/tile alignment, glass geometry/material, pip contrast/dense-six separation and cafe fill lighting were refined. Build and the 69-test suite pass; final native evidence and the 37-point critique are in `FINAL_MAX_VISUAL_PASS.md`. Character expressions/hair, opaque tea appearance and low-resolution pip sampling remain visual quality blockers. Safe HEAD stays `20a9c70`; no staging or commit was performed. Exact project/art/source lists are in `FINAL_MAX_VISUAL_FILES.json`.


> Bu fayl layihənin “yaddaşı” kimi saxlanmalıdır.
> Məqsəd: son təhlükəsiz Git vəziyyətini, tamamlanan mərhələləri, hazırda görülən işi və gələcək planı bir yerdə saxlamaq.
>
> Qayda:
> - Tamamlanan işləri silmə — `[x]` ilə işarələ.
> - Hazırda gedən işi `[~]` kimi saxla.
> - Gələcək işi `[ ]` kimi saxla.
> - Hər uğurlu Git checkpoint-dən sonra bu fayldakı “Current Safe Baseline” və “Validation” bölmələrini yenilə.
> - Böyük yeni mərhələyə keçməzdən əvvəl Git checkpoint olmalıdır.
> - Compilation təkbaşına PASS sayılmır: build + real Unreal Automation + `git diff --check` tələb olunur.

---

## 1. PROJECT

- Project: `Dominonline`
- Engine: Unreal Engine 5.8.3
- Game: 4-player 101 Domino
- Primary target: əvvəl playable prototype, sonra mərhələli şəkildə production keyfiyyətinə keçid
- Teams:
  - Team A = Seat 0 + Seat 2
  - Team B = Seat 1 + Seat 3

---

## 2. AGENT / MODEL POLICY

Hər agent tapşırığında mütləq göstər:

- **Alət:** Codex və ya Antigravity
- **Tam model adı**
- **Effort:** Low / Medium / High

Cari praktika:

- Böyük development:
  - Antigravity — Gemini pro — High
  - və Codex — GPT-5.6 terra — High
- Kiçik Git checkpoint:
  - Antigravity — Gemini 3.1 Pro — Low
  - alternativ: Gemini 3,8 — low
- Codex limiti açılanda mürəkkəb C++/Unreal işi:
  - Codex — GPT-5.6 Sol — High

---

## 3. VALIDATION POLICY

Hər development mərhələsi:

1. Implementation
2. Build
3. Real Unreal Automation tests
4. `git diff --check`
5. Manual rendered check lazım olan vizual tasklarda ayrıca runtime yoxlama
6. Yalnız sonra Git checkpoint

Compilation təkbaşına PASS deyil.

---

## 4. GIT HISTORY / SAFE BASELINES

### [x] Core visible 3D prototype
Safe commit:
`7d526fd - feat: add visible 3d domino prototype`

Validation at that point:
- 27 PASSED / 0 FAILED

### [x] Playable runtime loop
Safe commit:
`81264cc - feat: finish minimum playable prototype runtime loop`

Validation:
- Build SUCCEEDED
- 28 PASSED / 0 FAILED
- `Dominonline.DominoPrototypeRuntime` PASSED

### [x] Prototype UX cleanup
Safe commit:
`4c0a47f - feat: improve playable prototype UX`

Validation:
- Build SUCCEEDED
- 29 PASSED / 0 FAILED

### [x] Remove unused default pawn
Safe commit:
`b1bc15a - fix: disable unused default pawn in prototype`

Validation:
- Build SUCCEEDED
- 29 PASSED / 0 FAILED
- `DefaultPawn_0` removed from runtime

### [x] VS COMPUTER prototype mode
Safe commit:
`4d37afa - feat: add vs computer prototype mode`

Validation:
- Build SUCCEEDED
- 30 PASSED / 0 FAILED
- 1 Human + 3 Bots playable
- Human private hand preserved
- Bot turns advance
- Table/camera/HUD visible
- Working tree was clean at checkpoint

### [x] Deterministic domino board layout
Safe commit:
`06694d7 - feat: add deterministic domino board layout`

Validation:
- Build SUCCEEDED
- 43 PASSED / 0 FAILED
- rendered VS COMPUTER board validation PASSED

### [x] Dual gameplay view architecture
Safe commit:
`5e611ac - feat: add dual gameplay view architecture`

Validation:
- Build SUCCEEDED
- 44 PASSED / 0 FAILED

### [x] Final Classic Table View visual system
Safe commit:
`9ef3b61 - feat: polish classic table gameplay view`

Validation:
- Build SUCCEEDED
- 45 PASSED / 0 FAILED
- rendered VS COMPUTER ClassicTable validation PASSED
- 18-tile board visual validation PASSED
- Classic -> Immersive -> Classic state preservation PASSED

### [x] 3D seated character system
Safe commit:
`d3ad950 - feat: add seated opponent character presentation`

Validation:
- Build SUCCEEDED
- 47 PASSED / 0 FAILED
- rendered Immersive validation PASS
- Left / Across / Right PASS
- ActiveTurn PASS
- duplicate actor test PASS
- Classic regression PASS

### [x] Immersive seated camera + left/right look
Safe commit:
`3e98140 - feat: add immersive seated camera look controls`

Validation:
- Build SUCCEEDED
- 47 PASSED / 0 FAILED
- Forward framing PASS
- A / LeftArrow PASS
- D / RightArrow PASS
- R recenter PASS
- MiddleMouse recenter PASS
- yaw clamp PASS
- Classic regression PASS
- duplicate actor validation PASS

### [x] Café environment and presentation
Safe commit:
`fecba73 - feat: add cafe environment presentation`

Validation:
- Build SUCCEEDED
- 48 PASSED / 0 FAILED
- CafeEnvironment PASS
- real PIE camera/input validation PASS
- Classic isolation PASS
- gameplay state preservation PASS
- café environment uses one shared non-replicated presentation instance

### [x] Main menu navigation presentation
Safe commit:
`cc6b79b - feat: add main menu navigation presentation`

Validation:
- Build SUCCEEDED
- 49 PASSED / 0 FAILED
- Main Menu startup PASS
- Play vs Computer PASS
- Host Game prototype PASS
- Join Game prototype PASS
- How to Play PASS
- Settings PASS
- Exit PASS
- rendered validation PASS

### [x] Final integration and visual polish
Safe commit:
`81c6212 - feat: finalize gameplay presentation polish`

Validation:
- Build SUCCEEDED
- 49 PASSED / 0 FAILED
- Main Menu PASS
- ClassicTable PASS
- ImmersiveSeated PASS
- Characters PASS
- Materials PASS
- Lighting PASS
- HUD PASS
- menu -> gameplay PASS
- Classic -> Immersive -> Classic PASS
- lifecycle/duplicate validation PASS
- 13-tile long-board validation PASS
- performance sanity PASS
- Visual Roadmap 8 / 8 COMPLETE

Current Safe Baseline:
`168463d - feat: complete global visual palette overhaul v2`

Verified on 2026-10-11. Audit applies to the existing dirty working tree on this HEAD; no new commit was created. Earlier baseline entries remain in the historical sections.

---

## 5. COMPLETED CORE SYSTEMS

### [x] Core 101 Domino Rules
- 28 tiles / 4 players / 7 tiles
- mandatory double cycle
- redeal rules
- move legality
- left/right choice
- mandatory play
- pass
- lock
- residual scoring
- lone `0|0 = 10`
- tie carry
- consecutive tie = MAX
- pending-tie immediate-lock prevention
- hand completion
- 101 set score
- exact 101 not required
- 101–0 = 2 match wins
- match target
- extension voting
- timers
- auto-pass
- timeout random legal move
- disconnect/reconnect state

### [x] Server-authoritative Gameplay
`ADominoGameMode` controls:
- match
- set
- hand
- deal
- turn
- move
- pass
- scoring
- extension vote
- connection state

### [x] Replication / Privacy
- `ADominoGameState`
- `ADominoPlayerState`
- `ADominoPlayerController`
- public replication
- public hand counts
- private exact hand owner-only
- seat anti-spoofing

### [x] Lobby
- Seats 0–3
- first-free human seat
- fifth player no gameplay seat
- pre-match leave frees seat
- active-match disconnect bot takeover
- 4-human path preserved

### [x] HUD / Prototype UX
- turn indicator
- score / set / target
- timer
- legal left/right feedback
- pass state
- extension vote
- private hand
- bot seat labels

### [x] VS COMPUTER
- one human can fill 3 remaining seats with bots
- existing weak bot behavior reused
- normal human multiplayer lobby remains valid

---

## 6. COMPLETED — BOARD LAYOUT

Status: `[x] COMPLETED`

Safe committed baseline remains:
`06694d7 - feat: add deterministic domino board layout`

Current board-layout work has already introduced / modified:

Modified:
- `Source/Dominonline/Domino3DPrototype.cpp`
- `Source/Dominonline/Domino3DPrototype.h`
- `Source/Dominonline/Domino3DPrototypeTest.cpp`
- `Source/Dominonline/DominoBoard.cpp`
- `Source/Dominonline/DominoBoard.h`
- `Source/Dominonline/DominoGameMode.cpp`
- `Source/Dominonline/DominoGameState.h`
- `Source/Dominonline/DominoReplicationTest.cpp`
- possibly `Source/Dominonline/DominoPlayerController.cpp` from visual/camera tuning

Added:
- `Source/Dominonline/DominoBoardLayout.cpp`
- `Source/Dominonline/DominoBoardLayout.h`
- `Source/Dominonline/DominoBoardLayoutTest.cpp`

What is already implemented in this worktree:

- deterministic visual history
- `PlacementSequence`
- `PlacementSide`
- left/right branch reconstruction
- deterministic board transform calculation
- doubles handled specially
- 90-degree boundary turns
- overlap checks
- full-set stress tests

Latest validation:
- Build SUCCEEDED
- 43 PASSED / 0 FAILED
- rendered VS COMPUTER board validation PASSED

Do NOT start Visual Quality until Board Layout is committed.
---

## 7. FUTURE ROADMAP

### [x] STAGE 3 — FINAL CLASSIC TABLE VIEW VISUAL SYSTEM
Status: `[x] COMPLETED`

Safe committed baseline:
`9ef3b61 - feat: polish classic table gameplay view`

Implemented in the working tree:
- elevated angled Classic camera composition with a useful full-table framing
- green felt surface, dark wooden base, warm wooden rails, and seat markers
- larger individual domino bodies with two readable halves
- procedural pip meshes, center dividers, recognizable doubles, and readable 90-degree turns
- enlarged local 3D hand with selected-tile lift and highlight
- premium separated HUD panels for score, turn/timer, opponents, hand, actions, and view switching
- opponent BOT status and public tile counts without private tile identities
- runtime-render automation coverage for an 18-tile Classic board and
  `ClassicTable -> ImmersiveSeated -> ClassicTable` state preservation

Validation:
- Build: SUCCEEDED (`DominonlineEditor Win64 Development`, reduced parallelism)
- Unreal Automation: 45 PASSED / 0 FAILED total
  - 44 core/product tests PASSED
  - `Dominonline.ClassicRenderedRuntime` PASSED in the rendered game client
- rendered VS COMPUTER ClassicTable validation PASSED on `/Game/Maps/GAME`
- Classic Table visual reference used for camera, table, domino, hand, seat, and HUD direction
- rendered 18-tile chain remained distinct, including doubles and 90-degree turns
- Classic -> Immersive -> Classic preserved board, hand, turn, timer, and scores

Goal:
- proper domino mesh
- real pip layout
- white/black variants
- materials
- selected/playable highlight
- table material
- simple café visual language

Recommended:
- Antigravity — GPT-6 Luna — High

Next planned stage:
`3D seated character system`

---

### [x] STAGE 4 — DUAL GAMEPLAY VIEW ARCHITECTURE

Status: `[x] COMPLETED`

Safe committed baseline:
`5e611ac - feat: add dual gameplay view architecture`

Implemented in the working tree:
- local-only `EDominoViewMode` with `ClassicTable` and `ImmersiveSeated`
- one shared authoritative gameplay backend; no GameMode/GameState/rules fork
- controller-owned local presentation choice, intentionally not replicated
- switchable camera rig with classic and seated prototype cameras
- stable board, hand, seat, opponent, and seated-look pivot anchors
- shared hand state rendered through mode-specific presentation transforms
- runtime switching through the temporary HUD button or the `V` key
- Blueprint-callable view selection seam for future settings/menu integration
- one new architecture automation test covering default/alternate modes,
  ownership, anchors, hand/board/timer/turn/score preservation, and switch-back

Validation:
- Build: SUCCEEDED (`DominonlineEditor Win64 Development`)
- Unreal Automation: 44 PASSED / 0 FAILED
- previous 43 tests preserved; `Dominonline.DominoViewMode` added and PASSED
- rendered runtime launched `/Game/Maps/GAME` and created the local HUD
- automated Windows UI capture could not enumerate the Unreal window, so a
  complete visual A/B inspection of both camera modes remains a checkpoint review item
- `git diff --check`: required before handoff

Visual references used for direction only (no final art implemented):
- Classic View
- Immersive View
- Main Menu

Next stage:
`Final Classic Table View visual system`

Final game should have TWO gameplay presentation modes using ONE shared gameplay backend.

#### View A — Classic / Table View
- angled / top-down table view
- clear domino chain
- local hand
- score / timer / turn UI
- best default for mobile usability

#### View B — Immersive / Seated 3D View
- player feels seated at table
- 3 real 3D characters visible:
  - left opponent
  - across opponent
  - right opponent
- player can look left/right
- same gameplay state, board, hand, score, bots
- no duplicate gameplay logic

Recommended architecture:
`One Gameplay State`
→ Board
→ Hands
→ Players
→ Presentation Modes:
  - `Table`
  - `Immersive`

Potential enum:
`EDominoViewMode::Table`
`EDominoViewMode::Immersive`

Recommended:
- Antigravity — GPT-6 Luna — High
- harder architecture/animation issues: GPT-6.0 Astra — High

---

### [x] STAGE 5 — 3D SEATED CHARACTER SYSTEM
Status: `[x] COMPLETED`
Implementation commit: `d3ad950 - feat: add seated opponent character presentation`

Implemented in the working tree:
- 3D seated character system architecture added
- `ADominoCharacterPresentation` implemented with static mesh placeholder
- Relative seat mapping (Left, Across, Right) logic added
- Characters spawn on view rig anchors and respect `LocalSeat` perspective
- View-mode-based visibility (hidden in ClassicTable, visible in ImmersiveSeated)
- Automation test added: `Dominonline.CharacterSeatMapping` and `CharacterLifecycle`

Validation:
- Build: SUCCEEDED
- 47 PASSED / 0 FAILED
- rendered Immersive validation PASS
- Left / Across / Right PASS
- ActiveTurn PASS
- duplicate actor test PASS
- Classic regression PASS

Need:
- optimized skeletal characters
- seated placement per seat
- idle
- thinking
- look-at-board
- play domino
- win/lose reactions

Avoid overly heavy character solution if Android is a target.

---

### [x] STAGE 6 — IMMERSIVE SEATED CAMERA + LEFT/RIGHT LOOK
Status: `[x] COMPLETED`
Implementation commit: `3e98140 - feat: add immersive seated camera look controls`

Implemented in the working tree:
- seated viewpoint adjusted to realistic human eye-level and pitch
- limited left/right look API added to PlayerController
- mouse drag and A/D keys for local look yaw, clamped to limits
- quick recenter via R key and Middle Mouse Button
- lighter HUD hiding non-local seat panels in immersive mode
- no camera clipping through characters/table
- zero-replication local input system
- ImmersiveLook input clamp and recenter logic tested in ClassicRenderedRuntime suite

Validation:
- Build: SUCCEEDED
- 47 PASSED / 0 FAILED
- Forward framing PASS
- A / LeftArrow PASS
- D / RightArrow PASS
- R recenter PASS
- MiddleMouse recenter PASS
- yaw clamp PASS
- Classic regression PASS
- duplicate actor validation PASS

---

### [x] STAGE 7 — CAFÉ ENVIRONMENT AND PRESENTATION
Status: `[x] COMPLETED`
Implementation commit: `fecba73 - feat: add cafe environment presentation`

Record:
- Build SUCCEEDED
- 48 PASSED / 0 FAILED
- CafeEnvironment PASS
- real PIE camera/input validation PASS
- Classic isolation PASS
- gameplay state preservation PASS
- café environment uses one shared non-replicated presentation instance

Target vibe:
- Azerbaijani tea-house / café
- wood
- green felt
- armudu tea glass
- warm lights
- rugs / cushions
- subtle city / Baku atmosphere
- props first, crowd/NPC polish later

Recommended:
- GPT-6 Luna — Medium/High

---

### [ ] STAGE 8 — REAL MULTIPLAYER SESSION
First:
- Host Game
- Find Games
- Join Game
- Leave
- Travel
- session lifecycle

Start with LAN/local.
Do not add EOS/Steam immediately.

Recommended:
- GPT-6.0 Astra — High
- or Codex — GPT-5.6 Sol — High

---

### [ ] STAGE 9 — REAL MULTI-CLIENT TEST
Test with 4 real PIE/clients:
- join
- private hand privacy
- turn replication
- move/pass
- scoring
- new hand/set
- 101–0
- extension vote
- disconnect/reconnect
- timeout
- bot takeover

Unit tests alone are insufficient.

Recommended:
- GPT-6.0 Astra — High

---

### [x] STAGE 10 — MAIN MENU / NAVIGATION PRESENTATION
Status: `[x] COMPLETED`
Implementation commit: `cc6b79b - feat: add main menu navigation presentation`

Front-end architecture:
- native `UDominoMainMenuWidget` layered over the existing safe GAME shell
- menu state is local presentation-only and is removed before gameplay HUD input resumes
- existing GameMode, rules, scoring, bot logic, camera rig, and café environment remain unchanged

Record:
- implementation commit hash: `cc6b79b`
- Build SUCCEEDED
- 49 PASSED / 0 FAILED
- Main Menu startup PASS
- Play vs Computer PASS
- Host Game prototype PASS
- Join Game prototype PASS
- How to Play PASS
- Settings PASS
- Exit PASS
- rendered validation PASS

Target final menu:
- Play vs Computer
- Online Match
- Private Room
- How to Play
- Settings
- Exit

Optional later:
- profile
- level
- currency

---

### [x] FINAL INTEGRATION + VISUAL POLISH
Status: `[x] COMPLETED`
Implementation commit: `81c6212 - feat: finalize gameplay presentation polish`

VISUAL ROADMAP:
8 / 8 COMPLETE

Record:
- implementation commit: `81c6212`
- Build SUCCEEDED
- 49 PASSED / 0 FAILED
- Main Menu PASS
- ClassicTable PASS
- ImmersiveSeated PASS
- Characters PASS
- Materials PASS
- Lighting PASS
- HUD PASS
- menu -> gameplay PASS
- Classic -> Immersive -> Classic PASS
- lifecycle/duplicate validation PASS
- 13-tile long-board validation PASS
- performance sanity PASS (27 environment meshes, 19 curated prop meshes, 3 café point lights plus prototype key light, no translucent materials, no environment tick, one menu widget and one gameplay HUD per controller)

Remaining Post-Prototype Systems (separate from completed visual roadmap):
- real online Host/Join
- authentication
- settings persistence
- Android packaging
- analytics
- monetization

Keep monetization out until actually needed.

Recommended:
- GPT-6 Luna — Medium

---

### [ ] STAGE 11 — LOGIN
- Anonymous
- Google
- separate from gameplay code

Recommended:
- GPT-6.0 Astra — High for auth integration

---

### [ ] STAGE 12 — ANDROID
Only after Windows gameplay is stable:
- touch input
- UI scaling
- performance
- materials
- network
- packaging
- real-device testing

Recommended:
- GPT-6.0 Astra — High

---

### [ ] STAGE 13 — POLISH
- domino placement animation
- sounds
- turn notification
- score animation
- victory/defeat
- character reactions
- reconnect messages
- café ambience
- environment polish

Recommended:
- GPT-6 Luna — High
- complex animation/system bugs: GPT-6.0 Astra — High

---

## 8. FINAL VISUAL DIRECTION

Three visual reference concepts have been created:

1. Classic Table gameplay:
- premium green/gold UI
- wooden café table
- green felt
- readable central chain
- local hand in foreground
- opponent info around table

2. Immersive 3D gameplay:
- player seated at table
- three actual characters around table
- left/right look capability
- same domino gameplay
- lighter immersive HUD

Main menu concept:
- warm café scene
- `Dominonline` branding
- Play vs Computer
- Online Match
- Private Room
- How to Play
- Settings
- Exit

Important:
Do NOT try to build both views as separate gameplay systems.
They must share the same authoritative gameplay backend.

---

## 9. RECOVERY PROCEDURE

If a future task seriously breaks the project:

1. Run:
   `git status`

2. Inspect whether there is valuable uncommitted work.

3. Last known safe committed baseline currently:
   `81c6212 - feat: finalize gameplay presentation polish`

4. If intentional board-layout work is no longer needed and a full rollback is explicitly approved:
   `git reset --hard 4d37afa`

WARNING:
Never run destructive reset automatically when there is uncommitted work without first reviewing it.

5. After recovery, read this file and continue from the first `[~]` or `[ ]` item.

---

## 10. ROADMAP MAINTENANCE RULE

After every successful checkpoint:

- update `Current Safe Baseline`
- mark completed stage `[x]`
- move next stage to `[~]`
- update latest test count
- preserve previous checkpoint history
- do not delete completed roadmap entries
- commit this roadmap update together with the relevant checkpoint when appropriate

This file should remain a human-readable recovery document, not generated build output.

---

## 11. VISUAL OVERHAUL V2

### [x] V2 STAGE 1 — NEW CAFÉ GAMEPLAY LEVEL + ART DIRECTION FOUNDATION
Status: `[x] COMPLETED`

Implementation commit:
`e20f89d - feat: add cafe gameplay v2 foundation`

Validation:
- Build: SUCCEEDED (`DominonlineEditor Win64 Development`)
- Unreal Automation: 49 PASSED / 0 FAILED
- ClassicTable PASS
- Immersive forward PASS
- Immersive left PASS
- Immersive right PASS
- background café ambience PASS
- two background tables
- four background seated proxy patrons
- V1 GAME regression PASS

---

### [x] V2 STAGE 2 — BLENDER ASSET PIPELINE FOUNDATION
Status: `[x] COMPLETED`

Implementation commit:
`428faf7 - feat: add blender asset pipeline foundation`

Blender: 5.2.1 LTS at C:\Program Files\Blender Foundation\Blender 5.2\blender.exe (headless workflow PASS).

Validation:
- scale validation PASS (1 m cube imported at 100 × 100 × 100 cm)
- pivot validation PASS (center/floor pivots and FBX `-Y` forward, `Z` up export)
- UV0 / material slot validation PASS
- domino tile imported PASS (5 × 2.5 × 0.9 cm)
- café chair imported PASS (44 × 43 × 80.5 cm)
- hero table imported PASS (112 × 112 × 76 cm)
- reproducibility PASS (reusable Blender generators, FBX exporter, Unreal importer, review scripts)
- isolated Unreal rendered review: PASS
- Build: SUCCEEDED (`DominonlineEditor Win64 Development`)
- Unreal Automation: 49 PASSED / 0 FAILED

Deferred items:
- final PBR materials
- LOD1
- confirmed lightmap UV1
- live CafeGameplay_V2 replacement

---

### [x] V2 STAGE 3 — HERO TABLE + DOMINO MATERIAL FOUNDATION
Status: `[x] COMPLETED`

Implementation commit:
`9509e7d - feat: integrate v2 hero table and domino materials`

Validation:
- Blender Hero Table: PASS (live replacement in CafeGameplay_V2)
- Four Blender chairs: PASS (main-table chairs reuse imported asset)
- Blender Domino Tile: PASS (live V2 gameplay presentation)
- Felt material: PASS (deep green, restrained weave, high roughness)
- Wood material: PASS (warm dark walnut with subtle grain)
- Ivory material: PASS (warm ivory)
- Groove / pips readability: PASS (near-black, matte pips)
- Selected tile presentation: PASS (lifted with distinct emissive/material highlight)
- ClassicTable render: PASS
- Immersive forward / left / right: PASS
- Deterministic 18-tile board: PASS
- V1 `/Game/Maps/GAME` regression: PASS
- Build: SUCCEEDED (`DominonlineEditor Win64 Development`)
- Unreal Automation: 49 PASSED / 0 FAILED

Deferred:
- visually confirmed lightmap UV1
- LOD1
- brass trim
- final characters
- live 15-turn VS COMPUTER long-round validation

---

### [x] V2 STAGE 4 — CAFÉ PROP PACK + ENVIRONMENT ASSET UPGRADE
Status: `[x] COMPLETED`

Implementation commit:
`d69895f - feat: upgrade v2 cafe ambience with background assets`

Validation:
- Fab library audit PASS (scanned: 115 files)
- RoundTableAndChairs integration PASS
- 2 background sets
- background material/texture reconstruction PASS
- texture cap: 1024
- optimized SittingPeople patrons PASS
- 4 background patron instances
- tea-house prop pass PASS
- Classic PASS
- Immersive forward/left/right PASS
- background composition PASS
- Android budget review PASS
- V1 regression PASS
- Build SUCCEEDED (`DominonlineEditor Win64 Development`)
- Automation 49 PASSED / 0 FAILED (`Automation RunTests Dominonline`)
- `git diff --check`: PASS

Performance notes:
- RoundTableAndChairs source set: 4,948 triangles
- 2 instances: 9,896 triangles
- optimized patrons: ~11,999 + ~10,199 triangles
- 4 patron instances total: 44,396 triangles
- 10 imported textures capped at 1024
- no Nanite dependency
- Fab content approximately 36.1 MB before cooking/platform compression

Deferred:
- CartoonGameMan -> Stage 5 evaluation
- Street pack
- final animated main opponents
- additional dedicated tea-house prop pack
- LOD improvements where needed

---

### [x] V2 STAGE 5 — 3D SEATED CHARACTERS
Status: `[x] COMPLETED` (Commit: `f80c4f9`)

Validation:
- character asset audit PASS: CartoonGameMan selected as BEST FIT (101-bone CC-style source rig intact); SittingPeople static meshes confirmed background-only
- optimized seated derivative: 50,799 triangles (down from 105,357 source triangles)
- 5 opaque material slots, no runtime character textures
- skeletal import PASS: root and skinning intact, normals PASS, materials PASS
- seated Blender rest-pose PASS: pelvis on chair cushion, feet at floor level, hands near lap/table
- left opponent PASS
- across opponent PASS
- right opponent PASS
- seat-specific colors/scale: PASS
- ClassicTable PASS
- Immersive forward / left / right PASS
- V1 regression PASS
- Build: SUCCEEDED (`DominonlineEditor Win64 Development`)
- Unreal Automation: 50 PASSED / 0 FAILED (`Automation RunTests Dominonline`)
- `git diff --check`: PASS

Performance note:
- 3 main opponents: ~50.8K triangles each (~152.4K visible character triangles total at LOD0)

Deferred:
- LOD1
- richer character materials/textures
- per-character unique models if later desired
- animation / reactions
- turn gestures
- win/loss reactions

---

### [x] V2 PLAYABLE VERTICAL SLICE
Status: `[x] COMPLETED` (Commit: `3cd5f5f`)

Validation:
- implementation commit: `3cd5f5f`
- Editor/PIE transform parity PASS: Placed CafeGameplay_V2 environment visible and selectable with PIE stopped; four V2 Seating transforms editable in Details.
- Live Details test: Left Y -88 -> -68 cm, saved, matched relative/world transforms in two PIE sessions, survived both stops, restored to -88 and saved.
- no duplicate environment PASS: One environment, one hero table, four main chairs and two background table sets throughout editor/PIE validation.
- Chair mesh backrest axis verified as local -Y; final relative chair yaws Local -90, Left 0, Across 90, Right 180 degrees. No hidden mesh-axis rotation.
- ApplyChairTransforms is the only chair authority, including post-construction instance-cache restoration and editor property changes.
- Saved environment transform shared by V2 board/camera presentation; character anchors remain separate from chair tuning. Seat 1 Left / 2 Across / 3 Right.
- character/chair/eye presentation PASS: outward chair backs, inward characters, visible pupils, readable table and no unwanted DOF/motion blur.
- Classic PASS
- Immersive Forward/Left/Right PASS
- Existing lightweight breathing, glance, turn/pass/result presence retained; skeletal mesh and presence updates limited to 30 Hz in V2.
- Baked 0.9-second right-arm play sequence uses the existing 101-bone seated skeleton; confirmed public moves trigger non-authoritative hand-copy attachment, release at 0.42 seconds and landing/cleanup at 0.65 seconds.
- scoring 0-0 -> 0-15 PASS: Ordinary scored-hand immediate redeal triggers V2 winner/loser presentation through public score deltas; gameplay rules/ownership untouched.
- full VS COMPUTER hand PASS: initial 7/7/7/7 deal, accepted human plays/pass, bots play/pass.
- 23-tile runtime hand validation: non-seeded board reached 23 tiles.
- redeal PASS: clean transition after score 0-0 -> 0-15 to fresh 7/7/7/7 deal.
- Fresh evidence: Saved/Validation/V2VerticalSlice/01_MainMenu.png through 09_OpponentPlayGesture.png; 10_RoundResult.png and 11_V1Regression.png recorded.
- V1 regression PASS: V1 GAME runs VS COMPUTER with zero V2 environments/hand copies; map SHA256 unchanged.
- Build SUCCEEDED (`DominonlineEditor Win64 Development`).
- Automation 53 PASSED / 0 FAILED (`Automation RunTests Dominonline`, including useful chair-authority and confirmed-tile/result-observer tests).
- git diff --check: PASS. User Fab/Polyphoria libraries and c1/c2 helper scripts preserved and unstaged.

Scope/limitations:
- Win64 Editor vertical slice, not Android shipping validation or multiplayer soak testing.
- Existing pupil/iris fallback and single shared character model remain stylized; no final eye/material overhaul.
- Four background Patron_003 instances total 40,796 triangles; three main characters total 152,397 triangles at LOD0.
- Imported Fab textures stay capped at 1024. Existing dynamic shadow lights need mobile profiling.
- UE startup GameFeatureData/engine-condition messages and an editor Lumen cached-exposure warning remain in logs without failing automation or gameplay.

---

### [~] V2 — ANDROID OPTIMIZATION + FINAL PRESENTATION POLISH
Status: `[~] ACTIVE — NOT READY FOR FINAL PRESENTATION CHECKPOINT`

Scope:
- Android profiling on representative device
- Character LOD1 device evaluation (desktop generation complete)
- Light and shadow GPU budget optimization
- Final material and eye shader polish
- Final HUD responsive and touch polish

2026-10-02 product convergence pass:
- Shared green/brass/ivory menu and HUD, licensed serif branding, graphical owner-hand tiles, public opponent hand-count racks, legal placement feedback, and persistent score/result presentation.
- Hero felt border/weave, darker furniture, original armudu tea mesh, woven carpet texture, and a merged menu-only domino chain. The decorative chain hides when a real match starts.
- Textured seated derivative retains the existing 101-bone rig and play animation. Opaque eyelash cards were removed from the derivative; named material-slot tinting survives FBX slot reordering.
- Classic focuses on the table; Immersive retains three seated bodies, left/right look, breathing and confirmed play gestures. V2 camera changes blend over 0.32 seconds.
- Locked V2 exposure, zero gameplay DOF/motion blur, six local lights with one shadow-casting table key. V1 lighting behavior stays separate.
- LOD1s generated for main opponents, chairs, background patrons and background furniture. New textures capped at 256/512/1024; V2 painted pips use 512-triangle flat cylinders instead of 960-triangle spheres. No Android FPS claim.
- Win64 build SUCCEEDED; Editor automation 56 PASSED / 0 FAILED (55 clean successes, one existing cleanup warning). Fresh V1 rendered validation is recorded in FINAL_PRODUCT_PASS.md.
- Three fresh PIE lifecycle cycles preserve edited/saved chair transforms and clean up characters, widgets and camera rigs. Full-match and screenshot evidence is under Saved/Validation/FinalProductPass.
- Default local game map now opens CafeGameplay_V2; GAME remains the V1 regression path. Cook configuration explicitly includes both maps, V2 art and V2 fonts.

The user's reference quality has **not** been reached. Remaining presentation work includes distinct believable Azerbaijani opponents, stronger cafe architecture and furnishing, richer glass/wood materials, clothing/hand contact polish, final HUD ornament/icons/avatar treatment including three visible Classic opponent portraits, and UI/placement/ambient/result audio. Desktop checks do not establish Android frame rate, touch usability, memory or thermals. The final Editor log reports Failed to SetupSDK for Android; packaging readiness is not established. Do not use these captures as final store artwork.

Still deferred: representative-device Android profiling, APK/AAB packaging, production online Host/Join, authentication, monetization, analytics and store release. Online and Private Room menu cards explicitly say Coming Soon.

Detailed 31-point results and exact file/asset inventories: FINAL_PRODUCT_PASS.md and FINAL_PRODUCT_FILES.json. Nothing staged or committed.

2026-10-05 visual quality gap closure pass:
- Three distinct seated identity derivatives, compatible 101-bone skeleton, five opaque slots, unique skin/hair treatment and unsynchronized authored idles. V2 local seat 0 sees Young at Seat 1/Left, Mature at Seat 2/Across and Elder at Seat 3/Right. Runtime portraits now match those identities in both camera modes.
- Tea cabinet, tea tray, sugar dish, plants and pendant shades; tighter rear room and two distinct male background patrons alongside two existing female patrons. Original Fab/Polyphoria libraries remain untouched.
- Original walnut/plaster/floor surfaces, compact menu/HUD, vector menu icons, selection feedback, corrected completed-match status and retained confirmed V2 result board. V1 retains its previous board clearing behavior.
- Nine original short audio cues, three mix categories, local preferences and confirmed public-event hooks. Cafe ambience remains an optional silent hook; no final ambience or subjective mix approval is claimed.
- Final Win64 Editor build succeeds. Rendered Editor automation: 59 PASSED / 0 FAILED (58 clean successes, one existing cleanup warning). Separate rendered V1 runtime test: 1 PASSED / 0 FAILED. Three PIE lifecycle cycles preserve saved chair tuning and clean up presentation actors/widgets.
- Fresh screenshots, ordinary legal-play session evidence and desktop geometry/texture budgets are in Saved/Validation/VisualGapClosure. The 37-point handoff and exact inventory are VISUAL_GAP_CLOSURE.md and VISUAL_GAP_FILES.json.

Status remains **ACTIVE — NOT READY FOR FINAL PRESENTATION CHECKPOINT**. The opponents remain stylized with similar facial proportions, hair/collar detail needs further modeling, the cafe is still dim and repetitive compared with the supplied reference, and tea/glass materials need refinement. Small board pips also need a mobile readability pass. Passing desktop tests does not satisfy the requested commercial visual quality.

### [x] V2 TECHNICAL PRODUCT INTEGRATION
Status: `[x] COMPLETED`

Implementation commit:
`d4f3fce - feat: finalize v2 technical gameplay integration`

Validation:
- direct table destination placement: PASS (UMG/Slate projection leaf widget, tap/touch direct placement, old Play Left/Right gameplay flow replaced)
- legal left/right destination presentation: PASS
- stale-target cleanup: PASS
- mobile touch target handling: PASS (44 canvas unit radius, 88-unit touch hit diameter)
- player/table spacing & arm clearance: PASS (arms above rim, no penetration)
- ~4% hero table/domino presentation scale: PASS (no regression)
- shuffle/result/redeal integration: PASS (authoritative result hold, losing-team shuffler selection, smooth transition to fresh deal)
- 14 consecutive hands: PASS (real runtime validation, 516.56s without restart)
- 80 runtime placements: PASS
- V1 regression: PASS (`/Game/Maps/GAME`, map SHA256 preserved)
- Win64 build: PASS (`DominonlineEditor Win64 Development` Succeeded)
- Automation: 68 PASSED / 0 FAILED / 0 WARNINGS (`Dominonline.AuthoritativeHandBarrier`, `Dominonline.DestinationStateLifecycle`, `Dominonline.BothEndsAuthoritativePlacement` added, cleanup warning resolved)
- `git diff --check`: PASS

---

### [~] V2 — FINAL MAX VISUAL QUALITY PASS
Status: `[~] ACTIVE`

Next active stage focuses on heavy visual/art work:
- [ ] face realism and anatomical expressions
- [ ] hair realism and strand/silhouette refinement
- [ ] glass/tea quality (armudu glass thickness, amber liquid reflections/caustics)
- [ ] distant mobile domino readability (material/art pass for far rows)
- [ ] background café patron animation and variety
- [ ] Blender geometry/animation refinement and anatomical hand grip

---

### [~] V2 — FINAL P0 VISUAL CLOSURE (2026-10-06)

Status: technical validation complete; **NOT READY FOR CHECKPOINT**.

The focused pass reduced the main opponents' orange/specular cast, removed pale hair-root/forehead bands and painted zigzag wrinkles, fitted the cap, added clear glass/amber tea response, and increased contrast/area for dense sixes. Main LOD1 now uses its authored hair/cap geometry after removing only the three meshes' shared auto-LOD override. The shared settings asset, skeleton, five clips, background patrons and authority code are preserved.

Validation: Win64 Development build PASS; 69 automation tests PASS / 0 FAILED / 0 test WARNINGS; separate rendered V1 PASS at 1280×600; 5 genuine completed hands, 31 accepted human placements and 25 maximum board tiles without runtime failures. Nineteen fresh primary captures plus forced LOD1 and Shuffle compatibility evidence were inspected.

Remaining P0: rigid Young hair, broad painted brows/template expressions, pasted temple hair and skullcap-like Elder cap, and reliable far rotated sixes on a phone. Tea's broad pale top glint and sharp ornament transmission still limit realism. Android GPU/FPS/thermal performance was not measured. Passing tests does not close the visual quality bar.

Handoff: `FINAL_P0_VISUAL_CLOSURE.md` (43 requested items), `FINAL_P0_VISUAL_FILES.json` (exact task delta and retained paths), and `Saved/Validation/FinalP0Closure/`. Original protected art and historical Saved evidence are SHA-verified; no stage or commit.

---

### V2 — FINAL P0 CLOSURE FOLLOW-UP (2026-10-06)

Status: **NOT READY FOR CHECKPOINT**. The three main opponents received new face/neck, opaque hair and driver-cap derivatives. Amber/glass materials and adaptive far sixes were integrated. Validation: Win64 build PASS; automation 69 PASSED / 0 FAILED / 0 WARNINGS; separate rendered V1 1 PASSED / 0 FAILED / 0 WARNINGS; 4 genuine completed hands, 22 accepted placements, maximum 23 board tiles and 0 runtime failures. All 19 fresh native primary captures, forced LOD1, Shuffle and nine look-sweep images were reviewed. Remaining P0: Character naturalism: Young rounded cap-like hair/stern template face and Mature abrupt temple-hair paint boundary remain; Robust far-side pip readability across real phone angles/resolutions remains unproven and borderline in the tiny native seated view; Android packaging/performance validation blocked by missing UE5.8 Android platform files and no connected ADB device. The exact 43-item report is `FINAL_P0_VISUAL_CLOSURE2.md`; the file manifest is `FINAL_P0_VISUAL_FILES2.json`; evidence is under `Saved/Validation/FinalP0Closure2/`. Previous reports, art and Saved history are preserved. No stage, commit or clean was performed.

---

### [x] PHASE B / SPRINT 1 — CafeGameplay_V2 3D visual audit (2026-10-11)

Scope: audit and implementation blueprint only. Scene/native code, Unreal metadata and five Blender sources were inspected without asset saves or exports. Hero table is 1,296 triangles/two slots; its material response is a stronger immediate improvement candidate than geometry. Existing warm café palette, chairs, props, green felt and approved Domino Pack Rev 1 remain the foundation.

Handoff: `PHASE_B_CAFE_VISUAL_AUDIT.md`; raw evidence under `Saved/PhaseBCafeAudit/` (ignored by Git). Native Windows D3D11/SM5 scene screenshots at 1280×720 and 854×480 are desktop evidence, including a constructed 18-tile visual fixture. They do not certify legal gameplay or physical Android performance. Build/full gameplay suite were not rerun for documentation-only changes.

### [x] PHASE B / SPRINT 2 — Hero-only walnut material (2026-10-11)

Status: implemented and desktop-validated; physical Android and full close-up photorealism remain unproven.

- New `M_B_HeroWalnut` / `MI_B_HeroWalnut` under `Content/Art/V2/PhaseB/HeroTable/`; one existing 512px walnut sample, no added texture. Shader U/V swap follows verified longitudinal rail/apron/leg UV direction. Dark neutral brown, non-metallic, restrained roughness about 0.508–0.646.
- Only the named hero `M_V2_TableWood` binding changed in `DominoCafeEnvironmentV2.cpp`; original material fallback retained. Mesh, UVs, transforms, green felt/gold border, Domino Pack Rev 1, shared wood, map, cameras, lights, gameplay/backend and animation bytes preserved.
- Win64 Development Game and Editor builds PASS. Offline regression/presentation report: 111 PASS / 0 FAILED / 0 test warnings. Final rendered scene fixture: 1 PASS / 0 FAILED / 0 test warnings. Twenty genuine final PNGs / ten same-scene A/B pairs were inspected: Classic, seated, close-up and left/right at 1280x720 and 854x480. Grain/color improvement is visible at gameplay distance.
- All 1,489 protected existing files SHA-256 match; no original file missing. Scoped whitespace checks PASS; whole-tree `git diff --check` retains the existing `Config/DefaultEditor.ini:6` warning. HEAD `168463d`; six task files; all prior work retained; no stage or commit.
- Final Android Vulkan/OpenGL ES3.1 shader maps compiled (4/4 jobs, no shader errors). Overall commandlet process exit 1 reflects existing GameFeatureData startup errors; Android instruction stats/offline compiler and physical-device performance remain unavailable. No APK or device claim.
- Remaining art limit: broad straight grain, little pore relief and no separately authored end-grain regions. No UV rebuild is needed for the reviewed major faces. Native regression report is complete; actual editor exit was unavailable when its initial PowerShell wrapper waited for Zen, as documented.

Handoff: `PHASE_B_CAFE_VISUAL_AUDIT.md` Sprint 2 appendix, exact file/hash inventory and full status under ignored `Saved/PhaseBHeroWalnut/`, final images under `FinalScreens/`. Keep that evidence separately when moving machines.

### [x] PHASE B / SPRINT 3 — Hero armrest chairs and static seated compatibility (2026-10-11)

Status: implemented and desktop-validated. Natural forearm-rest animation and physical Android performance remain unvalidated.

- New isolated `SM_B_HeroArmrestChair` Blender source, LOD0/LOD1 exports and reproducible generator/importer under PhaseB/HeroChairs. Original chair source/mesh preserved. Four hero seats only; named material slots and original-chair fallback. Secondary furniture and existing transforms unchanged.
- Dark walnut structure, rounded armrests and restrained brown seat/back upholstery. Cushion top remains 48.6 cm; arm tops 66 cm; same 43 cm depth / 80.5 cm back height. Two opaque sections, no new textures: existing 512px walnut and 128px weave. Hero table walnut/felt assets are unchanged.
- 2,248 / 988 triangles per chair (56.05% reduction), authored LOD1 at 0.18 screen size. Actual rendered LOD export verifies geometry, normals, UVs and section counts. Forced and automatic LOD images at both resolutions retain the arm/back silhouette.
- Independent Across/Mature, Left/Young and Right/Elder contact checks cover 951 approved animation frames and three neutral poses; owner-only arms cover 67 shuffle frames plus neutral. No sampled vertices enter the added arm/post/back volumes. All four chairs retain at least 16.4 cm arm/post-to-table horizontal clearance. Local has no persistent full-body avatar; correctly placed arm-only probe and static chair clearance were inspected. Current idles hold forearms above the caps; Phase C resting/reach animations remain separate.
- Win64 Development Game and Editor builds PASS; regression/presentation 111 PASS / 0 FAILED / 0 test warnings. Genuine same-process Classic/seated/left/right and four-seat A/B images at 1280x720 and 854x480 were inspected. Protected SHA-256: 1,493/1,493 matches; original clips, skeletons, Pack Rev 1, gameplay/backend and prior work retained.
- Scoped whitespace PASS; existing `Config/DefaultEditor.ini:6` whole-tree warning preserved. HEAD remains `3ed2dd6`; exact task delta is 13 files, no stage/commit. Android material compilation completed 4/4 jobs without shader errors, but overall process exit 1 reflects existing GameFeatureData startup errors. No device connected; no Android performance or packaging claim.

Handoff: `PHASE_B_SPRINT3_HERO_ARMREST_CHAIRS.md`; exact hashes/status and genuine evidence under ignored `Saved/PhaseBHeroChairs/`. Keep that evidence separately when moving machines. Regular wood grain, modest upholstery detail and inherited rug-foot contact remain art limits.

### [ ] PHASE B / SPRINT 4 — Physical Android table/chair validation (recommended)

Choose a representative device and renderer/profile. Measure material readability/grain stability, LOD transition behavior, CPU/GPU timing, submissions, cooked texture residency, memory and thermals. Resolve project platform/startup issues within a separate authorized scope. Phase C should separately add natural armrest-rest/table-reach idles and contact/IK review; no animation work was added in Sprint 3.

### [~] ANDROID HOTFIX — Portrait, orientation, signup OTP and owner sleeve (2026-10-11)

Status: **READY FOR OWNER PHONE TESTING**; live Supabase and physical-device acceptance pending.

- Portrait startup/auth/frontend, SafeZone/DPI-aware scrolling and platform keyboard events implemented. Gameplay has a saved local 9:16 / 16:9 choice before entry and in-game switching through UE's supported orientation API. Actual viewport changes update camera/HUD without rebuilding match state; desktop landscape framing is preserved.
- Email/password signup confirmation uses six-digit in-app `type: signup` verify/resend, cooldown and protected session persistence. Owner must keep Confirm email enabled, set Email OTP length to 6 and apply the supplied Azerbaijani Confirm signup template with `{{ .Token }}`. Remote dashboard/template was not changed; no live email result is claimed.
- Owner-only arm derivative fixes exposed underlying forearm skin with continuous opaque red sleeve coverage at both LODs. Original fallback, skeleton, hand anchors, materials, proportions and animation clips remain preserved; triangles decrease from 7,824 / 4,066 to 6,858 / 3,574. Opponent identities unchanged.
- Win64 Development Game and Editor PASS; 118 offline tests PASS, 0 FAILED, 0 test warnings; both native rendered fixtures PASS. All 57 final Unreal PNGs inspected, including 40 sleeve before/after frames at both LODs and two resolutions. Protected SHA-256: 1,191/1,191 match; no existing file missing. Existing DefaultEditor.ini:6 whitespace warning preserved; no stage/commit.
- Android Development ARM64 ASTC build/cook/stage/package/archive PASS. Self-contained signed/aligned APK: `Saved/AndroidTestBuild/Hotfix/Dominonline-Android-Hotfix-arm64.apk`, 185,743,054 bytes, package `com.YourCompany.Dominonline`, min SDK 26, target 36. APK signature v2, 4-byte/16 KB alignment and embedded container hashes verified. Previous working APK retained.
- Physical keyboard/rotation/OTP/sleeve/GPU/thermals and full phone regression remain pending. Existing SDK XML/duplicate manifest-property/staging policy warnings are non-fatal. No Android performance claim.

Handoff: `ANDROID_HOTFIX_SPRINT_REPORT.md`, `Docs/AndroidHotfix/SUPABASE_SIGNUP_OTP.md`, `Docs/AndroidHotfix/confirm_signup_az.html`; reproducible generators/importer in ArtSource/Blender/Scripts; logs, exact inventory and native evidence under ignored `Saved/AndroidTestBuild/Hotfix/`.
