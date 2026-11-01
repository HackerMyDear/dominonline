# GAME-002B QA panel styling

The existing QA-001 dashboard reuses the revised shared style. Sidebar captions use body text, the active module is highlighted, footer actions have equal widths, the public match status wraps, and the action/error history is bounded inside its own 62-unit scroll region. Workspace scrolling cannot cover Close/Reset/Export actions.

Escape closes the dashboard and the existing input-mode restoration remains in place. `DominoQA` remains compiled only for non-Shipping Editor use and opens only for a local Standalone PIE controller. Account/transport safety gates were not relaxed. All module availability labels remain partial/not implemented where appropriate.

The D3D11 visual fixture constructs the real dashboard in an isolated standalone game test. Its header correctly says the environment is BLOCKED because it is not PIE; no dashboard mutation action is invoked there. The screenshot validates presentation only. `Dominonline.QA.ControlCenter.SafetyGates` separately validates the allowed and denied contexts. Actual QA workflows continue to require Standalone PIE.

## Exact opening method

Open `/Game/Maps/CafeGameplay_V2` in Unreal Editor. In the Play dropdown set **Net Mode → Play Standalone**, **Number of Players → 1**, and choose **New Editor Window (PIE)**. Focus that game window, open the console with `~`, enter `DominoQA`, press Enter, then dismiss the console. Choose **MÜKAFATLAR VƏ SƏVİYYƏLƏR** for the three real GAME-001 preview actions. `DominoPreview` opens the dedicated reward preview panel directly. Remain on the main menu for reward previews.

The separate-process **Standalone Game** play mode is not PIE and is rejected by the existing guard. This distinction corrects the older QA-001 guide's wording. Selected Viewport PIE also satisfies the world guard when its Net Mode is Standalone; the new-window procedure is recommended for easier resizing.
