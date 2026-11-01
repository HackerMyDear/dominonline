# GAME-002B settings repair

## Main settings

The desktop settings modal uses a centered 672×460 design rectangle. Its title and Back remain outside the bounded ScrollBox. Sound, volume and language controls are inside the scroll content. Volume minus/plus use their natural compact width. Room and how-to-play modals keep larger independent dimensions; existing mobile keyboard handling is retained.

Settings apply through existing audio, language and orientation APIs. No decorative options were added. Desktop users receive a clear explanation that mobile orientation is selected on mobile devices. Mobile-only orientation controls are hidden in desktop builds.

## Game menu

The desktop game modal is 640×572 with a fixed heading, clipped scroll content, and fixed Resume/Main Menu footer. Categories describe Display, Camera/Controls, Sound and Language. Fit Table, Reset Camera, sound toggle and language actions use existing implementations. Android retains orientation, gyroscope and sensitivity controls; those rows are hidden on Windows.

Escape toggles the game menu and closing it restores focus to the HUD camera control. Main-menu modals focus Back and restore menu focus on closing. The account sheet and reward panel also support Escape.

Reopening game settings, main-menu modal content and the account sheet resets their scroll position. The repeated-resolution render review exposed retained offsets in reused widgets; the fixture now asserts that the profile and game settings open at offset zero before deliberately scrolling them.

## Timer behavior

Production settings code does not pause the world or modify a match deadline. The visible notice explicitly says that the timer continues in both offline and online matches while the menu is open. The rendered fixture verifies the real offline clock advances while settings remain open and the deadline is unchanged. No live online session was opened; the shared UI path has no networking-specific pause branch.

Actual rendered footer and ScrollBox bounds are asserted by the GAME002B visual automation. Scrolled screenshots are included for the game settings and account sheet. Final results and artifact paths are in `GAME002B_RENDERED_QA.md`.
