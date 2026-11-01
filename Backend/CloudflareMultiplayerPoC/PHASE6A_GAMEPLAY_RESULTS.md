# Phase 6A — gameplay nəticələri

Tarix: 15 oktyabr 2026 (Bakı).

## Status: LOCAL MULTIPLAYER PASS

npm.cmd test final run: 81 test, 81 pass, 0 fail, 0 skipped.

Gameplay sübutu:

- Engine testləri legal tile placement, board left/right, doubles, invalid placement, pass, turn owner, score, locked/tie carry, 101 set/match rules və timeout-u əhatə edir.
- Bütün legal action-larla 4 nəfərli match üç match-win target-ına çatır.
- Local signed production gateway testi dörd distinct synthetic identity ilə match açır, seat/ready/start axınını keçir, yalnız own hand alındığını yoxlayır və reconnect edir.
- Eyni move ID/idempotency, stale version, illegal tile və concurrent action race coverage keçir.

Oyun semantics-i bu işdə dəyişdirilməyib. Test keçməsi real Supabase hesabı və ya Cloudflare traffic-i demək deyil. Mövcud “200 clients in 50 independent local engine matches” testinin 50 engine Match obyektində bir owner ilə işlədiyi yoxlanıb; bu, 200 seat/WebSocket və ya 50 dörd nəfərlik match load testi sayılmır.

Full three-win test real 101 tournament UX, physical device sessions, score display or final Supabase result delivery-ni sınaqdan keçirmir.
