"""Full-editor derivative import; original source libraries and prior-pass reports are preserved."""
import unreal,json
from pathlib import Path
ROOT=Path(unreal.Paths.project_dir());OUT=ROOT/'Saved/Validation/FinalReferencePolish';OUT.mkdir(parents=True,exist_ok=True)
# Reuse the established idempotent FBX/material/LOD import contract, redirecting
# source and evidence to this pass. No changes to the previous import script.
original=(ROOT/'ArtSource/Blender/Scripts/import_visual_gap_characters.py').read_text()
original=original.replace("Exports/Characters/VisualGapClosure'","Exports/Characters/ReferencePolish'")
original=original.replace("Saved/Validation/VisualGapClosure'","Saved/Validation/FinalReferencePolish'")
exec(compile(original,'reference_character_import','exec'),globals())
api=unreal.MaterialEditingLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools()
added=[]

# Vertex-alpha neck cleanup retains face pores/colour. Skin uses inexpensive
# diffuse-derived roughness variation; no subsurface pass, groom or new texture.
for kind in ('Elder','Mature','Young'):
    mat=unreal.load_asset(CHAR+'/Materials/M_V2_Identity_'+kind+'_Skin')
    # Preserve old normal graph until the new graph is fully connected; broad
    # type-based reuse could otherwise reuse its lerp for the neck blend.
    expressions[mat.get_path_name()]=[]
    diffuse=sample(mat,skins[kind],1)
    vc=node(mat,unreal.MaterialExpressionVertexColor)
    clean=node(mat,unreal.MaterialExpressionConstant3Vector,constant=unreal.LinearColor(.52,.28,.18,1))
    neck=node(mat,unreal.MaterialExpressionLinearInterpolate);connect(diffuse,'RGB',neck,'A');connect(clean,'',neck,'B');connect(vc,'A',neck,'Alpha')
    tint=color(mat);product=node(mat,unreal.MaterialExpressionMultiply);connect(neck,'',product,'A');connect(tint,'RGB',product,'B')
    prop(product,'',mat,unreal.MaterialProperty.MP_BASE_COLOR)
    rough=node(mat,unreal.MaterialExpressionLinearInterpolate);connect(constant(mat,.49),'',rough,'A');connect(constant(mat,.67),'',rough,'B');connect(diffuse,'R',rough,'Alpha')
    prop(rough,'',mat,unreal.MaterialProperty.MP_ROUGHNESS)
    prop(constant(mat,.23),'',mat,unreal.MaterialProperty.MP_SPECULAR)
    normal_sample=sample(mat,normal,1,normal=True)
    soft=node(mat,unreal.MaterialExpressionLinearInterpolate)
    connect(node(mat,unreal.MaterialExpressionConstant3Vector,constant=unreal.LinearColor(0,0,1,1)),'',soft,'A')
    connect(normal_sample,'RGB',soft,'B');connect(constant(mat,.38),'',soft,'Alpha')
    exposed=node(mat,unreal.MaterialExpressionLinearInterpolate)
    connect(soft,'',exposed,'A')
    connect(node(mat,unreal.MaterialExpressionConstant3Vector,constant=unreal.LinearColor(0,0,1,1)),'',exposed,'B')
    connect(vc,'A',exposed,'Alpha')
    prop(exposed,'',mat,unreal.MaterialProperty.MP_NORMAL)
    save(mat)

