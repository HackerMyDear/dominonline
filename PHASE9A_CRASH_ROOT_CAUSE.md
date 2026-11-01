# Phase 9A — Crash root cause

**Status: TESTED.** The crash was reproducible in the visual test's null-RHI configuration. Evidence points to the renderer setup in the test, not a hand-end widget lifetime defect.

## Evidence

- Engine: Unreal Engine 5.8.3, Windows Editor command-line run.
- Test: `Dominonline.HandEnd.Visual.Panel`.
- Reproduction: isolated `-nullrhi` run in `Saved/Phase9/HandEndPanel_nullrhi_repro.log`; one reproduction, process exit 3.
- Exception: `EXCEPTION_ACCESS_VIOLATION` reading `0x00000000000004b8`.
- Project call site: `DominoHandEndTest.cpp:254`, `FWidgetRenderer::CreateTargetFor`; stack continues through UMG and Engine renderer code.
- The test does create widgets and tears down its test world, but the failure occurred while allocating the render target. No stale actor, invalid weak pointer, timer, delegate, or GC evidence appeared in the stack.
- A rendered D3D11 offscreen run passed (`Saved/Phase9/HandEndPanel_rendered_repro.log`, exit 0). Four captures were visually inspected; the full run wrote 14 screenshots (seven cases at 1280×720 and 854×480).

## Repair and regression

`HandEnd.Visual.Panel` now detects `-nullrhi` and reports a clear test failure requiring `-RenderOffscreen -d3d11`. It does not skip the test or return a false pass. The null-RHI rerun reports that incompatibility and exits 255 without an access violation (`Saved/Phase9/HandEndPanel_nullrhi_guard.log`). The rendered D3D11 test remains the valid visual regression and passes.

Capture output now goes to `Saved/Phase9/HandEndValidation/Screens`, preserving the prior `Saved/HandEndValidation/Screens` content.

## Limits

No product-level crash fix was justified: the verified cause is running a Slate render-target test without an RHI. This does not prove every widget teardown or level-transition path safe. The automation exercises seven result-panel states and tears down its world; in-flight animation teardown and real level transitions remain **NOT VERIFIED**.
