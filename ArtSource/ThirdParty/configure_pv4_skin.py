"""Targeted normal response adjustment; retain albedo, UVs, roughness and specular."""
import json
import shutil
from pathlib import Path
import unreal

root=Path(unreal.Paths.project_dir())
backup=root/'Saved/PremiumVisual4/BaselineAssets'
backup.mkdir(parents=True,exist_ok=True)
result=[]
for kind in ('Young','Mature','Elder'):
    name='M_P0_'+kind+'_Skin'
    file=root/('Content/Art/V2/FinalP0Closure2/Characters/Materials/'+name+'.uasset')
    saved=backup/file.name
    if not saved.exists(): shutil.copy2(file,saved)
    material=unreal.load_asset('/Game/Art/V2/FinalP0Closure2/Characters/Materials/'+name)
    nodes=[n for n in unreal.MaterialEditingLibrary.get_material_expressions(material)
           if isinstance(n,unreal.MaterialExpressionConstant)
           and (abs(n.get_editor_property('r')-.08)<.0001 or abs(n.get_editor_property('r')-.18)<.0001)]
    assert len(nodes)==1,(name,len(nodes))
    nodes[0].set_editor_property('r',.18)
    unreal.MaterialEditingLibrary.recompile_material(material)
    assert unreal.EditorAssetLibrary.save_loaded_asset(material)
    result.append({'material':material.get_path_name(),'normal_strength_before':.08,'normal_strength_after':.18,
                   'backup':str(saved),'albedo_and_tint':'unchanged','specular':.16})
(root/'Saved/PremiumVisual4/skin_adjustments.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
unreal.log('PV4_SKIN_RESPONSE_SAVED')
unreal.SystemLibrary.quit_editor()
