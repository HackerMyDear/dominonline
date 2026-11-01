"""Persist morph shader permutations without another skeletal mesh reimport."""
import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir())
api=unreal.MaterialEditingLibrary
rows=[]
for identity in ('Young','Mature','Elder'):
    for section in ('Skin','Hair'):
        mat=unreal.load_asset(f'/Game/Art/V2/FinalP0Closure2/Characters/Materials/M_P0_{identity}_{section}')
        assert mat
        api.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS)
        assert api.has_material_usage(mat,unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS)
        api.recompile_material(mat)
        assert unreal.EditorAssetLibrary.save_loaded_asset(mat)
        rows.append(mat.get_path_name())
(root/'Saved/Visual3D_Sprint2/material-morph-usage.json').write_text(json.dumps(rows,indent=2))
unreal.log('VISUAL3D_SPRINT2_MORPH_USAGE_PASS')
