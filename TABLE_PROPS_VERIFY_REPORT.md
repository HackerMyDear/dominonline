# Masa əşyaları · Faza B yoxlaması

2026-11-03 · Dominonline · UE 5.8 · baza `d9e3e16`

## 1. Unreal Editor build və NullRHI — PASS

- İlk build Unity kompilyasiyasında `C2371` verdi. `DominoTableProps.cpp` və `DominoText.cpp` eyni tərcümə vahidində daxili `Entries` adından istifadə edirdi. Masa əşyalarının massiv adı `TablePropEntries` oldu. Log `Saved/TablePropsVerify/build-unity-conflict.log`.
- Artımlı build keçdi, lakin ilk NullRHI icrasında `CafeV2.ProductHUD` testi `CancelOnlineRoomList` daxilində access violation ilə dayandı. Dominonline modulunun 227 generasiya olunmuş `.obj` faylı `Saved/TablePropsVerify/previous-objects` qovluğuna köçürüldü. Modul adaptiv Unity söndürülərək təzə quruldu və eyni testlər keçdi. Bu, qarışıq obyekt ehtimalını dəstəkləyir. Loglar `build.log`, `unreal-incremental-crash.log` və `build-fresh.log`.
- **23/23 PASS**, 0 warning, 0 fail. `CafeV2` 16, `Transport` 4, `TableProps.Rules`, `DominoReplication` və `DominoGameFlow` hərəsi 1. Log `Saved/TablePropsVerify/unreal.log`, nəticə `Saved/TablePropsVerify/unreal/index.json`.

```powershell
Build.bat DominonlineEditor Win64 Development "<project>/Dominonline.uproject" -MaxParallelActions=2 -NoXGE -NoUBA -DisableAdaptiveUnity -WaitMutex
UnrealEditor-Cmd.exe "<project>/Dominonline.uproject" -game -NullRHI -unattended -nosound -nop4 -nosplash -NoAutoSave -DominoNetworkFixture "-ExecCmds=Automation RunTests Dominonline.TableProps+Dominonline.Transport+Dominonline.DominoReplication+Dominonline.CafeV2+Dominonline.DominoGameFlow" "-TestExit=Automation Test Queue Empty"
```

## 2. Worker gateway və WebSocket — PASS

- Typecheck keçdi. Engine, gateway və reliability üzrə **46/46 PASS**, 22,37 saniyə. Test iki dəstəkləyən klientin loadout-u qarşılıqlı görməsini, reconnect bərpasını, köhnə klientin əvvəlki formatı almasını və gameplay revision/receipt-in kosmetikadan təsirlənməməsini yoxladı.
- Köhnə vaxt limitləri işçi prosesin hazırlıq mərhələsində, paralel Unreal build-i PCH virtual yaddaş xətası verəndə baş verib. Bu icrada Unreal çıxandan sonra təxminən 20,65 GiB virtual yaddaş boş idi. Miniflare dinamik `127.0.0.1:57554` portunda hazır oldu, əlaqə və teardown qeydləri tamamlandı. Port toqquşması müşahidə edilmədi və əvvəlki vaxt limiti təkrarlanmadı. Mövcud dəlil resurs sıxlığına uyğundur, köhnə prosesin daxili bloklanma səbəbi ayrıca sübut edilməyib.
- Testlər ayrıca və ardıcıl işə salındı, Worker kodunda düzəliş lazım olmadı. Sınağa aid `node`, `esbuild` və `workerd` qalıqları müşahidə olunmadı. Loglar `Saved/TablePropsVerify/worker-check.log`, `worker.log`, `worker.stderr.log`, `worker-lifecycle.jsonl` və `worker-memory.json`.

```powershell
npm run check
node --import tsx --test --test-concurrency=1 --test-timeout=90000 test/engine.test.ts test/gateway.test.ts test/reliability.test.ts
```

## 3. Şifrəli UDP loopback

