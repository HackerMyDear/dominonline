import sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from export_static_mesh import box, finish, material, reset_scene

reset_scene()
wood = material("M_V2_ChairWood", (0.18, 0.085, 0.045))
cushion = material("M_V2_ChairCushion", (0.23, 0.14, 0.10))
parts = [
    box("Seat", (0.44, 0.43, 0.045), (0, 0, 0.445), wood, 0.010),
    box("Cushion", (0.385, 0.36, 0.018), (0, -0.005, 0.477), cushion, 0.008),
]
for x in (-0.19, 0.19):
    for y in (-0.18, 0.18):
        parts.append(box(f"Leg_{x}_{y}", (0.042, 0.042, 0.425), (x, y, 0.2125), wood, 0.006))
for x in (-0.19, 0.19):
    parts.append(box(f"BackPost_{x}", (0.042, 0.042, 0.36), (x, 0.18, 0.625), wood, 0.006))
parts.append(box("BackRail", (0.42, 0.038, 0.12), (0, 0.18, 0.73), wood, 0.009))
parts.append(box("FrontStretcher", (0.34, 0.025, 0.025), (0, -0.18, 0.22), wood, 0.004))
parts.append(box("RearStretcher", (0.34, 0.025, 0.025), (0, 0.18, 0.22), wood, 0.004))
finish("SM_V2_CafeChair_A", "Furniture", parts, (0.0, 0.0, 0.0), (0.44, 0.43, 0.805))
