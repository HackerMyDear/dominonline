# QA-001 Control Center

## Opening

1. Open the project in Unreal Editor and start **Play** in **Standalone Game** mode.
2. Keep the Standalone PIE window at the local main menu and focus its viewport.
3. Press `~`, enter `DominoQA`, then press Enter. The dashboard toggles open/closed.
4. Use the left navigation and the buttons in each module. **CLOSE QA** dismisses the panel. The console command toggles it again.

The command is intentionally rejected in Editor world, client/listen-server PIE, non-local controllers, and Shipping. The supported game world is local Standalone PIE only.

## Panel behavior

The UMG panel uses the game's charcoal, walnut and gold presentation helpers and Azerbaijani catalog. Desktop layout has a vertical module rail. Portrait layout switches to a horizontally scrollable navigation rail; the workspace itself scrolls. Buttons are normal focusable UMG buttons and can be reached with keyboard Tab/arrow navigation as supported by Slate.

The header displays safe environment, an account-session boolean, and the public match snapshot. The footer provides reward-preview reset, sanitized report export, local history clear, and close. Last test request and recent actions are shown in the panel. Automation outcomes are not guessed: the request remains QUEUED until the final result is read in Unreal's Automation/Output Log.

## Modules

The 12 modules are Match Control, Domino Rules, Bot AI, Rewards & Levels, Profile & SaveGame, UI & Animations, Camera & Presentation, Local Multiplayer, Network Faults, Performance, Automated Test Runner, and Logs & Reports. Each page labels availability and explains known gaps. Buttons dispatch existing tests or existing safe APIs; unsupported scenarios are marked NOT IMPLEMENTED in the page text and reports.

## Safety response

When an account session exists, the panel shows **READ ONLY** and refuses the offline bot match and LocalMock startup. Preview reward data remains presentation-only. LocalMock controls cannot act on UDP/WebSocket. The panel does not support account logout/login or profile mutation.

For panel implementation boundaries and the feature inventory see [QA001_ARCHITECTURE.md](QA001_ARCHITECTURE.md). Azerbaijani quick instructions are in [QA001_USER_GUIDE_AZ.md](QA001_USER_GUIDE_AZ.md).
