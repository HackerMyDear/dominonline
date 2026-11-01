# MASTER 10.7 translucent menu

1. Establish failing UI assertions for the backdrop and menu card opacity, hero contrast and retained navigation routes.
2. Replace opaque root and account layers with a single low-opacity viewport tint, gradient edge scrims, translucent card brushes and modal-only dimming. Keep the user's requested removal of duplicate bottom navigation.
3. Compile, run menu/account/guest and wider regression tests, and capture the real ES3.1 scene with UI included as well as world-only reference images.
4. Inspect captures, document actual evidence and limitations in MASTER_10_7_TRANSLUCENT_MENU_REPORT.md. Build the Android artifact if the available toolchain succeeds.
