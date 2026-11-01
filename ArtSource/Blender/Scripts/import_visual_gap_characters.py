"""Idempotent full-Editor import of safe V2 identities onto the existing CC rig.

Run in a full Unreal Editor Python bridge, never a Slate-free commandlet.
Only new character assets are written; original Detailed and Fab assets stay.
"""
import unreal,json
from pathlib import Path
ROOT=Path(unreal.Paths.project_dir());SOURCE=ROOT/'ArtSource/Blender/Exports/Characters/VisualGapClosure'
OUT=ROOT/'Saved/Validation/VisualGapClosure';OUT.mkdir(parents=True,exist_ok=True)
CHAR='/Game/Art/V2/Characters/MainOpponents'
api=unreal.MaterialEditingLibrary;tools=unreal.AssetToolsHelpers.get_asset_tools()
report={'assets':[],'variants':[]};expressions={}
def texture(name,normal=False):
    task=unreal.AssetImportTask();task.filename=str(SOURCE/(name+'.png'));task.destination_path=CHAR+'/Textures'
    task.destination_name=name;task.automated=True;task.replace_existing=True;task.save=True
    tools.import_asset_tasks([task]);obj=unreal.load_asset(CHAR+'/Textures/'+name)
    if not obj:raise RuntimeError('Missing texture '+name)
    obj.set_editor_property('max_texture_size',1024);obj.set_editor_property('never_stream',False)
    obj.set_editor_property('srgb',not normal)
    if normal:obj.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP)
    unreal.EditorAssetLibrary.save_loaded_asset(obj);report['assets'].append(obj.get_path_name());return obj
def material(name):
    obj=unreal.load_asset(CHAR+'/Materials/'+name) or tools.create_asset(name,CHAR+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    expressions[obj.get_path_name()]=list(api.get_material_expressions(obj));return obj
def node(mat,kind,**properties):
    existing=expressions[mat.get_path_name()]
    obj=next((e for e in existing if isinstance(e,kind)),None)
    if obj is None:obj=api.create_material_expression(mat,kind)
    else:existing.remove(obj)
    for key,value in properties.items():obj.set_editor_property(key,value)
    return obj
def connect(a,out,b,input):
    if not api.connect_material_expressions(a,out,b,input):raise RuntimeError('Material input '+input)
def prop(a,out,mat,field):
    if not api.connect_material_property(a,out,field):raise RuntimeError('Material property '+str(field))
def constant(mat,value):return node(mat,unreal.MaterialExpressionConstant,r=value)
def color(mat):return node(mat,unreal.MaterialExpressionVectorParameter,parameter_name='Color',default_value=unreal.LinearColor(1,1,1,1))
def sample(mat,tex,uvindex=0,tiling=1,normal=False):
    uv=node(mat,unreal.MaterialExpressionTextureCoordinate,coordinate_index=uvindex,u_tiling=tiling,v_tiling=tiling)
    s=node(mat,unreal.MaterialExpressionTextureSample,texture=tex)
    # Reused expression order can change after saving. Always reset the sampler
    # when switching an expression between a diffuse and a normal texture.
    s.set_editor_property('sampler_type',unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if tex.get_editor_property('srgb') else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    connect(uv,'',s,'');return s
def save(mat):
    mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_OPAQUE)
    api.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    api.recompile_material(mat);unreal.EditorAssetLibrary.save_loaded_asset(mat);report['assets'].append(mat.get_path_name())
normal=texture('T_V2_OpponentNormalAtlas',True)
skins={kind:texture('T_V2_'+kind+'_Skin') for kind in ('Elder','Mature','Young')}
weave=unreal.load_asset('/Game/Art/V2/Materials/Textures/T_V2_FeltWeave')
eyes=unreal.load_asset(CHAR+'/Textures/T_V2_OpponentEyes')
if not weave or not eyes:raise RuntimeError('Existing approved weave/eye textures required')
shared={}
for name,rough,tex,tiling in (('Upper',.85,weave,20),('Lower',.88,weave,18),('Hair',.86,weave,14),('Eyes',.4,eyes,1)):
    mat=material('M_V2_Identity_'+name)
    tint=color(mat);vc=node(mat,unreal.MaterialExpressionVertexColor)
    mult=node(mat,unreal.MaterialExpressionMultiply);connect(tint,'RGB',mult,'A');connect(vc,'',mult,'B')
    detail=sample(mat,tex,0,tiling)
    if name=='Eyes':
        product=node(mat,unreal.MaterialExpressionMultiply);connect(mult,'',product,'A');connect(detail,'RGB',product,'B')
    else:
        # A small scalar weave preserves the authored color and avoids shiny
        # plastic clothes; only one tiny existing texture sample is needed.
        scale=node(mat,unreal.MaterialExpressionMultiply);connect(detail,'R',scale,'A');connect(constant(mat,.22),'',scale,'B')
        base=node(mat,unreal.MaterialExpressionAdd);connect(scale,'',base,'A');connect(constant(mat,.78),'',base,'B')
        product=node(mat,unreal.MaterialExpressionMultiply);connect(mult,'',product,'A');connect(base,'',product,'B')
    prop(product,'',mat,unreal.MaterialProperty.MP_BASE_COLOR)
    prop(constant(mat,rough),'',mat,unreal.MaterialProperty.MP_ROUGHNESS)
    prop(constant(mat,.2 if name=='Eyes' else .14),'',mat,unreal.MaterialProperty.MP_SPECULAR)
    save(mat);shared['M_Stage5_'+name]=mat
skin_mats={}
for kind,tex in skins.items():
    mat=material('M_V2_Identity_'+kind+'_Skin');diffuse=sample(mat,tex,1)
    product=node(mat,unreal.MaterialExpressionMultiply);connect(color(mat),'RGB',product,'A');connect(diffuse,'RGB',product,'B')
    prop(product,'',mat,unreal.MaterialProperty.MP_BASE_COLOR)
    normal_sample=sample(mat,normal,1,normal=True)
    flat=node(mat,unreal.MaterialExpressionConstant3Vector,constant=unreal.LinearColor(0,0,1,1))
    soft=node(mat,unreal.MaterialExpressionLinearInterpolate);connect(flat,'',soft,'A');connect(normal_sample,'RGB',soft,'B');connect(constant(mat,.25),'',soft,'Alpha')
    prop(soft,'',mat,unreal.MaterialProperty.MP_NORMAL)
    prop(constant(mat,.72),'',mat,unreal.MaterialProperty.MP_ROUGHNESS)
    prop(constant(mat,.19),'',mat,unreal.MaterialProperty.MP_SPECULAR)
    save(mat);skin_mats[kind]=mat
skeleton=unreal.load_asset(CHAR+'/Skeletons/SKEL_V2_CartoonGameMan')
if not skeleton:raise RuntimeError('Existing skeleton required')
skeletal=unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
lod=unreal.load_asset(CHAR+'/Meshes/LOD_V2_Identity')
if not lod:
    factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.SkeletalMeshLODSettings)
    lod=tools.create_asset('LOD_V2_Identity',CHAR+'/Meshes',unreal.SkeletalMeshLODSettings,factory)
