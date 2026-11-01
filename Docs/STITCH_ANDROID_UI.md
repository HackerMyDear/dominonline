# Stitch Android UI

Reference: `stitch_dominonline_mobile_ui_design/` (Google Stitch export).

The native Unreal front end now shares the reference's walnut surfaces, emerald
cards, ivory text and gold primary actions. Epilogue Bold and Plus Jakarta Sans
Regular are bundled as inline FontFace assets with Azerbaijani glyph support.
The menu background, carpet edge and symbols use vector drawing and the existing
project logo. They do not depend on downloaded images at runtime.

## Screens

- Home: live account welcome, gold Play action, game-mode cards and five-button navigation.
- Play modes: computer practice, online rooms and LAN routes.
- Friends: supported online/LAN room choices for authenticated players; Guest information prompt in Guest mode.
- Room browser and seat lobby: existing live room data and four-seat mechanics.
- Settings, account, sign-in, registration, OTP and password sheets.
- Inventory/shop/gifts, tournaments, bracket/notifications and match rewards.

Illustrative balances, friend presence, daily streaks and prize pools from the
Stitch mockups are not treated as game data. Account, catalog, tournament and
room information continue to come from the existing subsystems.

## Android layout

The existing Android portrait front end is retained. A SafeZone and ScaleBox
contain a 720-unit portrait design with dynamic height and a 1280x720 landscape
design. Phone navigation and main controls reserve approximately 96 logical
units at the 720-unit width. Content scrolls inside bounded panels, while the
back action stays outside the scroll area. Inventory tabs reflow into two rows.
Android Back and existing keyboard/IME adjustment behavior are supported.

## Verification and previews

Run `tools/validate_stitch_ui.ps1` after building DominonlineEditor. It runs the
menu/navigation and responsive tests plus isolated native UMG screenshot tests.
The screenshot fixture uses in-memory transports and synthetic test data.

Outputs:

- `Saved/StitchUI/summary.json`
- `Saved/StitchUI/Automation/index.json`
- `Saved/StitchUI/Screens/` (1280x720, 360x800 and 720x1280)

The screenshots are Win64 D3D11 renders of the actual widgets. Physical Android
device validation and a new APK package are separate steps and are not implied
by these render checks.

Font source files, OFL licenses and reimport instructions are in
`ArtSource/Fonts/Stitch/`. Font assets live under the existing cooked
`/Game/UI/V2/Fonts/Stitch` directory.

## Validated on 23 October 2026

DominonlineEditor Win64 Development built successfully. The final D3D11 run
passed all 10 selected tests (one expected warning from the guest cleanup-failure
fixture, zero failed tests). All 42 PNG files were checked for output dimensions:
14 each at 1280x720, 360x800 and 720x1280. Key home, settings, game-mode,
inventory, tournament, notification and lobby renders were visually inspected;
text overflow, stretched icons and missing nested account context were repaired.

Previews use synthetic test accounts and tournament/catalog data:

- [Home, phone](../Saved/StitchUI/Screens/MainMenu-360.png)
- [Home, landscape](../Saved/StitchUI/Screens/MainMenu-1280.png)
- [Play modes](../Saved/StitchUI/Screens/PlayModes-360.png)
- [Friends](../Saved/StitchUI/Screens/Friends-360.png)
- [Settings](../Saved/StitchUI/Screens/Settings-360.png)
- [Seat lobby](../Saved/StitchUI/Screens/OnlineLobby-360.png)
- [Shop/inventory](../Saved/StitchUI/Screens/Shop-360.png)
- [Tournament arena](../Saved/StitchUI/Screens/Tournament-360.png)
- [Account details](../Saved/StitchUI/Screens/ProfileDetails-360.png)

Original UI build log: `Saved/StitchUI/editor-build.log`. Automation report and
summary are in the output paths above.

MASTER 10.5 subsequently packaged the complete Stitch UI together with Android
staging transport, TLS, retry and Guest feature guards. Its APK passed signature,
CRC, native alignment, cooked font and packaged configuration checks. See
[MASTER 10.5 report](../MASTER_10_5_STITCH_NETWORK_REPORT.md) for the artifact,
SHA-256 and 18-test results. Shop/inventory, tournaments and Friends show a
localized Guest information prompt without RPC calls; pending verification of
an existing account preserves forms. Physical Android validation remains
UNTESTED.

Physical Android testing subsequently revealed the manual exposure lock's black
3D-world regression. The current correction uses mobile-supported Histogram
exposure at +2.2 EV, adaptive limits and a physical table light. See the
[exposure hotfix report](../MASTER_10_5_EXPOSURE_HOTFIX_REPORT.md) for actual
world-only ES3.1 renders and the replacement Android artifact.
