# MASTER 10.8 — Unified translucent theme

Implementation and verification in progress. No PASS claimed until evidence exists.

- Shared scene tint (0.02, 0.01, 0.01, 0.35), emerald sheets (0.06, 0.12, 0.09, 0.80), gold rims (0.85, 0.68, 0.28, 0.55).
- Inventory, tournament, account, play modes, friends/settings and seat lobby adopt the shared theme.
- Independently mounted inventory/tournament sheets suppress the underlying menu and restore it on teardown; nested leases preserve restoration order.
- Back actions move to top-right headers; duplicate bottom navigation remains removed.
- Native rounded Slate amber gradient (#F5C542 → #C88E1A) on OYNA.
- Next: Win64 build, regression/UI tests, ES3.1 visual captures, Android packaging and package/hash audit.

Physical Android appearance, performance and touch testing: HƏLƏ YOXLANMAYIB (UNTESTED).
