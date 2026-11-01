"""UE5.8 scoped character import. Run only with all other Unreal/builds stopped.
Back up each original package before saving. Skeleton/animations/clothes protected.
"""
from pathlib import Path
import json,hashlib,shutil,unreal

ROOT=Path(unreal.Paths.project_dir()).resolve()
OUT=ROOT/'Saved/Visual3D_Sprint2'
SOURCE=ROOT/'ArtSource/Blender/Exports/Characters/Visual3DSprint2'
CHAR='/Game/Art/V2/Characters/MainOpponents'
DETAIL='/Game/Art/V2/Visual3DSprint2'
API=unreal.MaterialEditingLibrary
TOOLS=unreal.AssetToolsHelpers.get_asset_tools()
SKEL=unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
report={'variants':[],'assets':[],'normal_detail_strength':.18,'physicalAndroid':'UNTESTED'}

def physical(path):return ROOT/'Content'/(path.removeprefix('/Game/')+'.uasset')
def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def backup(path):
    p=physical(path);target=OUT/'ArtBaseline'/p.relative_to(ROOT/'Content')
    if p.exists() and not target.exists():target.parent.mkdir(parents=True,exist_ok=True);shutil.copy2(p,target)
def save(asset):
    assert unreal.EditorAssetLibrary.save_loaded_asset(asset),asset.get_path_name()
    report['assets'].append(asset.get_path_name())
def node(mat,kind,tag,**props):
    obj=next((e for e in API.get_material_expressions(mat) if e.get_editor_property('desc')=='V3DSprint2:'+tag),None)
    if obj is None:obj=API.create_material_expression(mat,kind);obj.set_editor_property('desc','V3DSprint2:'+tag)
    for k,v in props.items():obj.set_editor_property(k,v)
    return obj
def link(a,output,b,input_name):assert API.connect_material_expressions(a,output,b,input_name),input_name

protected=[CHAR+'/Skeletons/SKEL_V2_CartoonGameMan']
protected += [CHAR+'/Animations/A_V2_'+c for c in ('Idle_Young','Idle_Mature','Idle_Elder','PlayDomino','Shuffle')]
protected += [CHAR+'/Materials/M_V2_Identity_'+c for c in ('Upper','Lower')]
before={p:sha(physical(p)) for p in protected}
skeleton=unreal.load_asset(protected[0]);assert skeleton

task=unreal.AssetImportTask();task.filename=str(SOURCE/'T_V3D_SkinMicroNormal.png')
task.destination_path=DETAIL;task.destination_name='T_V3D_SkinMicroNormal'
task.automated=True;task.replace_existing=True;task.save=True
backup(DETAIL+'/T_V3D_SkinMicroNormal')
TOOLS.import_asset_tasks([task])
tex=unreal.load_asset(DETAIL+'/T_V3D_SkinMicroNormal');assert tex
tex.set_editor_property('srgb',False)
tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP)
tex.set_editor_property('max_texture_size',256);save(tex)

