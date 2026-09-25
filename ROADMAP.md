# DOMİNO ONLİNE UNREAL — PROJECT RECOVERY / ROADMAP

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
Current Safe Baseline:
`4d37afa - feat: add vs computer prototype mode`

Validation:
- Build SUCCEEDED
- 30 PASSED / 0 FAILED
- 1 Human + 3 Bots playable
- Human private hand preserved
- Bot turns advance
- Table/camera/HUD visible
- Working tree was clean at checkpoint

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

## 6. CURRENT WORK — BOARD LAYOUT

Status: `[~] READY FOR CHECKPOINT / UNCOMMITTED`

Safe committed baseline remains:
`4d37afa`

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

Earlier validation before latest visual tuning:
- Build SUCCEEDED
- 43 PASSED / 0 FAILED
- `git diff --check` clean

Manual rendered validation found:
- first version looked like vertical pillars / thin lines
- later orientation fix made tiles lie flat
- latest problem: chain is too small / camera too far / readability insufficient

Final board-scale validation (2026-09-25, still uncommitted):
- Root cause: actor scale multiplied the tile mesh's existing 40x20x5 hand scale; the public body rendered at about 32x8x0.5 although layout reserved 80x40x10.
- Public mesh now directly matches the layout: 80x40x10 world units. Private hand remains 40x20x5.
- Layout settings: normal gap 4, double gap 8, row spacing 120, safe X/Y extents 480, turn margin 40.
- Stable prototype camera retained after rendered check: (-100,-150,900), pitch -75 degrees, default 90-degree FOV. Table remains 1000x1000x20.
- Build SUCCEEDED; Unreal Automation 43 PASSED / 0 FAILED; rendered VS COMPUTER check passed at 10-18 played tiles with visible doubles, both branches, boundary turns, active bots, timer, score, and usable hand selection.
- Prototype limitations: plain cube bodies/text and table remain; final pip art and materials belong to later visual work.

### [~] NEXT IMMEDIATE TASK
Review this uncommitted Board Layout work and create the Git checkpoint. Then begin the Visual Architecture / Dual Gameplay View foundation.

Do NOT start Visual Quality until Board Layout is committed.

---

## 7. FUTURE ROADMAP

### [ ] STAGE 3 — VISUAL QUALITY
Planned after the Dual Gameplay View architecture foundation.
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

---

### [ ] STAGE 4 — DUAL GAMEPLAY VIEW ARCHITECTURE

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

### [ ] STAGE 5 — 3D CHARACTER SYSTEM
Need:
- optimized skeletal characters
- seated placement per seat
- idle
- thinking
- look-at-board
- play domino
- win/lose reactions

Avoid overly heavy character solution if Android is a target.

Recommended:
- GPT-6.0 Astra — High

---

### [ ] STAGE 6 — IMMERSIVE CAMERA
Need:
- seated viewpoint
- limited left/right look
- stable forward view
- no camera clipping through characters/table
- optional quick switch back to Table View

Recommended:
- GPT-6 Luna — High

---

### [ ] STAGE 7 — CAFÉ ENVIRONMENT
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

### [ ] STAGE 10 — MAIN MENU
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
- mailbox/friends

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

Two reference concepts have been created:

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
   `4d37afa - feat: add vs computer prototype mode`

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
