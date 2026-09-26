import sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from export_static_mesh import box, finish, material, reset_scene

reset_scene()
wood = material("M_V2_TableWood", (0.14, 0.067, 0.035))
felt = material("M_V2_TableFelt", (0.025, 0.16, 0.12))
parts = [
    box("TopCore", (1.12, 1.12, 0.04), (0, 0, 0.72), wood, 0.012),
    box("FeltInset", (0.98, 0.98, 0.007), (0, 0, 0.7455), felt, 0.002),
]
for y in (-0.525, 0.525):
    parts.append(box(f"FrameY_{y}", (1.12, 0.07, 0.025), (0, y, 0.7475), wood, 0.007))
for x in (-0.525, 0.525):
    parts.append(box(f"FrameX_{x}", (0.07, 0.98, 0.025), (x, 0, 0.7475), wood, 0.007))
for x in (-0.47, 0.47):
    for y in (-0.47, 0.47):
        parts.append(box(f"Leg_{x}_{y}", (0.075, 0.075, 0.70), (x, y, 0.35), wood, 0.009))
parts.append(box("ApronFront", (0.92, 0.03, 0.10), (0, -0.47, 0.66), wood, 0.005))
parts.append(box("ApronRear", (0.92, 0.03, 0.10), (0, 0.47, 0.66), wood, 0.005))
finish("SM_V2_DominoTable_Hero", "Furniture", parts, (0.0, 0.0, 0.0), (1.12, 1.12, 0.76))
