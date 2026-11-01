"""Editor-only asset changes for MASTER 10.0. No game services or map saves."""
import unreal, json, shutil, importlib.util, math, re
from pathlib import Path
root=Path(unreal.Paths.project_dir()).resolve(); evidence=root/'Saved/Master10_0';evidence.mkdir(parents=True,exist_ok=True)
backup=evidence/'AssetBaseline';backup.mkdir(exist_ok=True)
api=unreal.MaterialEditingLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools();folder='/Game/Art/V2/Master10'
def protect(path):
    source=root/('Content/'+path.removeprefix('/Game/')+'.uasset');dest=backup/source.name
    if not dest.exists():shutil.copy2(source,dest)
def node(m,kind):return api.create_material_expression(m,kind)
def scalar(m,name,value,prop):
    n=node(m,unreal.MaterialExpressionScalarParameter);n.set_editor_property('parameter_name',name);n.set_editor_property('default_value',value)
    api.connect_material_property(n,'',prop);return n
def color(m,value,prop):
    n=node(m,unreal.MaterialExpressionConstant3Vector);n.set_editor_property('constant',unreal.LinearColor(*value,1));api.connect_material_property(n,'',prop)
def material(name):
    m=unreal.load_asset(folder+'/Materials/'+name)
    if not m:m=tools.create_asset(name,folder+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    api.delete_all_material_expressions(m);return m
grainTask=unreal.AssetImportTask();grainTask.filename=str(root/'ArtSource/Blender/Exports/Master10/T_M100_SugarGrain.tga');grainTask.destination_path=folder+'/Textures';grainTask.automated=True;grainTask.save=True;grainTask.replace_existing=True
tools.import_asset_tasks([grainTask]);grain=unreal.load_asset(folder+'/Textures/T_M100_SugarGrain');assert grain
m=material('M_M100_CrystallineSugar')
m.set_editor_property('shading_model',unreal.MaterialShadingModel.MSM_SUBSURFACE)
tex=node(m,unreal.MaterialExpressionTextureSample);tex.set_editor_property('texture',grain)
uv=node(m,unreal.MaterialExpressionTextureCoordinate);uv.set_editor_property('u_tiling',4.0);uv.set_editor_property('v_tiling',4.0);api.connect_material_expressions(uv,'',tex,'Coordinates')
api.connect_material_property(tex,'RGB',unreal.MaterialProperty.MP_BASE_COLOR)
soft=node(m,unreal.MaterialExpressionMultiply);soft.set_editor_property('const_b',.025);api.connect_material_expressions(tex,'RGB',soft,'A');api.connect_material_property(soft,'',unreal.MaterialProperty.MP_EMISSIVE_COLOR)
scalar(m,'Roughness',.94,unreal.MaterialProperty.MP_ROUGHNESS);scalar(m,'Specular',.12,unreal.MaterialProperty.MP_SPECULAR)
scalar(m,'SubsurfaceOpacity',.92,unreal.MaterialProperty.MP_OPACITY);color(m,(.96,.94,.89),unreal.MaterialProperty.MP_SUBSURFACE_COLOR)
api.recompile_material(m);unreal.EditorAssetLibrary.save_loaded_asset(m)
brass=material('M_M100_WarmSpunBrass');color(brass,(.56,.32,.12),unreal.MaterialProperty.MP_BASE_COLOR)
scalar(brass,'Roughness',.29,unreal.MaterialProperty.MP_ROUGHNESS);scalar(brass,'Metallic',.78,unreal.MaterialProperty.MP_METALLIC)
api.recompile_material(brass);unreal.EditorAssetLibrary.save_loaded_asset(brass)
t=unreal.AssetImportTask();t.filename=str(root/'ArtSource/Blender/Exports/Master10/SM_M100_SugarDish.fbx');t.destination_path=folder+'/Meshes';t.destination_name='SM_M100_SugarDish';t.automated=True;t.save=True;t.replace_existing=True
ui=unreal.FbxImportUI();ui.import_materials=False;ui.import_textures=False;ui.import_as_skeletal=False;ui.static_mesh_import_data.combine_meshes=True;ui.static_mesh_import_data.auto_generate_collision=False
ui.static_mesh_import_data.normal_import_method=unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS;t.options=ui
tools.import_asset_tasks([t]);mesh=unreal.load_asset(folder+'/Meshes/SM_M100_SugarDish');assert mesh
for i,slot in enumerate(mesh.get_editor_property('static_materials')):
    name=str(slot.material_slot_name);assert 'M100_Brass' in name or 'M100_Sugar' in name,name;mesh.set_material(i,brass if 'Brass' in name else m)
sub=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem);sub.remove_collisions(mesh)
build=sub.get_lod_build_settings(mesh,0);build.set_editor_property('recompute_normals',False);build.set_editor_property('recompute_tangents',False);sub.set_lod_build_settings(mesh,0,build)
unreal.EditorAssetLibrary.save_loaded_asset(mesh)
audit={'sugar_mesh':mesh.get_path_name(),'sugar_triangles':mesh.get_num_triangles(0),'sugar_roughness':.94,'brass_roughness':.29,'skin':[],'fingers':[]}
for kind in ('Young','Mature','Elder'):
    path='/Game/Art/V2/FinalP0Closure2/Characters/Materials/M_P0_'+kind+'_Skin';protect(path);skin=unreal.load_asset(path);assert skin
    for name,value,prop in [('Roughness',.86,unreal.MaterialProperty.MP_ROUGHNESS),('Specular',.14,unreal.MaterialProperty.MP_SPECULAR)]:
        n=next((n for n in api.get_material_expressions(skin) if isinstance(n,unreal.MaterialExpressionScalarParameter) and str(n.get_editor_property('parameter_name'))==name),None)
        if n:n.set_editor_property('default_value',value);api.connect_material_property(n,'',prop)
        else:scalar(skin,name,value,prop)
    api.recompile_material(skin);unreal.EditorAssetLibrary.save_loaded_asset(skin);audit['skin'].append({'asset':path,'roughness':.86,'specular':.14,'albedo_normal_uv_preserved':True})
