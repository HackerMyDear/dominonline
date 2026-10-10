# Visual palette audit

Baseline: `3c3c5262731add49ed2b38e8a27575585f9a3e5a`, plus the existing dirty/untracked work captured in `Saved/PaletteValidation/baseline.json`. Audit completed before palette implementation. The supplied tea-house moodboard guides color, warmth and hierarchy; its sample labels, scores and buttons are not new functional requirements.

| Category | Surface | Decision |
|---|---|---|
| A — KEEP GREEN | Hero gameplay table felt, background physical table felt, directly related felt materials/textures | Preserve exact source colors and assets. |
| A — KEEP GREEN | Natural plant leaves and stems | Preserve natural foliage; do not recolor their shared material globally. |
| B — REPLACE GREEN | Shared panel/button/disabled styles; green-biased muted text | Centralize charcoal/walnut surfaces, antique brass trims, ivory text, amber active states and readable burgundy warnings. |
| B — REPLACE GREEN | Main menu, settings/info cards, lobby/player/score/timer/action/transition HUD panels | Restyle construction and presentation colors only. |
| B — REPLACE GREEN | Hand-end shade, modal, player cards, winner/loss/carry highlights | Preserve authoritative snapshot and Continue flow; improve visual hierarchy. |
| B — REPLACE GREEN | Account gate/profile/security utilities, rewards, shop/inventory/gift, tournament/bracket/routing/notifications | Reuse the theme; preserve actions, values, backend and owned cosmetic metadata. |
| B — REPLACE GREEN | Turquoise decorative windows, sage carpet tint, green decorative prop slots and olive background wardrobe | Narrow visual overrides; leave geometry, animation and activity behavior unchanged. |
| B — REPLACE GREEN | Main opponent teal/sage upper clothing, found during the final source cross-check before its recolor | Replace upper clothing tints with distinct warm textile tones; preserve skin, hair, eyes, meshes, poses, animation and role behavior. |
| B — REPLACE GREEN | Authored green motifs in the decorative carpet | Prefer a dedicated warm material with the original texture/pattern preserved; never rerun broad asset importers. |
| C — OPTIONAL ACCENT | Owned player name cosmetics | Keep small intentional cosmetic accents; do not rewrite catalog metadata. |
| D — DO NOT TOUCH | Domino Pack Rev 1, approved tile meshes/materials/pips/UV/orientation/scale/placement/selected-face accent | Preserve appearance, including shared constants read by approved tile faces. |
| D — DO NOT TOUCH | Tea material full-precision fix; Android/backend/toolchain configuration | Preserve exact assets/configuration. |
| D — DO NOT TOUCH | Gameplay, scoring, turns, bots, server/session/reconnect/encryption, tournament/backend/rewards/XP/Coin logic | No behavior changes. |

Validation uses genuine Unreal-rendered widgets and a rendered gameplay scene at 1280×720 and 854×480, followed by manual image inspection. Automation success alone does not establish visual PASS. No commit or staging is authorized.
