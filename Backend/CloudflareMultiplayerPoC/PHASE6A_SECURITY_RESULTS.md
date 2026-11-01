# Phase 6A — lokal multiplayer təhlükəsizlik nəticələri

Tarix: 15 oktyabr 2026 (Bakı).

## Status: PASS (lokal source/test scope)

Final npm.cmd test: 81/81 PASS. Test suite və 1-match local harness aşağıdakıları yoxladı:

- 4 seat; verified member/seat ownership; 5-ci user/member və unauthorized match identity rəddi.
- Snapshot-larda seat və şəxsin öz hand-i var; public state-də hand/hands yoxdur; dörd əlin tile ID-ləri duplicate deyil.
- Nonmember read, invalid token, untrusted/expired auth, nonallowlisted UID reject.
- Legal ownership/turn/rule checks, malformed action, oversized message, duplicate move, stale version və race fencing.
- WS ticket same-user, short expiry, one-use replay; ticket URL query-də rədd; session supersession və per-account connection guard.
- Reconnect snapshot şəxsi hand-i yalnız eyni verified identity-yə qaytarır.
- scripts/load.ts sanitized summary çap edir; body, private payload, ticket, JWT or auth header log etmir.

Local synthetic identity tests live authorization test deyil. Live disabled worker-də auth-before-policy davranışını müşahidə etmək mümkün deyil; 4 real account security BLOCKED olaraq qalır.
