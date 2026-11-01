# Phase 5.7 — emergency stop və rollback runbook

Tarix: 15 oktyabr 2026 (Bakı). Bu, gələcək operator prosedurudur; heç bir secret yazısı, version promotion, deploy və ya rollback icra edilməyib.

## Dayandırma qərarı

Pilotda unauthorized access, state/privacy pozuntusu, təkrar alarm, artan 5xx, dependency outage və ya quota incident görülərsə incident owner yeni client qoşulmasını dayandırsın və təcili stop prosedurunu işə salsın. Bu tapşırıqda live pilot yoxdur, ona görə production incident baş verməyib.

## Təcili söndürmə

1. Cari Worker/version/traffic metadata-sını qeydə alın.
2. Təsdiqlənmiş operator və ayrıca user authorization ilə PILOT_ENABLED secret-ini false edən candidate hazırlayın. Adi wrangler secret put yeni versiyanı dərhal deploy edə bilər; Stage B-də təsvir olunan versioned secret put → candidate yoxlaması → ayrıca promotion axınını istifadə edin.
3. Candidate-də mövcud sağlam Phase 5.1/5.2 Durable Object kodu və binding/migration mapping qaldığını yoxlayın. Heç vaxt 5.1 alarm data-preservation düzəlişindən əvvəlki defect-li version-a rollback etməyin.
4. Promotion yalnız ayrıca təsdiqdən sonra edilir. Version/deployment list-də active traffic-i və version ID-ni yoxlayın.
5. HTTP smoke: /health cavabını qeyd edin; POST /matches və protected snapshot/action/ticket 503 pilot_disabled qaytarmalıdır.
6. WebSocket upgrade testində 101 əvəzinə 503 pilot_disabled olmasını təsdiqləyin. Match state və alarm-a write etməyin.
7. Error/DO/SQLite/alarms/quota monitorinqini ən azı pilot stop period-u ərzində izləyin.

## Uğursuz candidate və allowlist bərpası

Secret readback yoxdur. Buna görə candidate-i yoxlamaq üçün secret value çıxarmağa çalışmayın. Secret dəyəri səhvdirsə, əvvəlki təsdiqlənmiş allowlist-i local canonical mənbədən bərpa edən yeni candidate yaradın; uyğun current safe code-u saxlayın, version metadata-sını review edin, sonra promotion üçün ayrıca icazə alın. Stage B hesabatındakı əvvəlki allowlist hash 8ea4cb55640a7b8e503a620997f8f6056c0aba4af02248280f931eb49285013f; yeni local hash f2007cae9699566e67040573752be5bf4e7676a1a6f5b38ec9f5c99a2707b1c3. UUID siyahılarını loglara yerləşdirməyin.

wrangler rollback ilə köhnə bug-li code version-a keçməyin. Code rollback, secret rollback və traffic promotion ayrı obyektlərdir; kodun geri çevrilməsi secret value-ni qaytarmır.

## Post-stop validation

- Active deployment ID/version/traffic və secret binding adlarını read-only yoxlayın.
- Public protected routes-da disabled 503, WebSocket-də 101-in olmaması və health nəticəsini sübut kimi saxlayın.
- Durable Object alarm/SQLite error-larını monitor edin; disabled alarm-ların state-i qoruduğunu yerli regression artıq yoxlayıb, bu uzaq mühitdə live proof deyil.
- Stage B secret dəyəri, remote allowlist hash-i, Production DO state və ya user data readback-i iddia etməyin.

Əmrlər və candidate preparation üçün əvvəlki Stage B runbook-a baxın: PHASE55_STAGE_B_PREFLIGHT.md. Bu sənəd deployment/secret əməliyyatına icazə vermir.
