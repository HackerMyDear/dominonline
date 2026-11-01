# GAME-002B responsive layout

The established SafeZone → ScaleBox → design canvas structure remains in place. Desktop layouts use 1280×720 logical units; portrait uses the existing 720-unit-wide tall design. Settings and result content scroll within bounded modal regions. Footer navigation does not belong to the scroll content.

The existing responsive automation covers 1920×1080, 1600×900, 1366×768, 1280×720, 2560×1440, 3440×1440, 854×480 landscape and representative portrait sizes. These assertions check logical bounds, menu composition, hand capacity, camera-input exclusions and retention of private hand state.

Rendered acceptance is a separate gate. GAME002B uses an actual D3D11 Windows game session for 1280×720, 1600×900 and 1920×1080, plus a native windowed-fullscreen capture. The test asserts actual viewport dimensions before saving screenshots. Two early runs detected engine/native-window clamping of 1920×1080 to 1680×1050. The isolated fixture now enables the explicit ForceRes override and increases only its own SWindow maximum size. Captures are original viewport screenshots, without image resizing. The 1920×1080 client render extends beyond the physical 1680×1050 desktop; it does not change OS display settings or production window policy. No acceptance claim is based on the initially clamped images.

Rendered 2560×1440, 3440×1440 and physical mobile device acceptance are not claimed. Logical tests cover those design paths; the final rendered report lists the actual captured dimensions.
