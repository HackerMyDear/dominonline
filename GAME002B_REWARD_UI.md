# GAME-002B GAME-001 reward presentation

The same `UDominonlineRewardWidget` remains in use. It now has a compact trophy motif, clearer outcome/score hierarchy, separate XP/Coin cards, and a fixed footer containing the XP remainder/progress bar and navigation. Moving progression out of the scroll body fixes the initial rendered level-up case where the 40/100 XP remainder was below the fold.

Preview animation can be replayed with ANİMASİYANI TƏKRARLA. ANA MENYU / RESET PREVIEW and Escape close/reset the visual preview. These preview actions do not finish/restart a real match. Animation updates stop once the 2.4-second preview reaches its final state.

Production reward lookup/claim/retry/duplicate-receipt handling and server profile refresh are preserved. The production widget retains its existing close route. A production rematch launcher is not added: the trusted receipt does not establish a safe local replay route for a completed multiplayer match. The new replay action is explicitly animation replay in developer preview mode.

**BLOCKED — production final-score/outcome and rematch expansion:** the existing GAME-001 receipt schema contains reward choice state (`pending`, `normal_claimed`, `rewarded_claimed`), not a verified victory/defeat or final score. The 107:88 / 88:107 headings and animations are therefore explicitly preview data. A live match-context/navigation contract is required to extend this safely; this phase does not invent live scores, infer a win from XP, or launch an unverified multiplayer rematch. Production XP/Coin cards and claim/error presentation receive the shared styling; the detailed victory/defeat animation and replay are the real widget's developer preview path. This part of the broader request is not claimed as complete live-match integration.

The GAME002B visual fixture uses `PresentPreview` with simulated data and no claim calls. It asserts unchanged profile XP, Coin balance, session-store write count and mock network-send count. The separate GAME-001 no-persistent-mutation and reward unit tests are also rerun. No SaveGame, Supabase or Cloudflare balance is written by opening the widget.
