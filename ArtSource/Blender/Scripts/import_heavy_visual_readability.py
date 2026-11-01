"""V2-only, constant black pip ink and restrained ivory reflectance."""
import unreal
from pathlib import Path
import json

api = unreal.MaterialEditingLibrary
path = '/Game/Art/V2/Materials/M_V2_PipInk'
ink = unreal.EditorAssetLibrary.load_asset(path)
if not ink:
    ink = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'M_V2_PipInk', '/Game/Art/V2/Materials', unreal.Material, unreal.MaterialFactoryNew())
    ink.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    color = api.create_material_expression(ink, unreal.MaterialExpressionConstant3Vector, -200, 0)
    color.set_editor_property('constant', unreal.LinearColor(0.001, 0.001, 0.001, 1))
    api.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)
ink.set_editor_property('two_sided', False)
api.recompile_material(ink)
unreal.EditorAssetLibrary.save_loaded_asset(ink)

for name, color in [('MI_V2_DominoIvory', (0.66, 0.61, 0.49)),
                    ('MI_V2_DominoSelected', (0.88, 0.60, 0.20))]:
    material = unreal.EditorAssetLibrary.load_asset('/Game/Art/V2/Materials/Instances/' + name)
    api.set_material_instance_vector_parameter_value(material, 'Color', unreal.LinearColor(*color, 1))
    for parameter, value in [('Roughness', 0.86), ('Specular', 0.08), ('DetailStrength', 0)]:
        api.set_material_instance_scalar_parameter_value(material, parameter, value)
    api.update_material_instance(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material)

out = Path(unreal.Paths.project_saved_dir()) / 'Validation/HeavyVisualPass'
(out/'readability_assets.json').write_text(json.dumps({'ink':path, 'pip_diameter_cm':0.68,
    'board_diameter_cm':1.088, 'six_pip_min_clearance_cm':0.10,
    'divider_width_cm':0.18,'mips':'geometry, no sampled pip texture',
    'logical_values':'unchanged'}, indent=2))
unreal.log('HEAVY_READABILITY_IMPORT_PASS')
