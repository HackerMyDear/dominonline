# UI 2-ci keçid: "Şüşə çayxana" (glassmorphism) — plan (2026-11-24)

Sorğu: oyun başlayanda HUD yenidir, amma ana menyu, mağaza və digər panellər köhnə görünür. Bütün oyun **şüşə, müasir və dinamik** olsun; palitra dəyişə bilər.

Əsas: [../UI-Redesign-2026-11-23/UI_REDESIGN_PLAN.md](../UI-Redesign-2026-11-23/UI_REDESIGN_PLAN.md) (1-ci keçid), [RESULT_UI_PASS1.md](../UI-Redesign-2026-11-23/RESULT_UI_PASS1.md).

## 1. Ekran inventarı (kod: `Source/Dominonline`)

| Ekran | Fayl | Vəziyyət (2026-11-24) |
|---|---|---|
| Ana menyu (rejim kartları, 6 kart, başlıq) | `DominoCafeMenu.cpp` (UDominoMainMenuWidget) | 1-ci keçid tokenləri, amma köhnə `RaisedGlassButton`, 6 yerli hex rəng (`Lounge*`), qeyri-şəffaf paneller |
| Menyu panelləri (Oyna, Ayarlar, LAN, Dostla otaq, Oyun növləri) | `DominoCafeMenu.cpp`, `DominoMainMenuWidget.cpp`, `DominoVariantMenu.cpp` | köhnə `Button`/`Panel`; köhnə `BuildWidgetTree` (fallback) |
| Gündəlik, Nailiyyətlər, Bulmaca | `DominoClubMenu.cpp` | köhnə `Button`/`Panel`, 13 köhnə çağırış |
| Mağaza / Əşyalarım / Hədiyyələr | `DominonlineInventoryWidget.cpp` | köhnə: sıx düymə şəbəkəsi, mavi seçim çərçivəsi, böyük hərf qarışığı |
| Hesab / Profil / Giriş / Şifrə | `DominonlineAccountWidget.cpp` | köhnə: 21 hex rəng, 23 köhnə helper, öz BackgroundBlur-u |
| Dostlar / dəvət banneri | `DominonlineSocialWidget.cpp` | köhnə |
| Turnirlər / Bracket / Admin | `DominonlineTournamentWidget.cpp` | köhnə (54 köhnə çağırış) |
| Mükafat pəncərəsi / reward preview | `DominonlineRewardWidget.cpp`, `DominonlineRewardPreviewPanel.cpp` | 1-ci keçiddə qismən |
| Təlim overlay | `DominoTutorialWidget.cpp` | köhnə, 3 hex |
| Tez reaksiyalar | `DominoQuickReactionWidget.cpp` | köhnə |
| Yenidən qoşulma statusu | `DominoReconnectStatusWidget.cpp` | köhnə, 2 hex |
| Oyun növü seçimi (masada) | `DominoVariantWidget.cpp` | köhnə (helper-lərlə) |
| Masa HUD, onlayn otaq, əl/matç sonu | `DominoCafeHUD.cpp`, `DominoSeatLobbyWidget.cpp`, `DominoHandEndWidget.cpp`, `DominoMatchEndWidget.cpp` | 1-ci keçid — yeni; yalnız tokenlər vasitəsilə şüşəyə keçir |
| Yükləmə / brend | `DominoBranding.cpp` | video; toxunulmur |
| QA / Dev panel | `DominonlineQAControlCenter.cpp`, `Plugins/DominoDevQA` | Development-only; toxunulmur |

Nəticə: problem ondadır ki, ekranların əksəriyyəti hələ öz qutularını, öz düymələrini qurur. 1-ci keçidin `DominoUi::` kiti yalnız HUD/lobbi/nəticədə işlədilib.

## 2. Vizual istiqamət

**"Şüşə çayxana"**: 3D çayxana arxa planda canlı qalır; UI onun üstündə tünd, tüstülü şüşə lövhələr kimi üzür. Hər lövhə: yarı-şəffaf tünd yaşıl-mürəkkəb doldurma, yuxarı yarıda zəif işıq "parıltı" (sheen), 1 px açıq kənar, yuxarı kənarda nazik işıq xətti, altında yumşaq kölgə. Qızılı yenə də yalnız əsas hərəkət, coin, qələbə və aktiv növbə üçündür. İkinci vurğu — nanə/firuzəyi (seçim, fokus, "hazır").

### 2.1 Palitra v2 (tokenlər `DominoPresentationStyle.h`)