options=unreal.FbxImportUI();options.automated_import_should_detect_type=False;options.mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION
options.import_mesh=False;options.import_animations=True;options.import_materials=False;options.import_textures=False;options.skeleton=skeleton
options.anim_sequence_import_data.set_editor_property('animation_length',unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
task=unreal.AssetImportTask();task.filename=str(SOURCE/'A_V2_Shuffle.fbx');task.destination_path=CHAR+'/Animations';task.destination_name='A_V2_Shuffle'
task.automated=True;task.save=True;task.replace_existing=True;task.options=options;tools.import_asset_tasks([task])
anim=unreal.load_asset(CHAR+'/Animations/A_V2_Shuffle');added.append(anim.get_path_name())

REF='/Game/Art/V2/ReferencePolish'
def fresh_material(name):
    mat=unreal.load_asset(REF+'/Materials/'+name) or tools.create_asset(name,REF+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    expressions[mat.get_path_name()]=list(api.get_material_expressions(mat));return mat
glass=fresh_material('M_Ref_Glass')
fresnel=node(glass,unreal.MaterialExpressionFresnel,exponent=4.0,base_reflect_fraction=.08)
opacity=node(glass,unreal.MaterialExpressionLinearInterpolate);connect(constant(glass,.14),'',opacity,'A');connect(constant(glass,.62),'',opacity,'B');connect(fresnel,'',opacity,'Alpha')
prop(opacity,'',glass,unreal.MaterialProperty.MP_OPACITY)
prop(node(glass,unreal.MaterialExpressionConstant3Vector,constant=unreal.LinearColor(.65,.72,.80,1)),'',glass,unreal.MaterialProperty.MP_BASE_COLOR)
prop(constant(glass,.10),'',glass,unreal.MaterialProperty.MP_ROUGHNESS);prop(constant(glass,.60),'',glass,unreal.MaterialProperty.MP_SPECULAR)
glass.set_editor_property('blend_mode',unreal.BlendMode.BLEND_TRANSLUCENT)
glass.set_editor_property('translucency_lighting_mode',unreal.TranslucencyLightingMode.TLM_SURFACE)
glass.set_editor_property('two_sided',False)
api.recompile_material(glass);unreal.EditorAssetLibrary.save_loaded_asset(glass);added.append(glass.get_path_name())
tea=fresh_material('M_Ref_AmberTea');vc=node(tea,unreal.MaterialExpressionVertexColor)
multiply=node(tea,unreal.MaterialExpressionMultiply);connect(vc,'',multiply,'A');connect(node(tea,unreal.MaterialExpressionConstant3Vector,constant=unreal.LinearColor(.30,.075,.009,1)),'',multiply,'B')
prop(multiply,'',tea,unreal.MaterialProperty.MP_BASE_COLOR);prop(constant(tea,.24),'',tea,unreal.MaterialProperty.MP_ROUGHNESS);prop(constant(tea,.36),'',tea,unreal.MaterialProperty.MP_SPECULAR)
tea.set_editor_property('blend_mode',unreal.BlendMode.BLEND_OPAQUE);api.recompile_material(tea);unreal.EditorAssetLibrary.save_loaded_asset(tea);added.append(tea.get_path_name())
brass=unreal.load_asset('/Game/Art/V2/VisualGap/Materials/M_V2_GapBrass')
task=unreal.AssetImportTask();task.filename=str(ROOT/'ArtSource/Blender/Exports/ReferencePolish/SM_Ref_ArmuduTea.fbx')
task.destination_path=REF+'/Meshes';task.destination_name='SM_Ref_ArmuduTea';task.automated=True;task.save=True;task.replace_existing=True
options=unreal.FbxImportUI();options.automated_import_should_detect_type=False;options.mesh_type_to_import=unreal.FBXImportType.FBXIT_STATIC_MESH
options.import_mesh=True;options.import_materials=False;options.import_textures=False
options.static_mesh_import_data.set_editor_property('combine_meshes',True)
options.static_mesh_import_data.set_editor_property('vertex_color_import_option',unreal.VertexColorImportOption.REPLACE)
options.static_mesh_import_data.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
task.options=options;tools.import_asset_tasks([task]);mesh=unreal.load_asset(REF+'/Meshes/SM_Ref_ArmuduTea')
for i,slot in enumerate(mesh.get_editor_property('static_materials')):
    name=str(slot.get_editor_property('material_slot_name'));mesh.set_material(i,glass if 'Glass' in name else tea if 'Tea' in name else brass)
unreal.EditorAssetLibrary.save_loaded_asset(mesh);added.append(mesh.get_path_name())
report['assets']=list(dict.fromkeys(report['assets']));report['additional_assets']=added;report['glass']='one translucent slot; no refraction input or scene texture';report['tea']='opaque depth-coloured volume'
(OUT/'reference_import_assets.json').write_text(json.dumps(report,indent=2))
unreal.log('REFERENCE_POLISH_IMPORT_PASS '+json.dumps(added))