base=unreal.SkeletalMeshLODGroupSettings();base.set_editor_property('screen_size',unreal.PerPlatformFloat(default=1))
reduce=base.get_editor_property('reduction_settings');reduce.set_editor_property('num_of_triangles_percentage',1.0)
reduce.set_editor_property('num_of_vert_percentage',1.0);base.set_editor_property('reduction_settings',reduce)
second=unreal.SkeletalMeshLODGroupSettings();second.set_editor_property('screen_size',unreal.PerPlatformFloat(default=.45))
reduce=second.get_editor_property('reduction_settings');reduce.set_editor_property('num_of_triangles_percentage',.42)
reduce.set_editor_property('num_of_vert_percentage',.42);second.set_editor_property('reduction_settings',reduce)
lod.set_editor_property('lod_groups',[base,second]);unreal.EditorAssetLibrary.save_loaded_asset(lod);report['assets'].append(lod.get_path_name())
for kind in ('Elder','Mature','Young'):
    task=unreal.AssetImportTask();task.filename=str(SOURCE/f'SK_V2_Seated_{kind}.fbx')
    task.destination_path=CHAR+'/Meshes';task.destination_name='SK_V2_Seated_'+kind;task.automated=True;task.save=True;task.replace_existing=True
    options=unreal.FbxImportUI();options.automated_import_should_detect_type=False
    options.mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH;options.import_as_skeletal=True
    options.import_mesh=True;options.import_materials=False;options.import_textures=False;options.import_animations=False
    options.create_physics_asset=False;options.skeleton=skeleton
    options.skeletal_mesh_import_data=unreal.FbxSkeletalMeshImportData()
    options.skeletal_mesh_import_data.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
    options.skeletal_mesh_import_data.set_editor_property('vertex_color_import_option',unreal.VertexColorImportOption.REPLACE)
    task.options=options;tools.import_asset_tasks([task]);mesh=unreal.load_asset(CHAR+'/Meshes/'+task.destination_name)
    if not mesh or mesh.get_editor_property('skeleton')!=skeleton:raise RuntimeError('Variant skeleton compatibility '+kind)
    slots=list(mesh.get_editor_property('materials'));mats={**shared,'M_Stage5_Skin':skin_mats[kind]}
    for slot in slots:
        key=str(slot.get_editor_property('material_slot_name'))
        if key not in mats:raise RuntimeError('Unexpected variant slot '+key)
        slot.set_editor_property('material_interface',mats[key])
    if len(slots)!=5:raise RuntimeError('Five opaque slots required')
    mesh.set_editor_property('materials',slots);mesh.set_editor_property('lod_settings',lod)
    if not skeletal.regenerate_lod(mesh,2,True,True):raise RuntimeError('Identity LOD generation '+kind)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh);report['assets'].append(mesh.get_path_name())
    options=unreal.FbxImportUI();options.automated_import_should_detect_type=False
    options.mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION;options.import_mesh=False;options.import_animations=True
    options.import_materials=False;options.import_textures=False;options.skeleton=skeleton
    options.anim_sequence_import_data.set_editor_property('animation_length',unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    task=unreal.AssetImportTask();task.filename=str(SOURCE/f'A_V2_Idle_{kind}.fbx');task.destination_path=CHAR+'/Animations'
    task.destination_name='A_V2_Idle_'+kind;task.automated=True;task.save=True;task.replace_existing=True;task.options=options
    tools.import_asset_tasks([task]);anim=unreal.load_asset(CHAR+'/Animations/'+task.destination_name)
    if not anim or anim.get_editor_property('skeleton')!=skeleton:raise RuntimeError('Identity idle compatibility '+kind)
    unreal.EditorAssetLibrary.save_loaded_asset(anim);report['assets'].append(anim.get_path_name())
    report['variants'].append({'identity':kind,'mesh':mesh.get_path_name(),'idle':anim.get_path_name(),
        'lod_count':skeletal.get_lod_count(mesh),'lod_vertices':[skeletal.get_num_verts(mesh,i) for i in range(skeletal.get_lod_count(mesh))],
        'slots':[str(s.get_editor_property('material_slot_name')) for s in slots],'lod1_ratio':.42,'lod1_screen_size':.45})
(OUT/'character_import_assets.json').write_text(json.dumps(report,indent=2))
unreal.log('VISUAL_GAP_CHARACTER_IMPORT_PASS '+json.dumps(report))
