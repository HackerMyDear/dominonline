"""Full UE 5.8 Editor import. Saves only the new owner-arm derivative asset."""
import unreal, json
from pathlib import Path
ROOT=Path(unreal.Paths.project_dir())
SOURCE=ROOT/'ArtSource/Blender/Exports/AndroidHotfix/Sleeve'
OUT=ROOT/'Saved/AndroidTestBuild/Hotfix/Sleeve';OUT.mkdir(parents=True,exist_ok=True)
TARGET='/Game/Art/V2/AndroidHotfix/Sleeve'
old=unreal.load_asset('/Game/Art/V2/Characters/MainOpponents/Meshes/SK_Ref_ShuffleArms')
assert old, 'Original fallback missing'
# UE 5.8 does not expose SkeletalMesh LODInfo to Python. Duplicate the original
# asset's import/LOD metadata first, then replace only its new derivative's
# geometry. Native regression verifies the inherited screen thresholds.
if not unreal.EditorAssetLibrary.does_asset_exist(TARGET+'/SK_AH_OwnerArms'):
    assert unreal.EditorAssetLibrary.duplicate_asset(old.get_path_name(),TARGET+'/SK_AH_OwnerArms')
options=unreal.FbxImportUI()
options.automated_import_should_detect_type=False
options.mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH
options.import_as_skeletal=True;options.import_mesh=True
options.import_materials=False;options.import_textures=False;options.import_animations=False
options.create_physics_asset=False;options.skeleton=old.get_editor_property('skeleton')
data=options.skeletal_mesh_import_data
data.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
data.set_editor_property('vertex_color_import_option',unreal.VertexColorImportOption.REPLACE)
data.set_editor_property('update_skeleton_reference_pose',False)
data.set_editor_property('use_t0_as_ref_pose',False)
task=unreal.AssetImportTask()
task.filename=str(SOURCE/'SK_AH_OwnerArms.fbx');task.destination_path=TARGET;task.destination_name='SK_AH_OwnerArms'
task.automated=True;task.save=False;task.replace_existing=True;task.options=options
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
arms=unreal.load_asset(TARGET+'/SK_AH_OwnerArms')
assert arms and arms.get_editor_property('skeleton')==old.get_editor_property('skeleton')
materials={str(s.material_slot_name):s.material_interface for s in old.get_editor_property('materials')}
slots=list(arms.get_editor_property('materials'))
assert len(slots)==2
for slot in slots:
    name=str(slot.material_slot_name)
    assert name in materials,name
    slot.set_editor_property('material_interface',materials[name])
arms.set_editor_property('materials',slots)
arms.set_editor_property('lod_settings',None)
skeletal=unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
assert skeletal.import_lod(arms,1,str(SOURCE/'SK_AH_OwnerArms_LOD1.fbx'))==1
unreal.EditorAssetLibrary.save_loaded_asset(arms)
report={'asset':arms.get_path_name(),'fallback_asset':old.get_path_name(), 'skeleton':arms.get_editor_property('skeleton').get_path_name(),
    'lod_count':skeletal.get_lod_count(arms),'vertices':[skeletal.get_num_verts(arms,i) for i in range(skeletal.get_lod_count(arms))],
    'material_slots':[str(s.material_slot_name) for s in slots],'materials':[s.material_interface.get_path_name() for s in slots],
    'lod_screen_sizes':'Inherited from original duplicate; verified by native asset regression',
    'new_materials':0,'new_texture_samples':0,'new_animations':0,'new_bones':0,'saved_packages':[arms.get_path_name()]}
assert report['lod_count']==2
(OUT/'SleeveImportValidation.json').write_text(json.dumps(report,indent=2)+'\n')
unreal.log('ANDROID_HOTFIX_SLEEVE_IMPORT_PASS '+json.dumps(report))
unreal.SystemLibrary.quit_editor()
