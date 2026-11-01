# Created file manifest

All paths below are relative to `Backend/CloudflareMultiplayerPoC/`. No pre-existing project file was modified by this PoC.

1. `.gitignore`
2. `API_PROTOCOL.md`
3. `ARCHITECTURE.md`
4. `COST_ESTIMATE.md`
5. `DOMINO_RULES_CONTRACT.md`
6. `FILE_MANIFEST.md`
7. `LOCAL_SETUP.md`
8. `package-lock.json`
9. `package.json`
10. `PRODUCTION_READINESS.md`
11. `README.md`
12. `TEST_REPORT.md`
13. `tsconfig.json`
14. `UNREAL_INTEGRATION_PLAN.md`
15. `wrangler.jsonc`
16. `wrangler.test.jsonc`
17. `scripts/alarm-smoke.ts`
18. `scripts/complete.ts`
19. `scripts/load.ts`
20. `src/auth/SupabaseTokenVerifier.ts`
21. `src/match/DominoRules.ts`
22. `src/match/MatchDurableObject.ts`
23. `src/match/MatchEngine.ts`
24. `src/protocol/validation.ts`
25. `src/results/MockFinalizer.ts`
26. `src/worker.ts`
27. `test/engine.test.ts`
28. `test/fixture-worker.ts`
29. `test/security.test.ts`

## Phase 2 additions

30. `scripts/build-native.ps1`
31. `test/native/CoreMinimal.h`
32. `test/native/Math/RandomStream.h`
33. `test/native/runner.cpp`
34. `test/differential.test.ts`
35. `test/fixtures/tie-carry.json`
36. `test/gateway.test.ts`
37. `test/reliability.test.ts`
38. `test/verification-worker.ts`
39. `PHASE2_VERIFICATION.md`
40. `PHASE2_RESULTS.json`
41. `PHASE2_CHANGED_FILES.md`

Phase 2 changes to existing prototype files are listed in [PHASE2_CHANGED_FILES.md](PHASE2_CHANGED_FILES.md). No existing Unreal source or asset was modified.

Ignored local byproducts: `node_modules/`, `.verification/`, `.wrangler/`, `.local-state/`, `.dev.vars`, and `*.log`. No file was staged or committed.

## Phase 3 additions

42. `src/pilot/policy.ts`
43. `src/pilot/PilotGuard.ts`
44. `test/pilot-fixtures.ts`
45. `test/phase3-worker.ts`
46. `test/pilot.test.ts`
47. `scripts/pilot-build-check.mjs`
48. `scripts/pilot-build-check.d.mts`
49. `scripts/fixture-build-check.mjs`
50. `scripts/fixture-dev.mjs`
51. `scripts/pilot-probe.mjs`
52. `config/pilot-authorized.local.json`
53. `config/pilot-authorized.example.json`
54. `.dev.vars.pilot.example`
55. `wrangler.pilot.example.jsonc`
56. `PHASE3_PILOT_REPORT.md`
57. `MANUAL_PILOT_DEPLOYMENT.md`
58. `REAL_NETWORK_TEST_PLAN.md`
59. `PILOT_MONITORING.md`
60. `PHASE3_RESULTS.json`
61. `PHASE3_CHANGED_FILES.md`

Current changed-file list: [PHASE3_CHANGED_FILES.md](PHASE3_CHANGED_FILES.md). The authorized local config is ignored and contains UUIDs, not tokens; example configs are empty/disabled. No file was staged or committed.
