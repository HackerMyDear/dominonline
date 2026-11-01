# Phase 5.6 — real JWT nəticələri

Tarix: 15 oktyabr 2026 (Bakı).

## Status: BLOCKED

Bu sessiyada real Supabase login və canlı ES256 JWT mübadiləsi işlədilməyib. Sintetik JWT fixture-ləri real admin login üçün əvəz deyil. Credential, access token və refresh token alınmayıb və hesabatda yoxdur.

Sintetik verifier komandası node --import tsx scripts/verify-pilot-login-fixtures.mjs 32 test case-i uğurla tamamladı; nəticədə realJwtTested:false, externalNetworkRequests:0 qaytarıldı. Bu, fixture coverage barədə sübutdur.

Canlı Worker-dən auth acceptance ayrıca BLOCKED: route-lar hazırda pilot_disabled ilə auth-dan əvvəl bağlanır. Protected endpoint-ə auth bypass və ya pilot aktivləşdirmə edilməyib.

## Operatorun mövcud təhlükəsiz yoxlama addımı

Credential yalnız lokal interaktiv PowerShell prompt-a daxil edilməlidir:

    Set-Location -LiteralPath 'C:\Users\Senan Ehmedov\Documents\Unreal Projects\Dominonline\Backend\CloudflareMultiplayerPoC'
    powershell.exe -NoProfile -ExecutionPolicy Bypass -File .\scripts\verify-pilot-login.ps1

Verifier nəticəsini token və claims olmadan, yalnız sanitized statusla paylaşın. Uğurlu real test üçün verifier-in göstərdiyi signature ES256, rəsmi JWKS kid, issuer, audience, exp, admin UID, canonical hash və local allowlist nəticəsi hamısı keçməlidir. Hazırkı hesabatda bunların heç biri real login üçün iddia edilmir.