| Token | Dəyər | Rol |
|---|---|---|
| `Ink` / `BgDeep` | `#0A100E` | ən tünd fon, scrim |
| `GlassFill` | `#13201B` @ 0.64 | standart şüşə lövhə |
| `GlassFillStrong` | `#0F1915` @ 0.84 | mətnli/sıx panellər, modallar, HUD |
| `GlassRaised` | `#1F3029` @ 0.72 | düymə, seçilən kart |
| `GlassPressed` | `#0C1512` @ 0.86 | basılmış |
| `GlassRim` | ağ @ 0.16 | kənar |
| `GlassRimStrong` | ağ @ 0.30 | hover / fokus |
| `GlassSheen` | ağ @ 0.055 | yuxarı yarı parıltı |
| `GlassHighlight` | ağ @ 0.28 | yuxarı 1 px işıq xətti |
| `Gold` → `GoldDeep` | `#F4C25A` → `#C9952A` | əsas düymə (lent qradiyent), coin, qələbə |
| `GoldGlow` | `#FFE3A0` | qızılı kənar, parıltı |
| `Mint` (=`TeamBColor`) | `#52C7B4` | seçim, fokus, hazır |
| `Danger` | `#D2513A` / mətn `#FFB4AB` | |
| `TextMain` | `#FAF3E8` | |
| `TextDim` | `#C6B8A5` | (köhnə `#B9A994`-dən açıq: şüşə üzərində kontrast) |
| `TextOff` | `#867A6C` | |

Kontrast hədəfi: `TextMain` ≥ 7:1, `TextDim` ≥ 4.5:1 — `GlassFill` ən pis halda açıq taxta (`#C08850`) üzərində kompozit olunanda. Bunu avtomatik test yoxlayır (`Dominonline.UI.Glass.Contrast`).

Köhnə tokenlər (`Surface`, `SurfaceRaised`, `Ivory`, `Muted`, `Secondary`, `Charcoal`…) silinmir, yeni dəyərlərə yönləndirilir ki, köhnə kod da avtomatik şüşəyə keçsin.

### 2.2 Şüşə necə çəkilir (Android üçün ucuz)

- `SDominoGlassSurface` (Slate, `OnPaint`): 3 qatlı yumşaq kölgə (offset 2/4/8, alfa .18/.12/.06) → doldurma (yuvarlaq qutu) → yuxarı 46% sheen (yalnız yuxarı künclər yuvarlaq) → kənar xətti → yuxarı işıq xətti. Hamısı `FSlateRoundedBoxBrush` — ES3.1-də `MakeGradient` düz/ağ çıxır (məlum problem, `DominoStitchBackdrop.cpp`), ona görə qradiyent yoxdur.
- `UDominoGlassBorder : UBorder` — UBorder kimi işləyir (slot, padding, content), amma arxasında `SDominoGlassSurface` çəkir. Mövcud kod yalnız `ConstructWidget<UBorder>` → `DominoUi::MakeGlass(...)` dəyişikliyi ilə keçir.
- **Blur**: `UBackgroundBlur` mobil GPU-da hər widget üçün səhnəni yenidən oxuyur. Qayda: ekranda eyni anda **ən çox bir** blur (modal panel), `dom.UiGlassBlur` CVar (0/1). Default: Android/iOS = 0, PC = 1. Blur sönülü olanda `GlassFillStrong` (0.84) + sheen = "buzlu şüşə" görünüşü.
- Ekran scrim-i: menyu arxasında aşağıdan-yuxarı band-scrim (32 bant, ES3.1-də işləyən üsul) ki, şəffaf lövhələr parlaq səhnədə oxunsun.

### 2.3 Tipoqrafiya, forma, boşluq
1-ci keçidin `TypeSize` şkalası qalır (Display 64, H1 32/40, H2 22/30, Button 20/28, Body 16/24, Caption 13/20). Dəyişiklik: başlıqlar cümlə hərfi ilə ("Mağaza", "MAĞAZA" yox); böyük hərf yalnız kiçik "kicker"-lərdə. Radius: chip 999, düymə 14, kart 18, modal 24 (şüşə üçün bir az yumşaq). Boşluq 8/12/16/24/32/48.

### 2.4 Hərəkət (dinamika) — `DominoUiMotion.h/.cpp`
UMG animasiya asset-i yoxdur; hamısı C++ tween-dir, bir qlobal `FTSTicker` ilə (widget yoxdursa öz-özünə silinir):
- `EnterPanel(W, Delay)`: opacity 0→1, Y +16→0, scale .97→1, 220 ms, easeOutCubic.
- `ExitPanel(W, OnDone)`: 140 ms, sonra Collapsed.
- `Stagger(Widgets, Step=0.035)`: siyahı elementləri növbə ilə `EnterPanel`.
- `AttachPress(Button)`: basanda 0.96, buraxanda easeOutBack ilə 1.0; hover 1.02 (PC).
- `Breathe(W)`: əsas "OYNA" düyməsində çox yüngül nəfəs (1.0↔1.015, 2.8 s) + 6 s-də bir parıltı keçidi (`UDominoGlassShine`).
- `CountUp(TextBlock, From, To, Format)` coin üçün.
- `dom.UiReduceMotion 1` → bütün tween-lər dərhal son vəziyyətə.
- Arxa fon: `UDominoAmbientGlow` — 2 yumşaq işıq ləkəsi (konsentrik dairələr, alfa ≤ .06) 20–30 s dövrlə sürüşür; menyu gizli olanda çəkilmir.

Performans: tween-lər yalnız `RenderTransform`/`RenderOpacity` dəyişir (layout yox); eyni anda ~20 aktiv tween limiti yoxdur, amma bitən dərhal silinir. Ambient glow ~12 draw element.

