# GAME-002 Responsive Layout

## Current behavior and changes

V2 menu, HUD and result widgets use a safe-zone design canvas. The menu retains its existing portrait design-size calculation and keyboard-aware room panel. Desktop landscape now has independent logo, hero CTA and bottom action regions; portrait reparents the CTA to the mobile grid so it does not overlap the logo or account summary.

The project config uses Unreal's Standard font-DPI preset at 72 DPI and has no explicit custom UI scale curve. No evidence supported changing project-wide DPI behavior for this composition fix.

The mobile account card now retains the live level/XP/Coin summary and XP bar, with its account-entry button as the only visible action. The brand begins below the profile band; primary navigation remains in the lower two-column grid.

The GAME-001 result widget now uses the common safe-zone canvas and recomputes its frame for landscape and portrait. Portrait uses a full-height scrollable result card, preserving readable logical font sizes rather than scaling the whole 1280×720 result card down to a narrow phone width.

## Planned geometry presets

Layout automation now covers 1920×1080, 1600×900, 1366×768, 1280×720, 2560×1440, 3440×1440, 854×480, 720×1280, 720×1560, 720×1600 and 1080×1920.

These are **source-level slot/layout assertions**, not rendered screenshots. Desktop/mobile D3D11 visual acceptance remains **NOT VERIFIED**.

The final Windows Editor build passed. `Dominonline.AndroidHotfix.Unit.ResponsiveLayout` passed all logical layout and protected pointer-region assertions for the 11 listed viewport presets. This does not substitute for D3D11 screenshots.
