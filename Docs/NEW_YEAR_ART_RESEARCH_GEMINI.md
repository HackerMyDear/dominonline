# Dominonline — "Yeni İl" Season (15 Dec 2026 – 10 Jan 2027) Art & Technical Plan

> **Claude verification (2026-12-02), read before downloading:**
> - Kenney Holiday Kit, https://www.kenney.nl/assets/holiday-kit: verified **CC0**, 100 assets, v2.0 dated 2024-12-11. This is the safest main source.
> - Polygonal Mind "LOWP - Christmas - CC0 Asset Pack" on Sketchfab: the page's license field says **CC BY 4.0**, despite the title, and it carries a NoAI badge. It is also a shop-building kit, not decorations. **Do not use it as CC0.**
> - Every other Sketchfab, Poly Pizza or KayKit link below has not been checked by Claude. Confirm the license on each page before using it.
> - Research by Gemini 4 Hydrogen (High) via agy. Neon is no longer offered in agy.

---

## 1. Design Direction

### Cultural Authenticity (Azerbaijani *Yeni il* in a Çayxana)
In Azerbaijan, *Yeni il* blends cozy family hospitality with lively Baku street energy. Families gather around a richly set **Yeni il süfrəsi** anchored by bowls of peeled **mandarins** (the unmistakable winter scent), **şəkərbura** and paxlava dusted with powdered sugar, ruby **pomegranates (*nar*)**, and endless black tea in **armudu** glasses. A decorated **yolka** (evergreen tree with warm lights, red/gold baubles, and a star topper) stands in the corner alongside figurines of **Şaxta Baba** (blue or red fur-trimmed coat, staff) and **Qar Qız** (sky-blue/silver winter coat and kokoshnik-style crown). As midnight approaches, everyone watches the **TV countdown** to 00:00, followed by **fireworks** bursting over the Caspian / Flame Towers skyline outside.

### Cozy Festivity Without Hurting Tile Readability
Gameplay readability is non-negotiable on a mobile screen:
- **Keep the central felt clean:** Place all 3D seasonal props (*Yeni il süfrəsi* dishes, snow globe, armudu glasses) on the **wooden table rim / corners** outside the domino play mat. Never overlay snow particles or glare across the playing felt.
- **Value & saturation separation:** Domino tiles are crisp ivory (`#F7F3E9`) with high-contrast pips; keep the felt deep, matte teal-emerald (`#133D36`) so white tiles pop cleanly, while pushing festive warmth (amber lights, crimson, gold) into the **peripheral çayxana room** and upper background.
- **UI restraint:** Keep the midnight countdown banner docked cleanly to the top HUD edge (or integrated onto a background çayxana wall TV/clock) so it never occludes hand tiles.

### Colour Palette & Lighting Mood
| Role | Colour | Hex | Notes |
| :--- | :--- | :--- | :--- |
| **Play Felt (Anchor)** | Deep Caspian Pine | `#133D36` | Matte, low roughness contrast so ivory tiles pop |
| **Tile Ivory / Snow** | Warm Milk Ivory | `#F7F3E9` | Avoid pure `#FFFFFF` to prevent bloom clipping |
| **Tea / Wood Warmth** | Armudu Amber | `#B85D19` | Backlit tea glow + carved çayxana walnut (`#4A2C1D`) |
| **Festive Accent 1** | Pomegranate Crimson | `#A61C28` | Yolka baubles, Şaxta Baba trim, ribbon |
| **Festive Accent 2** | Buta Gold | `#E6B34B` | Şəkərbura crust, garland glow, filigree |
| **Qar Qız / Frost Accent** | Caspian Frost Blue | `#8ECAE6` | Window frost, Qar Qız glass motif, snow globe |
| **Evening Exterior** | Baku Midnight | `#0F1A2E` | Cool night sky behind frosted windows |