- **Master 5 PASS** · `./tools/validate_master5_loopback.ps1`. Dörd proses bütün loadout-ları gördü. Dörd gediş və dörd menyu qayıdışı təsdiqləndi. Log `Saved/TablePropsVerify/master5.log`, nəticə `Saved/Master5/Loopback-e792e9bf6db845a98b076ffad1322762/summary.json`.
- **Master 7 PASS** · `./tools/validate_master7_loopback.ps1`. İlk icrada iki reconnect keçdi, üçüncü cəhddə server oturacağı bərpa etsə də klient snapshot almadan 15 saniyəlik cəhd limitinə çatdı. İkinci icrada yalnız fixture proseslərinə `t.MaxFPS 45` əlavə edildi. Keçid şərtləri və reconnect müddəti saxlanıldı.
- İkinci icrada dörd proses doqquz əl oynadı. Altı real kəsilmə və qayıdışda loadout təsdiqləndi. 218 dörd-klient vəziyyətində daşların mülkiyyəti və sayı uyğun gəldi. Son nəticə bütün klientlərdə eyni idi və dördü də menyuya qayıtdı. Log `Saved/TablePropsVerify/master7.log`, nəticə və `cycle*-seat2.json` faylları `Saved/Master7/Reconnect-e2818f22935e4e229c2d4d044b90736c/` qovluğundadır. İlk icranın detalları `Saved/Master7/Reconnect-951a2eb8551649f2a73f9e0100274879/` qovluğundadır.

## 4. D3D11 render — PASS

- `Dominonline.TableProps.Rendered.Review` dörd oturacaqda 12 konkret mesh, 14 daşdan ibarət qanuni zəncir və üç 1600×900 kadr yaratdı. Local/Left/Across/Right sıra ilə Şah, Qızılı, Mis və Klassik qəlyan istifadə olundu. Dörd mesh-in aşağı sərhədi yer səviyyəsinə 2 sm daxilində idi. Yekun render testi 1/1 keçdi. Log `Saved/TablePropsVerify/render-spacing.log`, nəticə `Saved/TablePropsVerify/render-spacing/index.json`, build logu `Saved/TablePropsVerify/build-render-spacing.log`.
- İlk kadrlarda Şah qəlyanının şlanqı kreslonun yan taxtası ilə üst-üstə düşürdü. `Placement` daxilində qəlyanın yan məsafəsi 50 sm-dən 66 sm-ə artırıldı. `DominoTablePropsTest` indi yan məsafənin ən azı 64 sm və masa kənarına radial məsafənin ən azı 20 sm olmasını yoxlayır. İlk kadrlar `Saved/TableProps/Rendered_20261103_142246/` qovluğundadır.
- `Rendered_20261103_142420` icrasında Qızılı və Mis qəlyan eyni uzaq küncdə bir-birinə çox yaxın qalmışdı. Across qəlyanı X oxu üzrə 86 sm arxaya çəkildi. Minimum 45 sm məsafə yoxlaması altı oturacaq cütü üçün bütün dörd kataloq modelinin birləşmiş, çevrilmiş XY mesh sərhədlərini müqayisə edir.
- Yekun üç kadr vizual olaraq yoxlanıldı. Qəlyanlar döşəmə səviyyəsində, kresloların yanında və masa sahəsindən kənardadır. Left və Across qəlyanları arasında aydın boşluq var. Local–Left aşağı-sol küncü açıq qalır. İçki və çərəzlər keçənin üstündədir və daşlara dəymir. Şah qəlyanının yaqut gövdəsində tünd tonlar, metal hissələrdə qızılı tonlar və yerli işıq parıltıları görünür. Ümumi ağarma yoxdur.
- [Oyunçu kamerası](<D:/Games/Unreal Projects/Dominonline/Saved/TableProps/Rendered_20261103_185027/01_Player.png>) · [Yuxarıdan](<D:/Games/Unreal Projects/Dominonline/Saved/TableProps/Rendered_20261103_185027/02_Overhead.png>) · [Şah qəlyanı](<D:/Games/Unreal Projects/Dominonline/Saved/TableProps/Rendered_20261103_185027/03_Royal.png>).
- Son yerləşdirmədən sonra 45 sm şərti altı cütün hamısında keçdi. Beş NullRHI test qrupu təkrar işlədi və **23/23 PASS** oldu. Log `Saved/TablePropsVerify/unreal-spacing.log`, nəticə `Saved/TablePropsVerify/unreal-spacing/index.json`.

