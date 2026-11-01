# GAME-002B main menu and profile

The existing official logo remains on the left. The primary play card occupies 456×184 design units with a 440×168 action; it has less vertical bulk and a single readable KOMPÜTERLƏ OYNA caption. The five secondary actions use equal 234×96 cards across the bottom band: OTAQ AÇ, DOSTA QOŞUL, NECƏ OYNAMALI, AYARLAR, ÇIXIŞ. Existing callbacks are retained.

The profile summary on the right uses the same 1280×720 scale reference as the menu. It contains a semantic account glyph, larger display name, within-level XP progress and remaining XP, a separate Coin line, XP bar and HESAB action. Within-level progress is derived from existing server progression bounds; stored profile values are not rewritten.

Account actions were moved from the dense summary stack to the existing account sheet. Cosmetics, tournaments, authorized admin entry, password settings and logout remain reachable there. The sheet now has a fixed top-right Back action, Escape returns to the summary, and closing resets its scroll position so reopening reveals the heading. When a menu modal opens, the account overlay is hidden and restored on Back so it cannot cover the settings workspace.

The UI does not create an account or grant XP/Coin. Visual review uses a disposable in-memory mocked account named Əli Şahin · QA. Its glyph sample and profile values are test content.