**Lighting Mood:** Warm-vs-cool contrast (*"çayxana hearth"*). Cool moonlight (`#6E94C9`, low intensity) enters through frosted windows at the back, while warm interior pendant lamps and yolka fairy lights (`2700K–3000K`, `#FFB86C`) bathe the table. On mid-range Android (Forward/Mobile renderer), keep dynamic point lights to **1 main directional/key + baked lightmaps**, driving fairy lights and armudu tea glow via **emissive materials** and cheap unshadowed bounce cards.

### Better Ideas to Consider
1. **Background Wall TV Countdown:** Instead of only a floating 2D HUD banner, mount a vintage/modern çayxana TV in the background room showing a looping *"23:59 → 00:00"* countdown animation and stylized Baku Flame Towers fireworks—zero UI clutter, huge nostalgic payoff.
2. **Festive Tablecloth Border (Kelagayi + Snowflake):** Keep the center felt solid `#133D36`, and frame the outer wooden table rim with a subtle woven runner featuring Azerbaijani *buta* and snowflake motifs.
3. **Pomegranate ("Nar") Combo / Win Detail:** Instead of generic confetti alone, mix gold foil *buta* petals and ruby sparkles into the win Niagara burst.

---

## 2. 3D Asset Sourcing Table

> **Budget target:** `< ~5,000` triangles per prop, `512–1024 px` ASTC textures (`ASTC 6x6` for albedo/normal, `ASTC 8x8` for roughness/ORM masks).  
> **Verification note:** Only URLs directly observed in web search results are listed below. Where exact per-model triangle counts or Sketchfab sub-page license tags were not exposed in search summaries, they are explicitly flagged for verification before download.

