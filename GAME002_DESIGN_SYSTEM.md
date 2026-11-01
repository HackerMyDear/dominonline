# GAME-002 Design System

## Reused primitives

The existing shared `DominoPresentationStyle` palette remains authoritative: charcoal, walnut, antique gold, ivory, muted text, tea amber and burgundy. Existing rounded panel, button, body-text, brand-text, safe-zone and 1280×720 canvas helpers are reused.

Added reusable `RewardCard` and `DestructiveButton` helpers. The primary play button remains gold/amber; exit now receives a muted burgundy treatment. Reward values use separate walnut cards with gold outlines and existing brand typography.

## Hierarchy and interaction

- Main menu: brand on the left, primary computer-play card centered, five secondary actions in the bottom navigation band, and the live profile overlay at the top right.
- Portrait menu: keeps all six functional actions in the existing two-column wrap grid; the desktop hero CTA is reparented into that grid.
- Reward result: clear match-result heading, score and separate XP/Coin values; profile/SaveGame/backend are not written by preview.
- Result preview hides claim/retry and gameplay navigation actions. Reset/close is the only preview action that changes the presentation.

## Status

Source implemented. Visual acceptance at target viewports: **NOT VERIFIED** until D3D11 screenshots are captured.
