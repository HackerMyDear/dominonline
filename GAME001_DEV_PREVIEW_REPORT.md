# GAME-001 Developer Reward Preview

Date: 2026-10-16

## Existing GAME-001 implementation

The production reward flow is implemented by `UDominonlineRewardSubsystem` and its `UDominonlineRewardWidget`. It receives an opaque completed-match ID, retrieves the trusted reward event, and sends a separate claim request before presenting the receipt. The existing widget presented Coin/XP totals and a level-up message, but it did not provide match-score fixtures, a progression bar, or a progression animation.

The preview uses that same reward widget, `DominoPresentationStyle`, and `DominoText` localization. It does not create a screenshot or replace the production reward flow.

## Preview behavior

| Action | Simulated result | Simulated reward | Final XP presentation |
|---|---|---|---|
| Preview Victory | 107:88, victory | +50 XP, +20 Coins | Level 1, 50/100 XP |
| Preview Defeat | 88:107, defeat | +20 XP, +5 Coins | Level 1, 20/100 XP |
| Preview Level Up | 107:88, level-up showcase | Starts at Level 1, 90/100 XP; awards +50 XP | Level 2, 40/100 XP; 60 XP to Level 3 |

The result screen animates the outcome and score, counts XP and Coins upward, and animates the XP bar. The level-up case fills Level 1, transitions to Level 2, then animates its 40/100 progress. The screen is explicitly labeled as test data and says that no reward is granted.

The preview is presentation-only. It leaves the account profile and progression cache unchanged, does not call a reward endpoint or create a transaction, and does not modify SaveGame, Supabase, Cloudflare, or live match state. Reward claims are hidden and guarded while preview data is displayed. The panel is available only in standalone PIE from the main menu; it is rejected in standalone game sessions, active matches, client PIE, and listen-server PIE. Preview state is cleared when reset or when its PlayerController ends play.

The UI and console entry point are compiled under `WITH_EDITOR && !UE_BUILD_SHIPPING`; Shipping builds do not contain the controls or preview entry point.

## Build and automation

Windows Editor build passed with Unreal Engine 5.8:

```powershell
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat' DominonlineEditor Win64 Development `
  -Project='C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Dominonline.uproject' `
  -WaitMutex -NoHotReloadFromIDE -NoXGE -MaxParallelActions=1
```

The serialized worker setting avoids this machine's limited paging-file capacity during parallel C++ compilation.

Automation results:

- `Dominonline.RewardPreview.Unit.NoPersistentProfileMutation` — **Passed (1/1)**. Exercises victory, defeat, and level-up fixtures; confirms scores, rewards and resulting progression; confirms account profile, progression, reward state, session-store write count and network request count do not change; confirms reset is safe to repeat.
- `Dominonline.Reward.Unit` — **Passed (3/3)**. Existing trusted reward protocol, claim/retry, duplicate receipt, and error-path regression coverage.

Logs are in `Saved/Logs/GAME001_RewardPreview_Automation.log` and `Saved/Logs/GAME001_Reward_Automation.log`.

## Open and use the QA panel

1. Open the project in Unreal Editor. Set **Net Mode → Play Standalone**, **Number of Players → 1**, then launch **New Editor Window (PIE)** and remain at the main menu. The separate-process **Standalone Game** mode is not PIE and is rejected.
2. Focus the PIE viewport, press **`~`** to open the Unreal console, type **`DominoPreview`**, and press **Enter**. The GAME-001 QA panel appears.
3. Choose **PREVIEW VICTORY**, **PREVIEW DEFEAT**, or **PREVIEW LEVEL UP**. The real reward result widget plays the selected test presentation.
4. Choose **RESET PREVIEW** on the result screen to close it. Use `DominoPreview` again to reopen the QA panel. **CLOSE QA PANEL** dismisses the panel without opening a result.

The entry command is intentionally unavailable outside standalone PIE at the main menu.
