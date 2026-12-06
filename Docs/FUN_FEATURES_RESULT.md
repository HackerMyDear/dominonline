# Plan items 9–11: chaos cafe, text commentator, avatar emotions (2026-12-05)

Status: built and tested on PC. **Not committed, not packaged, no phone test.**
Gemini could not help: Google returned 403 "this service has been disabled in this account for violation of Terms of Service". All the work below was coded by Claude.

## 9. Chaos cafe (`EDominoVariant::Chaos`, 1v1, offline)
The game uses 1v1 Bazar rules, but each hand draws one surprise rule. The same rule never comes up twice in a row.
- Fives festival: open ends that add up to a multiple of 5 score points.
- Threes festival: open ends that add up to a multiple of 3 score points.
- Open market: the next market tile is shown face up.
- Doubles day: every double placed gives +10.
- Market closed: no drawing in this hand.
- Double points: the hand's points count twice.
- Short hand: 5 tiles each instead of 7.

The target is 101. There is a new card on the "Yeni oyun növləri" menu ("Xaos çayxanası", with Rules and Start). The HUD shows "Bu əlin sürprizi: …".

Code: `DominoVariantRules.{h,cpp}`, `DominoVariantWidget.{h,cpp}`, `DominoVariantMenu.cpp`, `DominoMainMenuWidget.h`. Test: `Dominonline.Variant.Chaos`.

Not done: the 5-second blitz (it needs a variant timer), and online play (the Worker supports only 4-seat block).

## 10. Text commentator
- `DominoCommentator.{h,cpp}` is pure logic. It compares presentation states and picks one moment: match start, double, pass, last tile, fish, draw, hand won, big hand (≥30), comeback, match won. Each moment is split into us/them.
- Lines are in `DominoCommentatorLines.inl`: 42 lines, in Azerbaijani and English.
- The HUD shows a caption pill under the result banner (`CafeCommentary`), in both portrait and landscape.
- Big moments always show. Table chatter (doubles, passes) shows at most once every 7 seconds, and only about half the time.
- In-game menu → SƏS → "Şərhçi: açıq/bağlı" (stored in GameUserSettings; on by default).
- Tests: `Dominonline.Commentator.Events`, `Dominonline.Commentator.Lines`.
- Not shown in the 1v1 variant screen yet.

## 11. Avatar emotions
- **One tile left:** sweat drops run down the temples (two small glossy drops, in a loop), and the character gives a short nervous fidget. The wiring is `SetPublicHandCount(1)` → `SetNervous`. It works for every opponent and the selfie avatar, because it uses the CC eye bones.
- **Fish win:** a long smile (2.6 s Win reaction; on the main characters this includes the Joy face morph).
- **Sipping tea while waiting:** this needs a new seated clip. It was offered as a separate session ("Tea-sip idle animation"). The Rodin avatar clips HappyIdle/SadIdle/TauntWatch are standing poses, so they were not used at the table.
- Rendered check: `Dominonline.Fun.Visual.Captures` saves screenshots to `Saved/FunFeatures/Screens/`.
