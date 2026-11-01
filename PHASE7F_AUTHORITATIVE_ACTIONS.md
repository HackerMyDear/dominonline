# Phase 7F — Server-authoritative action lifecycle

**Status:** IMPLEMENTED · COMPILED · TESTED (view-model/action lifecycle)

## İcra olunan iş

Action API remote tile seçimini, sol/sağ yerləşdirmə niyyətini, PASS, submit, explicit retry və pending action izləməsini dəstəkləyir. Yerli yoxlamalar əl sahibi olma, seat/turn, match/round fazası, legal end və açılış double şərtlərini yoxlayır. Pending request eyni action ID ilə yalnız recovery-dən sonra təkrar göndərilə bilər; pending olduğu vaxt ikinci submit bloklanır. Təsdiqlənmiş server event action ID-ni bağlayır, rejection server nəticəsi kimi saxlanır və stale response daha yeni snapshot-u əvəz edə bilmir.

Board optimistic olaraq dəyişdirilmir. Bu, server təsdiqindən əvvəl daimi oyun vəziyyəti və UDP gameplay ilə qarışıq authority yaratmır.

## İnteqrasiya sərhədi

API hazırdır və LocalMock lifecycle sınağı var. Hazırkı 3D domino klikləri remote API-ni çağırmır; remote board presenter və authenticated session olmadığı üçün UI-dan WebSocket action-a tam axın IMPLEMENTED deyil. Live backend action schema-da olmayan komanda yaradılmayıb. UDP action path dəyişməyib.

## Sübut

- `Dominonline.Transport.MatchViewAndActionLifecycle`: PASS.
- `Dominonline.Transport.LocalMockProtocolFlow`: PASS.
- Windows Editor son build: COMPILED PASS.
- Eyni action ID, duplicate submit, accepted event, rejection/recovery və hand ownership lifecycle testlərə daxildir.

## Qalan yoxlama

Server rejection-i ekranda board rollback ilə göstərən rendered UI axını NOT VERIFIED; mock action testləri live network və auth yoxlaması sayılmır. Action cancellation-in tam widget lifecycle-ı da hazır remote UI olmadığı üçün NOT VERIFIED-dir.
