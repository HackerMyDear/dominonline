# DOMINONLINE — Official branding integration

Date: 14 October 2026 (Asia/Baku)

## Supplied artwork and transparency

Canonical source: `C:\Users\Senan Ehmedov\Downloads\Azərbaycan üslubunda ikiqat bir dominolu emblem.png`.

The supplied image is **1254 × 1254 RGB without an alpha channel**. Its checkerboard is baked into the raster. The original is preserved byte for byte in `ArtSource/UI/V2/Branding/Original/Dominonline_Official_Original.png`.

Canonical SHA-256: `5e18ad619cebf19c7141bf2409d36bf44ea11359e9192d365a834a37817e11f2`.

The transparent derivative removes exterior checkerboard and the enclosed checkerboard hole inside the hookah hose. The source RGB is unchanged at original resolution. Ivory domino faces, pips, character details, gold borders and lettering remain. Edge alpha is softened slightly. Faint steam was flattened into the checkerboard; its exact original alpha cannot be recovered. The derivative retains the supplied steam pixels with estimated soft alpha. No artwork was regenerated or repainted.

Outputs in `ArtSource/UI/V2/Branding/`:

- `Dominonline_Official_Transparent.png`: original-size RGBA derivative.
- `T_Official_Dominonline.png`: optimized 1024 × 1024 UI source.
- `Dominonline_Icon_Foreground.png`: 512 × 512 central double-one domino composition.
- `Official_Logo_Dark_Preview.png`: alpha composited over the charcoal menu color.
- `manifest.json`: source identity, alpha statistics and exact icon crop.
- `prepare_official_brand.py`: repeatable deterministic preparation.
- `import_official_brand.py`: guarded import into the branding asset folder.
- `validate_official_brand.py`: asset/resource validation, including embedded Windows PE icons.

Imported asset: `Content/UI/V2/Branding/T_Official_Dominonline.uasset`.

Texture configuration: UI group; RGBA UI compression (`TC_EditorIcon`); bilinear filtering; clamp addressing; sRGB; no mipmaps; alpha retained; maximum size 1024; never streamed. Approximately 4 MiB for an uncompressed 1024 RGBA texture. Existing `/Game/UI/V2` always-cook configuration already covers this new asset; no cook was performed.

## Main menu

The cafe menu title and legacy fallback title use the official texture in a ScaleToFit container with explicit square desired size. The cafe layout keeps the detailed logo prominent: 380 design units in landscape and 420 in portrait. The existing SafeZone and responsive design canvas remain in use. Account/header and navigation controls remain clear. Opening a subpanel or the friend-room keyboard hides the main logo; closing the panel recalculates layout and restores it.

Modified menu files: `DominoCafeMenu.cpp`, `DominoMainMenuWidget.cpp`.

## Branded transitions

New `DominoBranding.h/.cpp` implement a GameInstance subsystem that survives map changes. One viewport Slate overlay blocks input while a destination is unready. A separate MoviePlayer widget covers blocking map loading. The official logo retains its aspect ratio over a dark background with brass text, mobile safe areas and existing Azerbaijani font support.

- Short smooth fade-in (0.12 seconds), readiness-controlled hold, fade-out (0.18 seconds).
- Main menu → friend lobby: host OpenLevel/listen and authorized client travel.
- Lobby → gameplay: host request plus replicated phase observation on clients.
- Gameplay → lobby: existing authoritative phase observation when it returns to WaitingForPlayers.
- Gameplay → main menu: existing room leave/local map-return routes.
- Other relevant local/client map loading: PreLoadMap/PostLoadMap fallback.
- Destination readiness requires the new world, local controller, player state, game state and HUD. Gameplay requires the local hand, or the initialized existing initial shuffle. The overlay reveals the shuffle instead of hiding its whole animation.
- PostLoadMap refreshes opacity before the first resumed Slate draw.
- Duplicate viewport overlays are removed before adding one.
- Travel/network failures clear the overlay and restore viewport focus. Remote client disconnect/identity mismatch events do not tear down a listen host's transition.
- A stalled load exposes a localized cancel-and-return button after 8 seconds. Cancellation aborts the pending net game before invoking the existing menu return. It does not use an arbitrary timeout to reveal an unready destination.
- Camera touch polling is suppressed while the overlay owns input; held gestures must release before gameplay gestures resume.

No account, token, room protocol, game rule or mesh/material changes are made by the transition subsystem. Existing friend-room limitations still apply: it does not add live-match rejoin support or a new return-to-lobby gameplay action. The phase return hook covers that destination when the existing game flow supplies it.

Integration files: `DominoPlayerController.h/.cpp`, `DominonlineFriendRoomSubsystem.cpp`, `DominoTextCatalog.inl`, `Dominonline.Build.cs` (MoviePlayer dependency).

## Application icons

The launcher composition uses only the supplied logo's central domino and gold rim (source crop x=435..952, y=441..805). It is intentionally readable at small sizes and does not create a new mascot.

