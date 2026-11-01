# İlkin audit — Phase 5.6, 5.7, 6A və 6B

Tarix: 15 oktyabr 2026 (Bakı). Bu sənəd implementation və test dəyişikliklərindən əvvəlki vəziyyəti qeyd edir.

## Repository vəziyyəti

- Workspace: Dominonline; Git branch: master.
- Audit başlananda git status --short 266 dirty/untracked status sətri göstərirdi. Dəyişikliklər Unreal Source/, Content/, Config/, ArtSource/, Supabase, sənədlər və untracked Backend/ ağacına yayılmışdı. Bunlar istifadəçinin əvvəlki işidir və toxunulmaz saxlanmalıdır.
- Backend qovluğunun özü Git-də untracked idi; içində source, test, config nümunələri və mövcud ignored .local-state/, .pilot-dist/, .verification/, .wrangler/, node_modules/ qovluqları vardı.
- Workspace-də AGENTS.md tapılmadı.
- Bu tapşırığın 21 nəticə faylı başlanğıcda yox idi. Mövcud faza hesabatları və generated qovluqlar saxlanılır; yeni müvəqqəti nəticələr üçün ayrıca unikal qovluq istifadə olunacaq.
- Heç bir fayl silinməyib, stage edilməyib və commit olunmayıb.

## Oxunan ilkin mənbələr

- Phase 5.1 rollback düzəlişi, Phase 5.2 disabled deployment, Phase 5.4 real JWT workflow, Phase 5.5 Stage A hesabatı və Stage B preflight.
- Backend package.json, Wrangler konfiqurasiyaları, TypeScript config-i, production worker, Supabase JWT verifier, Match Durable Object/engine, PilotGuard/policy, testlər və mövcud scripts/load.ts dörd-klient harness-i.
- Mövcud API protocol, architecture, cost estimate, operator/monitoring/runbook sənədləri.

## Tarixi sübut və bu auditdə hələ yoxlanmayanlar

- Phase 5.5 Stage A hesabatı 81 backend testinin, TypeScript check-in, production build guard-ın və Wrangler dry-run-ın o tarixdə PASS olduğunu bildirir. Bu audit həmin nəticələri yeni icra kimi qəbul etmir; bu işdə yenidən işlədiləcək.
- Stage B hesabatı yalnız read-only preflight idi: PILOT_ALLOWLIST secret-i dəyişdirilməyib, staged version yaradılmayıb və trafik promote/deploy edilməyib. Dəqiq Cloudflare secret məzmunu readback edilə bilməz.
- Phase 5.4 hesabatında interaktiv login verifier düzəldilsə də real Supabase login BLOCKED idi; istifadəçi öz PowerShell terminalında əvvəlcədən mövcud scripts/verify-pilot-login.ps1 skriptini işlətməli idi. Bu audit token/credential əldə etməyib və real login icra etməyib.
- Tarixi Cloudflare disabled version UUID-si deployment-in cari vəziyyətini sübut etmir. Cari versiya, endpoint davranışı və hesab identity-si yalnız read-only üsullarla ayrıca yoxlanacaq.
- Lokalda PILOT_ENABLED=false və allowlist/hash hələ bu ilkin auditdə yenidən ölçülməyib; növbəti read-only auditdə yalnız sanitized nəticələr yazılacaq.
- Full-game 4 client flow, 5/25/50-match ölçmələri və real deployed authentication nəticələri hələ bu tapşırıqda icra edilməyib.

## Təhlükəsizlik və əhatə sərhədi

Bu işdə Cloudflare secret, deployment, version promotion, billing, Supabase production state, production Durable Object və Unreal/Android artefaktları dəyişdirilməyəcək. Real gameplay session açılmayacaq. Cloudflare yoxlamaları yalnız metadata və pilot-disabled HTTP/WebSocket rəddi ilə məhdud olacaq. Git stage/commit/reset/clean aparılmayacaq.
