# GAME-002B gameplay HUD

The camera/menu/sound group was widened from 222 to 312 design units, keeping it clear of the centered score card. Captions use readable body text and less vertical padding. Long Azerbaijani turn labels now wrap inside their own panel at 15-point type; the partner caption is shortened to YOLDAŞIN NÖVBƏSİ and the desktop turn panel is 160 units high to retain the timer/open-end hints. Score, timer, player status, hand input and PASS routing remain driven by the existing public/player state.

The desktop overhead camera moves slightly closer to the felt, from local (-118,0,240) to (-110,0,226), with FOV 64 instead of 68. Front-end and portrait composition retain their existing paths. Fit Table, orbit constraints, projection-based hit testing and tile identity are preserved. No 3D domino dimensions, pip geometry, materials or gameplay scoring were changed.

The rendered review uses real cafe geometry and real tile actors. After the offline timer check, a connected 14-tile presentation fixture is built through the pure board-placement API and displayed in the paused disposable test world. This screenshot fixture is explicitly presentation testing, not a 14-move gameplay integration claim. The separate gameplay/bot regressions exercise actual authoritative rules.

Rendered overhead/player-perspective screenshots and camera regression results are listed in the final reports.