### 2.5 Kit v2 API (`DominoUiKit.h`)
- `MakeGlass(Tree, EGlassKind {Panel, Strong, Raised, Hero}, Name)` → `UDominoGlassBorder*`
- `StyleGlassButton(Button, EButtonKind)` — mövcud `StyleButton` şüşəyə keçir (Primary qızılı qalır).
- `MakeListRow(Tree, Glyph, Title, Detail, Right)` — ayarlar/dostlar/turnir sətirləri.
- `MakeTileCard(Tree, Glyph, Title, Hint, bHero)` — menyu/mağaza kartı.
- `MakeSectionLabel(Tree, Text)` — kiçik kicker.
- Mövcud: `MakeCard` (artıq şüşə çəkir), `MakeButton`, `MakeIconButton`, `MakeChip`, `MakeScreenHeader`, `MakeSegmentedTabs`, `MakeModalScrim`, `Type`.

## 3. Ekranlar üzrə iş

1. **Ana menyu**: tam ekran ambient glow + alt scrim; başlıq zolağı şüşə pill (logo + ad + coin chip + ayarlar ikonu); "OYNA" hero kartı (qızılı lent + parıltı + nəfəs); 3 rejim kartı şüşə; 6 ikinci kart şüşə plitələr, ikon dairə içində; açılışda stagger; modallar `EnterPanel`, dimmer 0.45.
2. **Menyu panelləri** (Oyna, Ayarlar, LAN, Dostla otaq, Oyun növləri, Gündəlik, Nailiyyətlər): `MakeGlass(Strong)`, `MakeScreenHeader`, ayarlar → `MakeListRow`, düymələr → `StyleButton`. Bütün yerli hex-lər tokenlərə.
3. **Mağaza**: başlıq + coin chip; üst sekmələr `MakeSegmentedTabs` (4 → bir sıra); kateqoriyalar chip sırası (üfüqi scroll); əşyalar 2 sütunlu şəbəkə (portret) / 3–4 sütun (landşaft) şüşə kartlar: önizləmə, ad, nadirlik chip-i, qiymət + "Al" (Primary) / "Hədiyyə" (Ghost); seçilmiş kart nanə kənar (mavi yox).
4. **Hesab/Profil/Giriş**: şüşə modal, inputlar şüşə (`Input` v2), avatar badge; öz blur-u silinir (bir blur qaydası).
5. **Dostlar, Turnirlər, Mükafat, Təlim, Reaksiyalar, Reconnect, Variant seçimi**: eyni kit; siyahılar `MakeListRow` + stagger.
6. **HUD/lobbi/nəticə**: yalnız token ilə şüşəyə keçir; `HudPanel` `GlassFillStrong` istifadə edir ki, masa üzərində oxunaqlı qalsın.

## 4. İş bölgüsü (iki agent eyni faylı redaktə etmir)

| Sahib | Fayllar |
|---|---|
| **Opus** | `DominoPresentationStyle.h`, `DominoUiKit.h/.cpp`, yeni `DominoUiMotion.h/.cpp`, `DominoGlass*.h/.cpp`, `DominoStitchBackdrop.*`, `DominoCafeMenu.cpp`, `DominoMainMenuWidget.cpp/.h`, `DominoClubMenu.cpp`, `DominoVariantMenu.cpp`, testlər, build |
| **Codex** | `DominonlineInventoryWidget.cpp/.h`, `DominonlineAccountWidget.cpp/.h`, `DominonlineSocialWidget.cpp/.h`, `DominonlineTournamentWidget.cpp/.h`, `DominonlineRewardWidget.cpp/.h`, `DominonlineRewardPreviewPanel.cpp/.h` |
| **Gemini** (accept-edits, yalnız öz faylları) | `DominoTutorialWidget.cpp`, `DominoQuickReactionWidget.cpp`, `DominoReconnectStatusWidget.cpp`, `DominoVariantWidget.cpp` |

Ardıcıllıq: (1) Opus kit v2 + motion API-ni yazır və kompilyasiya edir → (2) Codex və Gemini öz ekranlarını bu API ilə köçürür → (3) Opus menyunu edir → (4) build, testlər, 720×1280 və 1280×720 render-lər.

## 5. Yoxlama
- Mövcud bütün `Dominonline.*` UI testləri (menyu layout 720×1280 və 1280×720 daxil) yaşıl qalmalıdır.
- Yeni testlər: `Dominonline.UI.Glass.Contrast`, `Dominonline.UI.Motion.Tween` (deterministik `Advance(dt)`), `Dominonline.UI.Glass.NoLegacyHex` (köçürülmüş fayllarda `Color(TEXT(` yoxdur).
- Render-lər `Saved/StitchUI/Screens` → `Docs/UI-Redesign-2026-11-24/screens/`.

## 6. Risklər
- Şəffaflıq + parlaq səhnə = oxunmazlıq → scrim + `GlassFillStrong` mətnli panellərdə + kontrast testi.
- Mobil blur xərci → default 0, bir blur qaydası.
- Testlər widget adlarına bağlıdır → adlar (`FName`) saxlanır.
