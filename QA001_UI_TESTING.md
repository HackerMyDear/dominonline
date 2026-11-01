# QA-001 UI Testing

## Real widget preview

The UI & Animations page opens the GAME-001 production result widget for victory, defeat, and level-up preview using test-only values. It is not a separate screenshot or substitute panel. `DominoText` and the existing presentation style are used, with Azerbaijani catalog entries for dashboard navigation, descriptions, statuses, and actions.

## Responsive checks

The dashboard switches from left navigation to a horizontally scrollable portrait navigation rail and keeps workspace content scrollable. `Dominonline.AndroidHotfix.Unit.ResponsiveLayout` checks 11 logical desktop, wide, short-landscape and portrait design presets. It is a layout math assertion test; it does not validate the rendered pixels.

## Not verified in this phase

D3D11 rendered dashboard/reward screenshots, pixel clipping/overlap, text overflow, safe zones, DPI behavior, focus-by-keyboard acceptance, and animation timing in a rendered game window were not captured. Null-RHI test results are not accepted as visual validation. Profile/settings/how-to-play/room/loading/error/empty/confirmation previews and viewport selection controls are not implemented in this dashboard.

Current status: responsive logical assertions PASS; rendered UI acceptance NOT VERIFIED. See [GAME002_RENDERED_VALIDATION.md](GAME002_RENDERED_VALIDATION.md) for the prior phase's rendering status as well.
