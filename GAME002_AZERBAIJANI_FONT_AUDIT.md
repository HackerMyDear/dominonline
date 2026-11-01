# GAME-002 Azerbaijani Font Audit

## Findings

- The existing style helper composes the base UI font with the project's bundled `FF_V2_Brand` font for Azerbaijani `Ə/ə`.
- Text routing and culture changes use `DominoText` and `DominoTextCatalog.inl`; the new match-result heading, reward-card captions and changing XP/coin values have catalog entries.
- Existing Azerbaijani strings continue to use UTF-8/TCHAR literals and the established az/en catalogue. Account XP now displays the real remaining XP and labels progression as a server profile.
- Account name, level, XP, Coins and progression percentage remain sourced from `UDominonlineAccountSubsystem`; no hardcoded profile placeholder was added.

## Status

Source/catalogue audit: **PASS**. Font glyph rendering, clipping and lower-resolution text legibility: **NOT VERIFIED** without D3D11 capture.
