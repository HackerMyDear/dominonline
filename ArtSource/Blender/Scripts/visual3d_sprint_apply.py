"""Run the scoped material and idle passes in one editor commandlet session."""
from pathlib import Path
import runpy
import unreal

scripts = Path(unreal.Paths.project_dir()).resolve() / 'ArtSource/Blender/Scripts'
for name in ('visual3d_sprint_materials.py', 'visual3d_sprint_idle.py'):
    runpy.run_path(str(scripts / name), run_name='__main__')
unreal.log('VISUAL3D_ART_APPLY_COMPLETE')