# Preserve all existing gaze, breathing, arm, wrist, translation and scale keys.
spec=importlib.util.spec_from_file_location('master100_anim_helpers',root/'ArtSource/Blender/Scripts/apply_natural_face_idle.py');h=importlib.util.module_from_spec(spec);spec.loader.exec_module(h)
for kind in ('Young','Mature','Elder'):
    path='/Game/Art/V2/Characters/MainOpponents/Animations/A_V2_Idle_'+kind;protect(path)
    anim=unreal.load_asset(path);model,controller=h.model_controller(anim)
    targets=[str(n) for n in model.get_bone_track_names() if re.match(r'(?i)^CC_Base_[LR]_(Index|Mid|Ring|Pinky|Thumb)[123]$',str(n))]
    assert len(targets)>=24,(kind,targets)
    baseFile=backup/(kind+'_finger_tracks.json')
    if baseFile.exists():original=json.loads(baseFile.read_text())
    else:
        original={bone:{'pos':[],'rot':[],'scale':[]} for bone in targets};opts=unreal.AnimPoseEvaluationOptions();opts.set_editor_property('evaluation_type',unreal.AnimDataEvalType.SOURCE);opts.set_editor_property('should_retarget',False)
        for frame in range(model.get_number_of_keys()):
            pose=unreal.AnimPoseExtensions.get_anim_pose_at_frame(anim,frame,opts)
            for bone in targets:
                transform=unreal.AnimPoseExtensions.get_bone_pose(pose,bone,unreal.AnimPoseSpaces.LOCAL)
                original[bone]['pos'].append(h.xyz(transform.translation));original[bone]['rot'].append(h.xyzw(transform.rotation));original[bone]['scale'].append(h.xyz(transform.scale3d))
        baseFile.write_text(json.dumps(original))
    controller.open_bracket('MASTER10 relaxed finger curl only',False)
    try:
        for bone,data in original.items():
            finger=re.search(r'(Index|Mid|Ring|Pinky|Thumb)([123])$',bone,re.I);name=finger.group(1).lower();joint=int(finger.group(2))
            # Small unequal flexion releases the ruler-straight silhouette, while
            # wrist/forearm placement and every locomotion/action clip stay intact.
            degrees={'index':4,'mid':6,'ring':8,'pinky':10,'thumb':3}[name]*(1 if joint==1 else .5)
            rotations=[];count=len(data['rot'])
            for i,q in enumerate(data['rot']):
                flex=degrees+.5*math.sin(math.tau*i/max(1,count-1))
                rotations.append(h.mul(q,h.axis_angle((1,0,0),flex)))
            h.set_track(controller,bone,{**data,'rot':rotations})
    finally:controller.close_bracket(False)
    unreal.EditorAssetLibrary.save_loaded_asset(anim,only_if_is_dirty=False)
    audit['fingers'].append({'asset':path,'changed_tracks':len(targets),'max_added_degrees':10.5,'translation_scale_unchanged':True,'source_key_count':model.get_number_of_keys()})
(evidence/'asset_changes.json').write_text(json.dumps(audit,indent=2))
unreal.log('MASTER100_ASSET_PASS')
unreal.SystemLibrary.quit_editor()
