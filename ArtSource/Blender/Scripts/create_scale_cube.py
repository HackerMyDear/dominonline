import sys
from pathlib import Path
sys.dont_write_bytecode = True
sys.path.insert(0, str(Path(__file__).resolve().parent))

from export_static_mesh import box, finish, material, reset_scene

reset_scene()
calibration = material("M_V2_Calibration", (0.5, 0.5, 0.5))
parts = [box("CalibrationCube", (1.0, 1.0, 1.0), (0.0, 0.0, 0.5), calibration)]
finish("SM_V2_ScaleCube_1m", "Validation", parts, (0.0, 0.0, 0.0), (1.0, 1.0, 1.0))
