import sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from export_static_mesh import box, finish, material, reset_scene

reset_scene()
ivory = material("M_V2_DominoIvory", (0.78, 0.73, 0.62))
groove = material("M_V2_DominoGroove", (0.10, 0.085, 0.07))
# Two beveled halves expose a narrow, genuinely recessed divider; the dark
# substrate joins them underneath. Full extents: 50 x 25 x 9 mm.
parts = [
    box("Core", (0.050, 0.025, 0.007), (0, 0, -0.001), groove, 0.00035),
    box("HalfA", (0.02465, 0.025, 0.002), (-0.012675, 0, 0.0035), ivory, 0.00045),
    box("HalfB", (0.02465, 0.025, 0.002), (0.012675, 0, 0.0035), ivory, 0.00045),
]
finish("SM_V2_DominoTile", "Domino", parts, (0.0, 0.0, 0.0), (0.050, 0.025, 0.009))