| Planned Item | Candidate Source(s) & Direct URL | License | Triangle Count | Mobile Budget Fit (`<5k` tris, `512–1024` ASTC) |
| :--- | :--- | :--- | :--- | :--- |
| **Snow on cafe windows** (textures/decals) | 1. **ambientCG** Ice & Snow Library — [ambientcg.com/list?category=Ice,Snow](https://ambientcg.com/list?category=Ice,Snow) (e.g., [Snow001](https://ambientcg.com/view?id=Snow001), Snow 004, Snow 013)<br>2. **Poly Haven** Snow 02 — [polyhaven.com/a/snow_02](https://polyhaven.com/a/snow_02) | **CC0** (Public Domain) | N/A (2D PBR maps / decals) | **Yes** — download 1K PNGs and pack into `512 px` ASTC ORM/alpha mask for window decal/shader. |
| **Decorated yolka** (corner tree + ornaments) | 1. **Kenney** Holiday Kit — [kenney.nl/assets/holiday-kit](https://kenney.nl/assets/holiday-kit)<br>2. **KayKit: Holiday Bits** by Kay Lousberg — [kaylousberg.itch.io](https://kaylousberg.itch.io) *(pack: Holiday Bits)*<br>3. **Sketchfab** *LOWP - Christmas - CC0 Asset Pack* by Polygonal Mind — [sketchfab.com/3d-models/lowp-christmas-cc0-asset-pack-db132fddf6804657a213ef3dabe16902](https://sketchfab.com/3d-models/lowp-christmas-cc0-asset-pack-db132fddf6804657a213ef3dabe16902)<br>4. **Sketchfab** *Christmas Tree* by `Luxia_Dev` — [sketchfab.com/3d-models/christmas-tree-c5a52b7](https://sketchfab.com/3d-models/christmas-tree-c5a52b7) / *Low Poly Tree - Christmas Tree* by `BlobFortress` — [sketchfab.com/3d-models/low-poly-tree-christmas-tree-08dfeca](https://sketchfab.com/3d-models/low-poly-tree-christmas-tree-08dfeca) | 1–3: **CC0**<br>4: **Flagged — Unclear** (summary calls `Luxia_Dev` "royalty-free"; exact CC tag not verified) | Exact counts not listed in search summary (Kenney & KayKit are ultra-low-poly, typically `<2k` tris). | **Yes** (Kenney / KayKit / Polygonal Mind fit easily; use vertex colors or a single `512 px` atlas). Verify Sketchfab tri count & license on page before using #4. |
| **Garland lights** (room / table) | 1. **Kenney** Holiday Kit — [kenney.nl/assets/holiday-kit](https://kenney.nl/assets/holiday-kit) *(holiday lights)*<br>2. **Sketchfab** *Fairy lights - decoration asset for christmas* by `laha_pictures` — [sketchfab.com/3d-models/fairy-lights-decoration-asset-for-christmas-01d017df1ea4489a8449c25db9129e92](https://sketchfab.com/3d-models/fairy-lights-decoration-asset-for-christmas-01d017df1ea4489a8449c25db9129e92)<br>3. **Poly Pizza** *(search/library — *Holiday lights* by Poly by Google; exact direct model URL not verified)* — [poly.pizza](https://poly.pizza) | 1: **CC0**<br>2: **CC-BY** (`laha_pictures`)<br>3: **Flagged — Verify** (Poly by Google is typically CC-BY; confirm on item page) | #2 = **11,400 tris** (5.7k verts)<br>#1 & #3: Unknown (low-poly) | #1 **Yes**. #2 **Over budget** (`11.4k` > `5k`) — decimate cord/bulbs or better yet **build in-engine** (see Section 3). |
| **Şaxta Baba & Qar Qız tea-glass set** | 1. **Sketchfab** Tea-glass filtered search — [sketchfab.com/search?features=downloadable&q=tea-glass&type=models](https://sketchfab.com/search?features=downloadable&q=tea-glass&type=models) *(no verified CC0/CC-BY *armudu* direct URL returned)*<br>2. **Poly Haven** Tea Set 01 — [polyhaven.com/a/tea_set_01](https://polyhaven.com/a/tea_set_01) *(Victorian ceramic set, not armudu)*<br>3. **Kenney** Food Kit — [kenney.nl/assets/food-kit](https://kenney.nl/assets/food-kit) *(generic cups/mugs)* | #1: **Flagged — Must filter on site** (CC0 / CC-BY)<br>#2 & #3: **CC0** | Unknown | **Poor cultural match** if using generic cups/Victorian teacups; Poly Haven also requires heavy LOD decimation & texture resize. **Recommend generating/reusing your existing armudu mesh + 2D decal textures** (Sections 3 & 4). |
| **New Year tile backs** | None needed in 3D — reuse existing domino tile Static Mesh & swap Material Instance / `512 px` texture. | N/A | `0` extra tris | **Yes** (`512 px` ASTC 6x6 texture). |
| **Fireworks / confetti on a win** | No 3D prop needed — implement in **UE 5.8 Niagara** using simple quads (`4`–`2` tris/sprite) + `256–512 px` flipbook/mask. | N/A | `<200` sprite tris | **Yes** (GPU/CPU sprite budget capped for mid-range Android). |
| **Yeni il süfrəsi: Mandarins** | 1. **Sketchfab** *orange* by `onnnra` (`@busssd`) — [sketchfab.com/3d-models/orange-d0ea2be](https://sketchfab.com/3d-models/orange-d0ea2be)<br>2. **Sketchfab** *Orange* by `ItsRobin` (`@Robin-Dwivedi`) — [sketchfab.com/3d-models/orange-01ac6ed](https://sketchfab.com/3d-models/orange-01ac6ed)<br>3. **Sketchfab** *Tangerine 03* / *Tangerine 01* by `ScanWOW.com` *(exact direct model URLs could not be verified without redirect resolution)*<br>4. **Kenney** Food Kit ([kenney.nl/assets/food-kit](https://kenney.nl/assets/food-kit)) & **Quaternius** Ultimate Food Pack ([quaternius.com/packs/ultimatefood.html](https://quaternius.com/packs/ultimatefood.html)) | 1–2: **CC-BY**<br>3: **CC-BY** (`ScanWOW.com`)<br>4: **CC0** | 1–2: Unknown (low-poly)<br>3: **~1,900–2,000 tris**<br>4: Low-poly (`<1k` typical) | **Yes** — ScanWOW scans (`~2k` tris) or Kenney/Quaternius citrus models fit comfortably with a `512 px` ASTC texture (instance 4–5 mandarins in a bowl). |
| **Yeni il süfrəsi: Şəkərbura** | 1. **Quaternius** Ultimate Food Pack — [quaternius.com/packs/ultimatefood.html](https://quaternius.com/packs/ultimatefood.html) *(generic pastries)*<br>2. **Poly Haven** Croissant — [polyhaven.com/a/croissant](https://polyhaven.com/a/croissant) *(closest baked-dough reference, wrong shape)* | **CC0** | Unknown (Poly Haven high-poly at LOD0) | **No / Poor match** — no free CC0/CC-BY *şəkərbura* 3D asset exists publicly. **Generate with AI 3D or sculpt a simple ~600-tri crimped crescent** (Section 3). |
| **Yeni il süfrəsi: Pomegranate** | **Poly Haven** *Food Pomegranate 01* by Oliver Harries — [polyhaven.com/a/food_pomegranate_01](https://polyhaven.com/a/food_pomegranate_01) | **CC0** | High-poly at LOD0 (exact tri count not listed in summary; offers multiple LODs) | **Yes, with prep** — export lowest LOD or decimate to `~800–1,200` tris and downscale textures from 8K to `512 px` ASTC. |
| **Snow globe** (community reward) | 1. **Sketchfab** Snow Globe Search — [sketchfab.com/search?q=snow+globe&type=models](https://sketchfab.com/search?q=snow+globe&type=models) *(exact CC0/CC-BY model URL not verified)*<br>2. **Poly Pizza** *(search index mentions *Mountain Town Snow Globe* by Paul Spooner; exact direct URL & license not verified)* — [poly.pizza](https://poly.pizza) | **Flagged — Unverified** (must filter for CC0 / CC-BY on site; some Sketchfab results are AI-assisted or Standard license) | Unknown | **Uncertain** — many user snow globes have dense internal miniatures (`>10k` tris) and expensive refractive glass. **Better to generate/build a bespoke stylized Baku snow globe** (Section 3). |
| **Midnight countdown banner** | 1. **Kenney** Holiday Kit / UI assets — [kenney.nl](https://kenney.nl) *(2D UI frames/banners)*<br>2. In-engine **UMG Widget** + background TV/clock | **CC0** | `0` 3D tris (2D UMG) | **Yes** — crisp `512–1024 px` 9-slice UI texture, negligible memory. |

*(Additional reference lighting asset: Poly Haven **Christmas Photo Studio 01** HDRI — [polyhaven.com/a/christmas_photo_studio_01](https://polyhaven.com/a/christmas_photo_studio_01), **CC0**, useful as a `256–512 px` reflection cubemap for glass/baubles.)*

---

## 3. What to Generate Instead (AI 3D + In-Engine UE 5.8)

### A. Best Built In-Engine (UE 5.8 Geometry, Materials & Niagara)
1. **Snow & Frost on Cafe Windows (Material + Decals):** Don't use 3D snow meshes on panes. Paint a `512×512` alpha/roughness frost-vignette mask (using ambientCG's CC0 snow noise) and blend high roughness (`0.85`) along window edges with clear glass in the center, plus a warm exterior bokeh reflection from the Poly Haven HDRI.
2. **Garland Lights Around Room & Table (Spline + Instanced Emissive Bulbs):** A `1k`-tri spline tube + `HierarchicalInstancedStaticMesh` of a **24-triangle bulb** (`1` draw call, unlit emissive material pulsing via a sine wave on `Time` + per-instance random). Beats downloading an `11.4k`-tri Sketchfab mesh and costs almost zero GPU time.
3. **Snowfall Outside Windows & Win Fireworks/Confetti (Niagara):**
   - Outside window: simple 2D drifting snow sprites (`30–50` particles max, masked unlit, no collisions) visible *only* behind the cafe glass.
   - Win celebration: **Niagara** burst of gold/crimson confetti ribbons + upward firework trails (`<150` GPU/CPU sprites total, additive emissive) anchored around the winner's corner of the table.
4. **Midnight Countdown Banner (UMG + Optional TV Plane):** Build in UMG with a `1024×256` 9-slice ornate frame, paired with a simple wall-mounted TV quad (`2` tris) running a flipbook/material countdown in the background çayxana.
5. **Şaxta Baba & Qar Qız Tea-Glass Set (Texture Swap on Existing Armudu):** Keep your existing optimized **armudu** glass mesh (`~600–1,000` tris) and saucer; apply a seasonal Material Instance using the 2D wrap textures designed in Section 4 (masked gold/silver foil decals + frosted rim).

### B. Best Generated with AI 3D (e.g., Hyper3D Rodin / Tripo / Meshy → Decimate to `<2.5k` tris & Bake `512 px` ASTC)
1. **Şəkərbura Pastry (Plate of 3–4):**
   > *"Single Azerbaijani shekerbura pastry, stylized semi-realistic mobile game asset, crescent-shaped baked golden-ivory dough with finely crimped braided edge and delicate geometric stamped pinprick pattern on top, dusted lightly with powdered sugar, clean closed manifold topology, PBR albedo roughness normal, neutral lighting, no plate."*
   *(Decimate to ~600–800 tris per pastry; instance 4 on a saucer.)*
2. **Community-Reward Snow Globe (Baku Maiden Tower / Çayxana Edition):**
   > *"Stylized collectible snow globe prop for a mobile game, turned dark walnut wood base with subtle gold trim, miniature Baku Maiden Tower and tiny snow-dusted pine tree inside, crisp silhouettes, clean low-poly friendly geometry, no transparent outer glass sphere, PBR textures, centered pivot."*
   *(Generate the base + interior diorama at ~2,500 tris; add the glass dome cleanly in UE 5.8 as a `~320`-tri sphere with a cheap Fresnel + specular highlight material—never full refraction on mid-range Android!)*
3. **Optional Bonus — Porcelain Şaxta Baba & Qar Qız Tabletop Figurines** *(if you want physical figurines beside the yolka or on the shelf instead of only on tea glasses)*:
   > *"Small hand-painted glazed ceramic figurine of Azerbaijani Shakhta Baba in a long deep-blue velvet coat with white fur trim and golden staff, stylized charming proportions, simple silhouette for mobile game prop under 2500 triangles, clean UV layout, PBR textures."*
   *(Same prompt template for Qar Qız in ice-blue fur-trimmed coat and starry crown.)*

---

## 4. Tile Back & Tea-Glass Designs (2D Textures, `512×512` ASTC)

### A. "Yeni İl" Domino Tile Backs (3 Designs)
*(Keep tile front faces completely untouched for instant pip recognition.)*

1. **"Baku Midnight" (Enamel & Gold Filigree)**
   - **Motifs:** Stylized *buta* (paisley) corners framing a minimalist Maiden Tower silhouette with bursting firework lines and tiny 8-pointed Azerbaijani stars.
   - **Colours:** Midnight navy enamel (`#0F1A2E`), metallic gold linework (`#E6B34B`), subtle warm ivory border (`#F7F3E9`).
   - **Shader note:** Low roughness (`0.25`) on gold lines via a grayscale metallic/roughness mask so tiles glint softly when flipped.

2. **"Qar Qız Frost" (Carved Ice & Shebeke)**
   - **Motifs:** Traditional Azerbaijani *şəbəkə* (lattice) geometric star in the center radiating into delicate frost-fern curls at the edges.
   - **Colours:** Deep Caspian teal base (`#164E63`), frosted ice-blue lattice (`#8ECAE6`), crisp snow-white highlights (`#F0F8FF`).

3. **"Yeni İl Süfrəsi" (Pomegranate & Pine)**
   - **Motifs:** Symmetrical ruby pomegranate crest in the center wrapped by evergreen pine needles and tiny red/gold baubles along the bevel.
   - **Colours:** Warm cream porcelain (`#F4ECE1`), pomegranate crimson (`#A61C28`), pine green (`#1E4D3B`), gold accents (`#D4A03C`).

### B. Şaxta Baba & Qar Qız Armudu Tea-Glass Set (3 Designs)
*(Designed as `512×512` cylindrical wrap decals + roughness/metallic masks over your existing translucent armudu glass shader, leaving the waist/middle clear enough to see the amber tea!)*

1. **"Şaxta Baba" & "Qar Qız" Paired Foil Set (Signature Seasonal Pair)**
   - **Motifs:** Opposite players / alternating seats get matching paired glasses:
     - *Şaxta Baba glass:* Belt-and-fur-trim band around the lower base, subtle gold embossed beard-and-star crest on the upper lip, frosted snowflakes near the rim.
     - *Qar Qız glass:* Delicate silver *şəbəkə* crown pattern along the rim, icy blue teardrop *buta* motifs swirling around the waist.
   - **Colours:** Crimson (`#A61C28`) + gold foil (`#E6B34B`) for Şaxta Baba; frost blue (`#8ECAE6`) + brushed silver (`#DCE6F2`) for Qar Qız; frosted white (`#F7F3E9`) rim band.

2. **"Baku Snowfall" (Frosted Etched Glass)**
   - **Motifs:** Acid-etched translucent snowflake band around the pinched waist and stylized silhouettes of pine trees + çayxana lanterns around the base.
   - **Colours:** Semi-opaque frosted white (`#EAF4FA`, roughness `0.75`) over clear glass (`roughness 0.08`), letting the glowing amber tea (`#B85D19`) illuminate the etched motifs.

3. **"Süfrə Gold & Nar" (Festive Tea House Classic)**
   - **Motifs:** Traditional gold-rimmed armudu upgraded for New Year with tiny hanging ornament medallions, *buta* swirls, and ruby pomegranate-seed dots.
   - **Colours:** Warm antique gold (`#E6B34B`), ruby enamel dots (`#A61C28`), deep emerald accents (`#133D36`).

---

## 5. Priority List (Top 6 Items: Highest Festive Impact for Least Effort)

1. **New Year Tile Backs (3 texture variants)** — Zero new 3D geometry; immediate visual payoff in every single match since tiles occupy the center of the player's gaze.
2. **Emissive Garland Lights (UE Spline + Instanced 24-tri Bulbs)** — ~2 hours of tech-art setup; instantly transforms the background çayxana mood with warm twinkling bokeh and zero dynamic light cost.
3. **Snow & Frost Window Shader/Decal (ambientCG mask)** — Pure material tweak on existing window panes + simple Niagara snow outside; establishes "winter night outside, cozy tea inside" in half a day.
4. **Decorated Yolka in the Corner (Kenney/KayKit CC0 + vertex/emissive baubles)** — Drop-in CC0 low-poly hero prop (`<2k` tris) in the background corner that screams *Yeni il* in every camera angle.
5. **Şaxta Baba & Qar Qız Armudu Glass Set (Texture/Material swap on existing mesh)** — Reuses existing armudu + saucer geometry; purely 2D textures that add direct Azerbaijani charm right on the table edge.
6. **Fireworks & Confetti Win VFX (UE 5.8 Niagara)** — Uses built-in Niagara sprite emitters (`<150` particles) to turn match victories into a seasonal celebration without touching gameplay geometry.

*(Items 7–9 — the **Yeni il süfrəsi** food props, **Midnight Countdown Banner/TV**, and **Snow Globe** community reward — make great week-2 polish/live-ops drops once the core 6 above are locked and profiled on target Android hardware.)*
