# GAME-002B hand-end result

The hand-end modal is now 1072×576 desktop design units with charcoal presentation, a fixed winner/reason heading, bounded score details, and fixed updated score/confirmation footer. It retains the two-column team grouping and all four players' resolved remaining tiles.

Visual tile faces in the summary are compacted to 30×53 design units on desktop; this does not alter any physical tile mesh. Team totals and awarded points remain prominent. Carry-in/carry-out, the special double-blank rule note and next-starter explanation remain present and scroll when necessary.

The initial rendered review caught the Continue text wrapping beyond the 56-unit button. The footer now uses a 17-point single-line NÖVBƏTİ ƏL / NÖVBƏTİ SET action. The underlying result serial, confirmation routing, server deadline and score builder are unchanged.

The screenshot fixture is produced with `FDominoHandOutcomeRules` and `FDominoHandEndSummaryBuilder` in a disposable visual session. Existing HandEnd unit tests remain the authority/flow validation.
