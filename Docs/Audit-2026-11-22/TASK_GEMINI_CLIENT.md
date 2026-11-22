# Tapşırıq: Gemini 4 Neon — UE Client (C++)

Mənbə: `Docs/22.11.2026 NEON Auidit.MD` (1.6, 2.1). Opus iddiaları kodla yoxlayıb.

## Sərhədlər
- **Yalnız** bu fayllara toxun: `Source/Dominonline/DominoVenueContent.cpp`, `DominoVenueContent.h` və onun testi (`*VenueContent*Test*.cpp`, yoxdursa yarat).
- **Toxunma:** `DominoVenues.cpp/.h`, `DominoVenuesRenderedTest.cpp`, `DominoCharacterPresentation*.cpp`, `Dominonline.cpp`, `Config/Android/AndroidEngine.ini`, `Config/DefaultDeviceProfiles.ini` — bu fayllarda istifadəçinin commit edilməmiş işi var.
- `Backend/`, `supabase/` qovluqlarına toxunma.
- Commit/push/paketləmə (APK/AAB) **etmə**. Nəticəni `Docs/Audit-2026-11-22/RESULT_GEMINI_CLIENT.md` faylına yaz.
- Build qaydası: D: diski HDD-dir. `-NoUBA`, maksimum 2 paralel compile, PowerShell istifadə et. Build ilişərsə əvvəl PCH faylını oxuyaraq keşə al.

## G1. JSON crash riski (audit 1.6.1) — KRİTİK
`DominoVenueContent.cpp`:
- `~146-150`: `Value->AsObject()` null ola bilər, sonra `File->GetStringField` çağırılır.
- `~144`: `Marker->GetStringField(TEXT("build"))`.
- `~226-245`: `Root->GetStringField`, `Value->AsObject()`, `Entry->GetStringField`, `FileValue->AsObject()`, `File->GetNumberField`.

Tələb: hamısını `TryGetStringField` / `TryGetNumberField` / `TryGetArrayField` / `TryGetObject` ilə əvəz et. Zədələnmiş giriş:
- `installed.json` (marker) pozuqdursa → həmin venue-nu "yarımçıq" say, qovluğu sil, yenidən yüklənə bilsin (mövcud cleanup yolu).
- `venues.json` (katalog) pozuqdursa → həmin entry-ni at, `UE_LOG Warning` yaz, digər venue-lar işləsin. Bütöv katalog pozuqdursa → bütün venue-lar `Unavailable`.
- Fayl adında `..`, `/`, `\` varsa rədd et (path traversal).

## G2. CLI override Shipping-də (audit 1.6.3)
`~36` `VenueContentUrl=` və `~44` `VenueContentPlatform=` → `#if !UE_BUILD_SHIPPING` ilə əhatə et.

## G3. SHA-1 → SHA-256 (audit 1.6.2) — HƏLƏ ETMƏ
Bu dəyişiklik R2 manifestinə və Worker-ə toxunur. Yalnız RESULT faylına plan yaz: manifestdə hansı sahə əlavə olunmalı (`sha256`), keçid dövründə hər ikisini qəbul etmək. Opus koordinasiya edəcək.

## G4. Android qrafika (audit 2.1) — HƏLƏ ETMƏ
`AndroidEngine.ini` və `DefaultDeviceProfiles.ini` hal-hazırda istifadəçinin açıq işidir. Yalnız analiz et və RESULT faylına təklif yaz:
- `r.Substrate` və `r.GenerateMeshDistanceFields` Android üçün necə söndürülməli (hansı fayl/bölmə, cook-a təsiri).
- `DominoCafeEnvironmentV2.cpp:~316-390` movable lokal işıqları: hansıları static/stationary ola bilər, Low/Mid/High device profillərində sayı necə azaldılmalı.

## Testlər
- Automation testləri: pozuq marker, pozuq katalog entry, `AsObject` null, path traversal adı → crash yoxdur, gözlənilən vəziyyət.
- Test filtri: `Dominonline.Venue` (mövcud test adlarına uyğunlaşdır). Build + test çıxışının sonunu RESULT faylına yapışdır.
