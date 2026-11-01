"""Create an isolated trial material. Does not assign it to gameplay assets.

Root owns invocation in Unreal and the separate reviewed C++ integration.
The existing M_V2_PipInk, pip mesh, ivory materials and maps stay untouched.
"""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
out = root / 'Saved/Validation/FinalP0Closure2/Domino'
out.mkdir(parents=True, exist_ok=True)
api = unreal.MaterialEditingLibrary
path = '/Game/Art/V2/Materials/M_V2_PipInkAdaptiveSix'
material = unreal.load_asset(path)
if not material:
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        'M_V2_PipInkAdaptiveSix', '/Game/Art/V2/Materials',
        unreal.Material, unreal.MaterialFactoryNew())
if not material:
    raise RuntimeError('Could not create isolated adaptive-six material')
api.delete_all_material_expressions(material)
material.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
material.set_editor_property('blend_mode', unreal.BlendMode.BLEND_OPAQUE)
material.set_editor_property('two_sided', False)
# Largest current board/preview XY scale is <=1.6. A rotation about the half
# center moves at most sqrt(2)*(sqrt(.86^2+.682^2)+.35)*1.6 = 3.28cm.
# UE uses this to extend culling bounds as well as clamp per-axis WPO.
material.set_editor_property('max_world_position_offset_displacement', 3.4)

ink = api.create_material_expression(material, unreal.MaterialExpressionConstant3Vector)
ink.set_editor_property('constant', unreal.LinearColor(.0007, .0007, .0007, 1))
api.connect_material_property(ink, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR)

custom = api.create_material_expression(material, unreal.MaterialExpressionCustom)
custom.set_editor_property('description', 'Rotate only far compressed six patterns by 90 degrees')
custom.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
custom.set_editor_property('code', (root / 'ArtSource/Blender/Scripts/final_p0_adaptive_six.hlsl').read_text(encoding='utf-8'))
inputs = []
for name in ['Enabled', 'Row', 'Column', 'PreviousFrame']:
    item = unreal.CustomInput()
    item.set_editor_property('input_name', name)
    inputs.append(item)
custom.set_editor_property('inputs', inputs)

for index, name in enumerate(['Enabled', 'Row', 'Column']):
    value = api.create_material_expression(material, unreal.MaterialExpressionScalarParameter)
    value.set_editor_property('parameter_name', 'AdaptiveSix' + name)
    value.set_editor_property('default_value', 0)
    value.set_editor_property('use_custom_primitive_data', True)
    value.set_editor_property('primitive_data_index', index)
    if not api.connect_material_expressions(value, '', custom, name):
        raise RuntimeError('CPD connection failed: ' + name)

previous = api.create_material_expression(material, unreal.MaterialExpressionPreviousFrameSwitch)
for name, scalar in [('Current Frame', 0), ('Previous Frame', 1)]:
    value = api.create_material_expression(material, unreal.MaterialExpressionConstant)
    value.set_editor_property('r', scalar)
    if not api.connect_material_expressions(value, '', previous, name):
        raise RuntimeError('PreviousFrameSwitch connection failed: ' + name)
if not api.connect_material_expressions(previous, '', custom, 'PreviousFrame'):
    raise RuntimeError('PreviousFrame input connection failed')
if not api.connect_material_property(custom, '', unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET):
    raise RuntimeError('WPO connection failed')

errors = list(api.recompile_material(material))
report = {
    'material': material.get_path_name(), 'compile_errors': errors,
    'compilation_success': not errors, 'native_readability_pass': False,
    'status': 'TRIAL MATERIAL ONLY; native stationary/motion phone validation required',
    'custom_primitive_data': {'0': 'six enable', '1': 'row -1/0/+1', '2': 'column -1/+1'},
    'far_smaller_projected_local_axis_transition_px': [2.0,2.4],
    'row_to_column_projection_ratio_transition': [.64,.72],
    'max_wpo_cm': 3.4, 'endpoint_ink_area_change': 0,
    'transitional_ink_area_ratio_minimum': .5, 'mesh_triangle_change': 0,
    'additional_material_slots': 0, 'additional_render_sections': 0,
    'additional_draw_calls': 'UNMEASURED: WPO can add velocity-pass submissions',
    'texture_samples': 0, 'camera_tile_board_rule_changes': False,
    'existing_assets_modified': False,
}
(out / 'adaptive_six_import.json').write_text(json.dumps(report, indent=2) + '\n', encoding='utf-8')
if errors:
    raise RuntimeError('Adaptive six material compilation failed: ' + '\n'.join(errors))
unreal.EditorAssetLibrary.save_loaded_asset(material)
unreal.log('ADAPTIVE_SIX_TRIAL_COMPILED ' + json.dumps(report))
