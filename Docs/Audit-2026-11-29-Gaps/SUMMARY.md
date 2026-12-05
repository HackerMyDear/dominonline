# Gap audit 2026-11-29 (Gemini 4 Neon High, verified by Claude)

Raw report: RESULT_GEMINI.md. Every item below was checked in the code before fixing.

## Fixed (uncommitted)
| # | Problem | Fix |
|---|---|---|
| C2 | "Play again" shown after online matches; it started an offline computer game | DominoMatchEndWidget::Present: no rematch for Cloudflare or hosted matches |
| C3 | Quick Play errors had `?` instead of Azerbaijani letters (4 strings) | DominoQuickPlaySubsystem.cpp strings restored |
| C4 | Quick Play stuck on "Match found! Connecting..." if the room connection failed (no Cancel) | Main menu tick: terminal ConnectionFailed -> DisconnectTransport + FailMatchedJoin |
| C1 | Tapping a notification on a cold start showed the guest wall; invite pushes opened Friends, covering the invite banner | Deep link deferred (30 s) until the saved sign-in is ready; Room/match pushes now just close the friends sheet so the banner shows |
| C6 | Friend requests by player ID had no attempt limit | Migration 20261129140000: 30 lookups/hour (misses count), `social_lookup_limit` message |
| I5 | Friend invites suppressed 23:00-09:00 Baku | Same migration: quiet hours only for daily/tournament pushes |
| I4 | A failed push-device registration was never retried | DominoPushSubsystem: retry 30 s after a failed register |
| I2 | FvB lobby never showed whether the automatic invite was sent or failed; toast said the game auto-starts | Lobby shows the social message; toast now says to press «Başla» |
| I3 | FvB "Dostu dəvət et" stayed enabled after the friend joined | Disabled at 2 players |
| I7 | One tap on "ANA MENYUYA QAYIT" left a live online match | Second tap within 4 s required in live online matches |
| m2 | IDs pasted as "1234-5678" or with non-breaking spaces fell back to name search | Dashes and all whitespace stripped |

## Not fixed (decisions / bigger work)
- C5 Rejoin after the app is killed (Quick Play / FvB): needs a "return to match" endpoint + banner. Bigger task.
- C7 match_id visible in the push payload of the invited friend only. Low risk (recipient is the invited friend); fix later by sending the invite id.
- I1 Foreground probe while Connected (frozen board after phone unlock until keepalive). Needs transport work + device test.
- I6 Phone clock skew can hide invites (expires_at vs local clock).
- I8 Rewards if the player leaves the result screen early (needs a pending-rewards check on login).
- I9 Seat badges show "Partner/Left/Right" instead of names / "Bot".
- I10 Offline coin farming via scripted begin/finish_offline_match + achievements (economy decision).
- Missing features: report/block player, rename display name, forgot password, FvB list capped at 6 friends.
- Minor: some new strings not in the text catalog; portrait ID header; Android back button in lobby/match end.
