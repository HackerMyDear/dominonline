# Phase 5.6 — autentifikasiya auditi

Tarix: 15 oktyabr 2026 (Bakı).

## Nəticə

| Sahə | Status | Sübut |
|---|---|---|
| Lokal deterministik autentifikasiya | PASS | Tam test dəstində ES256/RS256 JWKS, issuer/audience/role/expiry/kid, HS256 Auth /user, outage və revoked-token testləri keçir |
| Real Supabase admin login | BLOCKED | Bu icrada real istifadəçi credentials və token istifadə edilməyib; operatorun interaktiv verifier-i tələb olunur |
| Deployed Worker auth acceptance | BLOCKED | Worker disabled gate bütün protected route-ları auth-dan əvvəl dayandırır; bu təhlükəsizdir, amma live auth PASS sübutu deyil |

## Verifier davranışı

src/auth/SupabaseTokenVerifier.ts asymmetric ES256 və RS256 imzalarını rəsmi issuer JWKS endpoint-indən yoxlayır. Token kid-i boş ola bilməz; alqoritm yalnız ES256/RS256-a məhdudlaşdırılıb; issuer, authenticated audience, role, UUID sub, exp və varsa nbf yoxlanılır. Tokenin özündə verilən key URL-i etibarlı mənbə sayılmır.

Legacy HS256 yalnız Supabase Auth /user cavabı ilə qəbul edilir və cavab user ID-si token subject-i ilə tutuşdurulur. JWKS fetch/imza xətası HS256 fallback-ə keçmir. HS256 revocation/hesab qəbulu /user vasitəsilə yoxlanılır. ES256/RS256 token üçün hər request-də /user revocation yoxlaması yoxdur; məhdudiyyət token expiry və qalan policy yoxlamalarıdır.

## İşlədilən testlər

- npm.cmd test — 81/81 PASS; JWT verifier regression testləri daxil.
- node --import tsx scripts/verify-pilot-login-fixtures.mjs — 32/32 sintetik fixture PASS, realJwtTested:false, xarici şəbəkə çağırışı 0.
- npm.cmd run check — PASS.

Fixture nəticələri real login hesab edilmir. Credentials/JWT-lər hesabatda saxlanmayıb.

## Real login üçün operator addımı

Backend qovluğunda operatorun öz interaktiv PowerShell sessiyasında mövcud verifier-i çalışdırması lazımdır:

    Set-Location -LiteralPath 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Backend\CloudflareMultiplayerPoC'
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\verify-pilot-login.ps1

Yalnız sanitized PASS/FAIL JSON paylaşılmalıdır. Şifrə, access/refresh token, authorization header və JWT claims chat-a göndərilməməlidir. Hazırda nəticə BLOCKED olaraq qalır.
