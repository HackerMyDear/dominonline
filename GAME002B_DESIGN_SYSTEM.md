# GAME-002B shared design system

The existing `DominoPresentationStyle.h` remains the central style source. The walnut, charcoal, ivory and antique-gold palette is preserved. Standard buttons use rounded outlined brushes with distinct normal, hover, pressed and disabled states. Slate's keyboard focus behavior remains enabled through normal UButton focus support.

Shared layout values now include 44-unit compact control height, 48-unit footer reference height, 20-unit panel inset and 6-unit row gap. Standard vertical button padding is reduced to 9 units. Settings rows use height-constrained SizeBoxes rather than unconstrained large buttons.

`ScrollContent` consistently disables overscroll, clips content at the scroll boundary, exposes a scroll indicator, and scrolls focused descendants into view. It is reused by main settings, game settings, results and QA output.

Brand text uses the existing Cormorant Garamond font asset. The runtime UFont is now cached once instead of being recreated for every label. Body controls retain the existing sans-serif font/composite fallback; Ə/ə come from the existing project font. The profile's XP and Coin summary now use body text while the name/brand remain distinct. The rendered profile fixture includes all requested Azerbaijani glyph pairs.

Reusable existing patterns continue to provide primary/secondary buttons, panel borders, reward cards, XP bars and vector icons. A small vector trophy motif was added to the existing glyph widget for the reward presentation. It changes no domino mesh or material.