```powershell
UnrealEditor-Cmd.exe "<project>/Dominonline.uproject" -game -d3d11 -windowed -ResX=1600 -ResY=900 -ForceRes -unattended -nosound -nop4 -nosplash -NoAutoSave -DominoNetworkFixture -TablePropsRendered "-ExecCmds=t.MaxFPS 60,Automation RunTests Dominonline.TableProps.Rendered.Review" "-TestExit=Automation Test Queue Empty"
```

## 5. Worker deploy hazırlığı — PASS

Wrangler 4.151.0, mövcud lokal `wrangler.pilot.local.jsonc` və `dominonline-secure-pilot` hədəfi ilə dry-run keçdi. **121,07 KiB** bundle, **28,35 KiB** gzip. Lokal build guard `src/worker.ts` girişini və 0 test importunu təsdiqlədi. Wrangler xəbərdarlığı çıxmadı. Log `Saved/TablePropsVerify/wrangler-dry-run.log`, lokal bundle `Saved/TablePropsVerify/wrangler-pilot/`.

```powershell
cd "D:\Games\Unreal Projects\Dominonline\Backend\CloudflareMultiplayerPoC"
.\node_modules\.bin\wrangler.cmd deploy --dry-run --config wrangler.pilot.local.jsonc --outdir "../../Saved/TablePropsVerify/wrangler-pilot"
```

İcazəli operator üçün canlı əmr ardıcıllığı aşağıdadır. Əvvəl `deployments status` çıxışındakı aktiv version ID-ni qeyd etmək lazımdır. Problem yaranarsa eyni Worker və uyğun Durable Object sxemi üçün həmin ID ilə rollback edilir. Bu əmrlər icra edilməyib.

```powershell
.\node_modules\.bin\wrangler.cmd deployments status --config wrangler.pilot.local.jsonc
.\node_modules\.bin\wrangler.cmd deploy --config wrangler.pilot.local.jsonc
# Rollback lazım olduqda, deploy-dan əvvəl qeyd olunmuş ID-ni daxil et.
$previousVersionId = '<previous-active-version-id>'
.\node_modules\.bin\wrangler.cmd rollback $previousVersionId --config wrangler.pilot.local.jsonc --message "Roll back table props update"
.\node_modules\.bin\wrangler.cmd deployments status --config wrangler.pilot.local.jsonc
```

Rollback Worker versiyasını geri seçir. Durable Object SQLite məlumatları geri çevrilmir. CLI sintaksisi lokal `--help` ilə təsdiqləndi. [Layihənin pilot və rollback təlimatı](<D:/Games/Unreal Projects/Dominonline/Backend/CloudflareMultiplayerPoC/MANUAL_PILOT_DEPLOYMENT.md>).

## 6. Android cihazı — SKIP

`D:\Game\Android\Sdk\platform-tools\adb.exe devices` uğurla işlədi və siyahı boş çıxdı. Log `Saved/TablePropsVerify/adb-devices.log`.

## Dəyişdirilən fayllar

- `Source/Dominonline/DominoTableProps.cpp` · Unity build üçün daxili massiv adı və qəlyanların yerləşmə məsafələri.
- `Source/Dominonline/DominoTablePropsTest.cpp` · döşəmə, masa və kreslo sərhədləri, altı oturacaq cütü üçün 45 sm mesh məsafəsi.
- `Source/Dominonline/DominoTablePropsRenderedTest.cpp` · üç kadr çəkən D3D11 fixture-i.
- `tools/validate_master7_loopback.ps1` · dörd NullRHI prosesinə 45 FPS limiti.
- `TABLE_PROPS_VERIFY_REPORT.md` · bu hesabat.

Production-a deploy edilmədi və commit yaradılmadı.

## HƏLƏ YOXLANMAYIB

- Fiziki Android cihazında quraşdırma, bot matçı, skrinşot və FPS. ADB siyahısı boş idi.
- Canlı Worker deploy-u və rollback, ayrıca paketlənmiş dedicated server və real hesab inventarından rəqibin ekranına qədər vizual ssenari. Yoxlamalar lokal fixture ilə aparıldı.
