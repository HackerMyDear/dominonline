# Codex — Masa əşyaları, faza B: onlayn rəqiblərin loadout-u

Dominonline, UE 5.8, C++, `D:\Games\Unreal Projects\Dominonline`. Əvvəlcə `TABLE_PROPS_V1.md`-ni oxu.

## Məqsəd

Onlayn matçda hər insan oyunçunun taxdığı içki, çərəz və qəlyan bütün digər oyunçuların masasında görünməlidir. Hazırda `ADominoPlayerController::UpdateTablePropPresentation` uzaqdakı insan oyunçulara boş `FDominoTablePropLoadout` verir, ona görə orada armudu çay görünür.

## Tələblər

1. Klient oturacağa keçəndə öz loadout-unu (3 açar, `DominoTableProps::FromInventory`) serverə göndərir. Hər iki onlayn yolu yoxla: UE replication (`ADominoPlayerState`) və Cloudflare/dedicated transport (`DominoTransportProtocol`, `DominoOnline*`). Seat-in public state-i hansı yolla gedirsə, loadout da həmin yolla getməlidir.
2. Server hər açarı `DominoTableProps::SlotForKey` ilə yoxlayır. Açar naməlumdursa və ya slotu səhvdirsə, boş string olur. Hər açar ən çox 64 simvoldur. Sahiblik yoxlanmır, bu qəbul olunmuş v1 riskidir, çünki əşya yalnız kosmetikdir. Hesabatda bunu qeyd et.
3. `FDominoPresentationState`-ə hər oturacaq üçün loadout əlavə et. `UpdateTablePropPresentation`-da insan oyunçular üçün boş loadout əvəzinə bu loadout-u istifadə et. Bu, `DominoPlayerController.cpp`-də icazə verilən yeganə dəyişiklikdir.
4. Reconnect-dən sonra loadout bərpa olunmalıdır. Bot oturacağı insana keçəndə və əksinə olanda loadout düzgün dəyişməlidir.
5. Testlər:
   - protokolun serializasiyası/parse-ı;
   - etibarsız açarın təmizlənməsi;
   - mövcud loopback testində iki klientin bir-birinin loadout-unu görməsi.

## Fayl sərhədləri

- **Toxunma:** `DominoTableProps.*`, `DominoTablePropsTest.cpp`, HUD/menyu/inventar widget-ləri, `DominoTextCatalog.inl`, `ArtSource/`, `Content/`, `supabase/`. İstisna: `UpdateTablePropPresentation`-dakı tək sətir.
- **Qaydalar:**
  - git reset/clean/stash yoxdur, commit yoxdur;
  - build `-MaxParallelActions=2` ilə (PCH yaddaş limiti);
  - hesabatı `TABLE_PROPS_B_REPORT.md`-ə yaz: test logları və "HƏLƏ YOXLANMAYIB" bölməsi.
