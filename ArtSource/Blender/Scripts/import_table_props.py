"""Import the table-prop cosmetics and their shared vertex-colour material.

Full Editor only (StaticMeshEditorSubsystem is unavailable in commandlets).
Saves only packages under /Game/Art/V2/TableProps.
Result: Saved/TableProps/ImportResult.json
"""
import json
import traceback
from pathlib import Path

import unreal

ROOT = Path(unreal.Paths.project_dir()).resolve()
FOLDER = '/Game/Art/V2/TableProps'
EXPORTS = ROOT / 'ArtSource/Blender/Exports/TableProps'
OUT = ROOT / 'Saved/TableProps'
assets = unreal.AssetToolsHelpers.get_asset_tools()
api = unreal.MaterialEditingLibrary


def expr(material, kind, x, y, **properties):
    node = api.create_material_expression(material, kind, x, y)
    for name, value in properties.items():
        node.set_editor_property(name, value)
    return node


def link(source, target, pin, output=''):
    assert api.connect_material_expressions(source, output, target, pin)


def build_material():
    """BaseColor = vertex RGB (exported linear); vertex A: 0 polished metal, 1 matte dielectric."""
    path = FOLDER + '/M_TP_VertexColor'
    mat = unreal.load_asset(path) or assets.create_asset('M_TP_VertexColor', FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    api.delete_all_material_expressions(mat)
    vc = expr(mat, unreal.MaterialExpressionVertexColor, -700, 0)
    # Full metal goes near-black without a reflection capture on ES3.1; .65 keeps brass warm.
    inverse = expr(mat, unreal.MaterialExpressionOneMinus, -560, 120)
    link(vc, inverse, '', 'A')
    metal = expr(mat, unreal.MaterialExpressionMultiply, -450, 120)
    link(inverse, metal, 'A')
    link(expr(mat, unreal.MaterialExpressionConstant, -700, 140, r=.65), metal, 'B')
    rough = expr(mat, unreal.MaterialExpressionLinearInterpolate, -450, 260)
    link(expr(mat, unreal.MaterialExpressionConstant, -700, 220, r=.28), rough, 'A')
    link(expr(mat, unreal.MaterialExpressionConstant, -700, 300, r=.62), rough, 'B')
    link(vc, rough, 'Alpha', 'A')
    assert api.connect_material_property(vc, '', unreal.MaterialProperty.MP_BASE_COLOR)
    assert api.connect_material_property(metal, '', unreal.MaterialProperty.MP_METALLIC)
    assert api.connect_material_property(rough, '', unreal.MaterialProperty.MP_ROUGHNESS)
    api.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat


def import_mesh(fbx, mat):
    name = fbx.stem
    task = unreal.AssetImportTask()
    task.filename, task.destination_path, task.destination_name = str(fbx), FOLDER + '/Meshes', name
    task.automated, task.save, task.replace_existing = True, True, True
    options = unreal.FbxImportUI()
    options.automated_import_should_detect_type = False
    options.mesh_type_to_import = unreal.FBXImportType.FBXIT_STATIC_MESH
    options.import_mesh, options.import_materials, options.import_textures = True, False, False
    data = options.static_mesh_import_data
    data.set_editor_property('combine_meshes', True)
    data.set_editor_property('vertex_color_import_option', unreal.VertexColorImportOption.REPLACE)
    data.set_editor_property('normal_import_method', unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
    data.set_editor_property('generate_lightmap_u_vs', False)
    data.set_editor_property('auto_generate_collision', False)
    task.options = options
    assets.import_asset_tasks([task])
    mesh = unreal.load_asset(FOLDER + '/Meshes/' + name)
    assert mesh, 'import failed: ' + name
    for i in range(len(mesh.get_editor_property('static_materials'))):
        mesh.set_material(i, mat)
    mesh_api = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
    if mesh_api.get_number_verts(mesh, 0) > 3000:
        # Show pieces (premium hookah): 40% LOD1 once it covers under a third of the screen.
        lod1 = unreal.EditorScriptingMeshReductionSettings(percent_triangles=.4, screen_size=.3)
        options = unreal.EditorScriptingMeshReductionOptions(auto_compute_lod_screen_size=False,
            reduction_settings=[unreal.EditorScriptingMeshReductionSettings(percent_triangles=1., screen_size=1.), lod1])
        mesh_api.set_lods(mesh, options)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    box = mesh.get_bounding_box()
    size = box.max - box.min
    return {'path': mesh.get_path_name(), 'size_cm': [round(size.x, 2), round(size.y, 2), round(size.z, 2)],
            'vertices_lod0': mesh_api.get_number_verts(mesh, 0), 'lods': mesh_api.get_lod_count(mesh)}


def main():
    OUT.mkdir(parents=True, exist_ok=True)
    result = {'status': 'RUNNING', 'meshes': []}
    (OUT / 'ImportResult.json').write_text(json.dumps(result))
    try:
        mat = build_material()
        for fbx in sorted(EXPORTS.glob('SM_TP_*.fbx')):
            result['meshes'].append(import_mesh(fbx, mat))
        result['material'] = mat.get_path_name()
        result['status'] = 'PASS' if len(result['meshes']) == len(list(EXPORTS.glob('SM_TP_*.fbx'))) else 'FAILED'
    except Exception:
        result['status'] = 'FAILED'
        result['error'] = traceback.format_exc()
    (OUT / 'ImportResult.json').write_text(json.dumps(result, indent=2))
    unreal.log('TABLE_PROPS_IMPORT_' + result['status'])
    unreal.SystemLibrary.quit_editor()


main()