for kind in ('Young','Mature','Elder'):
    matpath='/Game/Art/V2/FinalP0Closure2/Characters/Materials/M_P0_'+kind+'_Skin'
    backup(matpath);mat=unreal.load_asset(matpath);assert mat
    old=API.get_material_property_input_node(mat,unreal.MaterialProperty.MP_NORMAL)
    old_output=API.get_material_property_input_node_output_name(mat,unreal.MaterialProperty.MP_NORMAL)
    final=node(mat,unreal.MaterialExpressionLinearInterpolate,'NeckSafeDetail')
    # Keep the original normal input on repeats, avoiding a graph feedback loop.
    if old!=final:
        uv=node(mat,unreal.MaterialExpressionTextureCoordinate,'DetailUV',coordinate_index=1,u_tiling=16.,v_tiling=16.)
        sample=node(mat,unreal.MaterialExpressionTextureSample,'PoreSample',texture=tex,sampler_type=unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        link(uv,'',sample,'')
        strength=node(mat,unreal.MaterialExpressionConstant3Vector,'DetailStrength',constant=unreal.LinearColor(.18,.18,0,1))
        detail=node(mat,unreal.MaterialExpressionMultiply,'DetailXY');link(sample,'RGB',detail,'A');link(strength,'',detail,'B')
        add=node(mat,unreal.MaterialExpressionAdd,'NormalAdd');link(old,old_output,add,'A');link(detail,'',add,'B')
        norm=node(mat,unreal.MaterialExpressionNormalize,'NormalNormalize');link(add,'',norm,'')
        neutral=node(mat,unreal.MaterialExpressionConstant3Vector,'NeutralNormal',constant=unreal.LinearColor(0,0,1,1))
        vc=node(mat,unreal.MaterialExpressionVertexColor,'NeckMask')
        link(norm,'',final,'A');link(neutral,'',final,'B');link(vc,'A',final,'Alpha')
    assert API.connect_material_property(final,'',unreal.MaterialProperty.MP_NORMAL)
    API.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    API.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS)
    API.recompile_material(mat);save(mat)
    hairpath='/Game/Art/V2/FinalP0Closure2/Characters/Materials/M_P0_'+kind+'_Hair'
    backup(hairpath);hair=unreal.load_asset(hairpath);assert hair
    API.set_material_usage(hair,unreal.MaterialUsage.MATUSAGE_MORPH_TARGETS)
    API.recompile_material(hair);save(hair)

    path=CHAR+'/Meshes/SK_V2_Seated_'+kind;backup(path)
    original=unreal.load_asset(path);assert original
    mapping={str(s.get_editor_property('material_slot_name')):s.get_editor_property('material_interface') for s in original.get_editor_property('materials')}
    # The same material slots, mesh origin and skeleton keep all seated clips
    # and existing runtime identity selection intact.
    options=unreal.FbxImportUI();options.automated_import_should_detect_type=False
    options.mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH
    options.import_as_skeletal=True;options.import_mesh=True
    options.import_materials=False;options.import_textures=False;options.import_animations=False
    options.create_physics_asset=False;options.skeleton=skeleton
    data=unreal.FbxSkeletalMeshImportData()
    data.set_editor_property('import_uniform_scale',1.)
    data.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
    data.set_editor_property('vertex_color_import_option',unreal.VertexColorImportOption.REPLACE)
    data.set_editor_property('import_morph_targets',True)
    data.set_editor_property('update_skeleton_reference_pose',False)
    data.set_editor_property('use_t0_as_ref_pose',False)
    options.skeletal_mesh_import_data=data
    task=unreal.AssetImportTask();task.filename=str(SOURCE/f'SK_V2_Seated_{kind}.fbx')
    task.destination_path=CHAR+'/Meshes';task.destination_name='SK_V2_Seated_'+kind
    task.automated=True;task.replace_existing=True;task.save=True;task.options=options
    TOOLS.import_asset_tasks([task]);mesh=unreal.load_asset(path);assert mesh
    assert mesh.get_editor_property('skeleton')==skeleton
    mesh.set_editor_property('lod_settings',None)
    if SKEL.get_lod_count(mesh)<2:assert SKEL.regenerate_lod(mesh,2,True,True)
    assert SKEL.import_lod(mesh,1,str(SOURCE/f'SK_V2_Seated_{kind}_LOD1.fbx'))==1
    slots=list(mesh.get_editor_property('materials'))
    assert len(slots)==5 and set(str(s.get_editor_property('material_slot_name')) for s in slots)==set(mapping)
    for slot in slots:slot.set_editor_property('material_interface',mapping[str(slot.get_editor_property('material_slot_name'))])
    mesh.set_editor_property('materials',slots);save(mesh)
    names=[str(n) for n in mesh.get_all_morph_target_names()]
    assert set(('V3D_Think','V3D_Joy','V3D_Disappointed')).issubset(names),names
    report['variants'].append({'kind':kind,'morphs':names,'lod_vertices':[SKEL.get_num_verts(mesh,i) for i in range(SKEL.get_lod_count(mesh))],
        'slots':list(mapping),'skeleton':skeleton.get_path_name()})

after={p:sha(physical(p)) for p in protected}
assert before==after,'Import changed a protected animation/skeleton/clothing package'
report['protected_packages_unchanged']=True;report['protected_sha256']=after
(OUT/'character-import.json').write_text(json.dumps(report,indent=2))
unreal.log('VISUAL3D_SPRINT2_IMPORT_PASS '+json.dumps(report))
