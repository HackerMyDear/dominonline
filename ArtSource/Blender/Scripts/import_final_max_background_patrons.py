"""Full-Editor import of the isolated sixteen-bone café assets only.

No main-opponent, Fab, map, material-parent or prior-animation asset is written.
The root coordinator runs this after compiling the new native presentation.
"""
import json
from pathlib import Path
import unreal

ROOT=Path(unreal.Paths.project_dir())
SOURCE=ROOT/'ArtSource/Blender/Exports/FinalMaxVisual/Background'
DEST='/Game/Art/V2/FinalMaxVisual/Background'
CHAR='/Game/Art/V2/Characters/MainOpponents/Materials'
tools=unreal.AssetToolsHelpers.get_asset_tools()
skeletal=unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
api=unreal.MaterialEditingLibrary
report={'assets':[],'meshes':[],'animations':[],'bone_count':16,'physics_assets':0,'grooms':0}
skeleton=unreal.load_asset(DEST+'/Skeletons/SKEL_FMV_CafePatron')
lod=unreal.load_asset(DEST+'/Meshes/LOD_FMV_CafePatron')
if not lod:
    factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.SkeletalMeshLODSettings)
    lod=tools.create_asset('LOD_FMV_CafePatron',DEST+'/Meshes',unreal.SkeletalMeshLODSettings,factory)
base=unreal.SkeletalMeshLODGroupSettings();base.set_editor_property('screen_size',unreal.PerPlatformFloat(1.0))
reduce=base.get_editor_property('reduction_settings');reduce.set_editor_property('num_of_triangles_percentage',1.0)
reduce.set_editor_property('num_of_vert_percentage',1.0);base.set_editor_property('reduction_settings',reduce)
second=unreal.SkeletalMeshLODGroupSettings();second.set_editor_property('screen_size',unreal.PerPlatformFloat(.30))
reduce=second.get_editor_property('reduction_settings');reduce.set_editor_property('num_of_triangles_percentage',.45)
reduce.set_editor_property('num_of_vert_percentage',.45);second.set_editor_property('reduction_settings',reduce)
lod.set_editor_property('lod_groups',[base,second]);unreal.EditorAssetLibrary.save_loaded_asset(lod)
report['assets'].append(lod.get_path_name())

for kind in ('Mature','Young','Elder'):
    name='SK_FMV_CafePatron_'+kind
    options=unreal.FbxImportUI();options.automated_import_should_detect_type=False
    options.mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH
    options.import_as_skeletal,options.import_mesh=True,True
    options.import_materials,options.import_textures,options.import_animations=False,False,False
    options.create_physics_asset=False
    if skeleton:options.skeleton=skeleton
    data=options.skeletal_mesh_import_data
    data.import_uniform_scale=1.0
    data.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
    data.set_editor_property('vertex_color_import_option',unreal.VertexColorImportOption.REPLACE)
    task=unreal.AssetImportTask();task.filename=str(SOURCE/(name+'.fbx'));task.destination_path=DEST+'/Meshes';task.destination_name=name
    task.automated,task.save,task.replace_existing=True,True,True;task.options=options;tools.import_asset_tasks([task])
    mesh=unreal.load_asset(DEST+'/Meshes/'+name)
    assert mesh,task.imported_object_paths
    if not skeleton:
        imported=mesh.get_editor_property('skeleton');old=imported.get_path_name().split('.')[0]
        assert unreal.EditorAssetLibrary.rename_asset(old,DEST+'/Skeletons/SKEL_FMV_CafePatron'),old
        skeleton=unreal.load_asset(DEST+'/Skeletons/SKEL_FMV_CafePatron')
    assert mesh.get_editor_property('skeleton')==skeleton
    slots=list(mesh.get_editor_property('materials'))
    assert len(slots)==5
    for slot in slots:
        key=str(slot.get_editor_property('material_slot_name')).replace('M_Stage5_','')
        parent=unreal.load_asset(CHAR+'/M_V2_Identity_'+(kind+'_Skin' if key=='Skin' else key))
        assert parent,key
        mi_name='MI_FMV_CafePatron_'+kind+'_'+key
        mi=unreal.load_asset(DEST+'/Materials/'+mi_name)
        if not mi:mi=tools.create_asset(mi_name,DEST+'/Materials',unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew())
        api.set_material_instance_parent(mi,parent)
        color=(.32,.22,.15) if key=='Upper' and kind=='Mature' else (.15,.25,.28) if key=='Upper' and kind=='Young' else (.32,.36,.27) if key=='Upper' else \
              (.04,.048,.045) if key=='Lower' else (.75,.73,.66) if key=='Hair' and kind=='Elder' else (.04,.03,.024) if key=='Hair' else (.91,.91,.88)
        api.set_material_instance_vector_parameter_value(mi,'Color',unreal.LinearColor(*color,1))
        api.update_material_instance(mi);unreal.EditorAssetLibrary.save_loaded_asset(mi)
        slot.set_editor_property('material_interface',mi);report['assets'].append(mi.get_path_name())
    mesh.set_editor_property('materials',slots);mesh.set_editor_property('lod_settings',lod)
    assert skeletal.regenerate_lod(mesh,2,True,True),name
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    report['assets'].append(mesh.get_path_name())
    report['meshes'].append({'name':name,'lod_count':skeletal.get_lod_count(mesh),
        'lod_vertices':[skeletal.get_num_verts(mesh,i) for i in range(skeletal.get_lod_count(mesh))],
        'bounds_cm':[mesh.get_bounds().box_extent.x*2,mesh.get_bounds().box_extent.y*2,mesh.get_bounds().box_extent.z*2],
        'slots':[str(slot.get_editor_property('material_slot_name')) for slot in slots]})

for clip in ('Breath','Look','Conversation','TeaReach','DominoTouch'):
    name='A_FMV_Cafe_'+clip
    options=unreal.FbxImportUI();options.automated_import_should_detect_type=False
    options.mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION
    options.import_mesh=False;options.import_animations=True;options.import_materials=False;options.import_textures=False;options.skeleton=skeleton
    options.anim_sequence_import_data.set_editor_property('animation_length',unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    task=unreal.AssetImportTask();task.filename=str(SOURCE/(name+'.fbx'));task.destination_path=DEST+'/Animations';task.destination_name=name
    task.automated,task.save,task.replace_existing=True,True,True;task.options=options;tools.import_asset_tasks([task])
    anim=unreal.load_asset(DEST+'/Animations/'+name)
    assert anim and anim.get_editor_property('skeleton')==skeleton,name
    anim.set_editor_property('enable_root_motion',False)
    unreal.EditorAssetLibrary.save_loaded_asset(anim);report['assets'].append(anim.get_path_name());report['animations'].append(anim.get_path_name())
unreal.EditorAssetLibrary.save_loaded_asset(skeleton);report['assets'].append(skeleton.get_path_name())
output=ROOT/'Saved/Validation/FinalMaxVisual/Background';output.mkdir(parents=True,exist_ok=True)
(output/'import_assets.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')
unreal.log('FINAL_MAX_BACKGROUND_IMPORT_PASS '+json.dumps(report))
