# QA-001 Performance

## One-shot snapshot

**CAPTURE PERFORMANCE SNAPSHOT** records the current app delta-time-derived FPS/frame milliseconds, platform used physical memory, and count of non-template `UUserWidget` objects. This is an approximate one-shot diagnostic, not a stable benchmark or per-process memory number. It does not sample game-thread/render-thread timing, animation count, match duration, bot-decision duration, or network queue size as live dashboard metrics.

`stat fps` and `stat unit` are toggles routed to the local Standalone PIE controller. Turn them off by toggling again. The dashboard does not leave continuous tracing or memory profiling active.

## Unavailable presets

No menu/gameplay/four-seat/result/transition profile presets, start/stop trace capture, benchmark capture, or summarized performance export are implemented. The sanitized report can include the one-shot note in recent activity, but not an Unreal Insights trace artifact.

No performance budget claim is made by the automation results. The full-match simulation includes its own deterministic resource-time assertion but is not a rendered performance benchmark.