- Android legacy PNGs: `Build/Android/res/drawable-{ldpi,mdpi,hdpi,xhdpi,xxhdpi,xxxhdpi}/icon.png`, sizes 36/48/72/96/144/192; default drawable icon 48.
- Android adaptive foregrounds: matching density folders, `dominonline_icon_foreground.png`; 108 dp layers, artwork within the 66 dp safe center.
- Adaptive resource: `Build/Android/res/drawable-anydpi-v26/icon.xml`.
- Adaptive charcoal background: `Build/Android/res/values/dominonline_brand.xml`.
- `DominonlineBrand_Android.xml` supplies the roundIcon manifest reference through its own AndroidPlugin receipt; existing account/OAuth UPL remains intact.
- Windows: `Build/Windows/Application.ico`, 16/24/32/48/64/128/256 frames. Unreal's established project icon mechanism embeds these in the Win64 executable.

Existing build resources were inspected before preparation; unrelated icon/branding resources were not replaced.

## Validation

All final checks passed. Evidence is under `Saved/BrandingValidation/`.

- **Win64 Development game build:** success, `Win64Build4.log`; `Binaries/Win64/Dominonline.exe` includes the official derived Windows icon. Final game compilation emitted no C++ compiler warnings/errors.
- **Win64 Development Editor build:** success, `EditorBuild7.log`; final compilation emitted no C++ compiler warnings/errors.
- **Regression automation:** 53/53 successful, `Regression2.log`, process exit 0. Includes branding fade/asset/localization, mobile usability/camera, seat lobby, game flow, vs-computer, PASS/timer, account unit behavior, friend-room unit behavior, table placement, HUD, replication and audio asset integrity.
- **Rendered D3D11 visual automation:** success, `Visual2.log`, process exit 0; 36 PNG captures in `Screens/`. Portrait/landscape menus, localized branded transitions, actual standalone map returns, initialized shuffle reveal, travel/network failure cleanup, and pending-net-game cancellation assertion passed. Screenshot 34 and the gameplay-to-lobby phase observer use isolated presentation fixtures; they do not claim a newly implemented gameplay reset flow.
- **Asset/icon validator:** 51/51 successful, `AssetValidation.json`. Original source identity, unchanged RGB, derivative alpha, UI size, Android density/adaptive resources and all Windows ICO frames passed. The final executable's resource group 123 embeds every 16–256 px image byte for byte from the project ICO.
- **Real encrypted multiplayer loopback:** four separate Win64 processes (one listen host, three clients) successfully traveled to lobby, occupied seats 0–3, became ready, started a match and each received seven private tiles. Replicated phase, turn, player names, readiness, occupancy and teams matched across all four public snapshots. Lobby/gameplay overlays released for every process (2 map loads, 3 completed transitions each). Three clients then returned to their local menu, followed by the host; all four returned with cleared room metadata and released overlays (3 map loads, 4 completed transitions each). Evidence: `Network/Validation.json`, `seat0..3.json`, `return0..3.json`, and process success markers. The temporary transport grant was removed and all fixture processes stopped.

This loopback test covers actual Unreal encrypted transport and host/client map travel. It does not cover Supabase room discovery over the internet, OAuth/email services, four physical phones or MoviePlayer rendering on Android. The rendered desktop tour covers visual presentation; the NullRHI multiplayer probe covers readiness and overlay release.

Key captures: `31_OfficialMenu_Landscape.png`, `32_OfficialMenu_Portrait.png`, `33_OfficialTransition_Gameplay_Portrait.png`, `34_OfficialTransition_Lobby_Landscape.png`, `35_OfficialMenu_AfterTravelAndFailures.png`, `36_InitialShuffle_AfterBrandFade.png`.

Nonfatal installed-Editor startup/widget registration and asset-compilation memory messages remain in runtime logs. They did not fail automation. These were not addressed by unrelated engine/plugin changes. The original flattened steam's approximate alpha and physical Android validation remain the material branding limitations.

Validation code: `DominoBrandingTest.cpp`; opt-in extension to the existing `DominoAndroidHotfixVisualTest.cpp` (`-DominoBrandTour`); opt-in counters and staged menu return in `DominoNetworkFixture.cpp` (`-DominoBrandNetworkValidation -DominoBrandReturnValidation`). Default network/visual fixture behavior remains unchanged.

## Physical Android checks remaining

After a separately authorized Android build:

1. Inspect launcher icons with circle/squircle masks and several launcher sizes.
2. Inspect portrait/landscape menu and loading logo on devices with cutouts and different DPI.
3. Host a friend room; join from three clients; choose seats and start. Confirm fades complete and input recovers on every phone.
4. Return clients and host to menu; exercise any existing gameplay-to-lobby flow.
5. Interrupt Wi-Fi/host connection during loading; cancel a slow join; ensure no late join or stuck input.
6. Verify low-end device performance, app background/resume and localized loading text.
7. Smoke-check gyroscope, touch orbit, domino selection/PASS, Google OAuth and email OTP alongside branding. These have not been physically tested in this task.

## Scope and working tree

Pre-existing modified/untracked files were preserved. Baseline status is `Saved/BrandingValidation/PreexistingWorkingTree.txt`. Approved domino assets and rules, camera preferences, seat selection, PASS, Supabase authentication and registration/OAuth integration were retained. No files were staged or committed; no reset, clean or broad restore was used.

**No APK, AAB or OBB was built. No Android cook, packaging, signing or archiving was performed.**
