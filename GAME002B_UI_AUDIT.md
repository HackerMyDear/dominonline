# GAME-002B UI audit

## Confirmed causes

- `DominoCafeMenu.cpp` put the settings modal in a 600×356 design rectangle. Orientation/language rows occupied its scroll area while sound controls and Back also consumed fixed height outside that area. Content could exhaust the available space.
- `DominoCafeHUD.cpp` put the entire game menu, including heading and Resume/Main Menu, inside one ScrollBox. Navigation disappeared when the user scrolled long mobile settings.
- `DominonlineAccountWidget.cpp` sized its profile directly in viewport UI units while the menu used a scaled 1280×720 design canvas. It also stacked all account actions in the summary card. Profile proportions varied relative to menu controls.
- Desktop HUD camera/menu/audio buttons shared 222 design units. The Azerbaijani Seated caption did not fit. Long turn captions did not wrap inside their panel.
- The first GAME002B D3D11 review exposed a wrapped hand-end Continue caption extending beyond its button and a full account sheet whose Back action scrolled below the viewport.
- That review also exposed the level-up XP remainder/bar below the result scroll fold. The progression region was moved into the fixed reward footer.
- A later 1920×1080 profile review caught a retained scroll offset after closing and reopening the account sheet. Closing now resets the account ScrollBox to the top; the rendered fixture asserts this on every reopening.

## Implemented repair

Settings now use bounded header/content/footer composition. Profile actions use the existing account sheet, the profile summary shares menu scaling, and navigation has explicit compact proportions. Hand-end and reward footers remain accessible. HUD labels wrap and its top control group is wider. Shared style helpers configure clipped scroll content and cache the brand font.

Existing logo, environment, characters, 3D domino assets, gameplay rules, authentication and reward authority remain in use. No new decorative artwork was generated.

The repository already contained extensive user changes. This phase edits the existing source in place without Git clean/reset/stage/commit. See the master report for the phase's changed file list and final evidence.
