"""Reproducible V2 presentation materials, tea mesh, detailed opponent and useful LOD1s."""
import unreal, json
from pathlib import Path
root=Path(unreal.Paths.project_dir())
out=root/'Saved/Validation/FinalProductPass'; out.mkdir(parents=True,exist_ok=True)
api=unreal.MaterialEditingLibrary
tools=unreal.AssetToolsHelpers.get_asset_tools()
materials='/Game/Art/V2/Materials'
character='/Game/Art/V2/Characters/MainOpponents'
report={'assets':[],'lods':[]}
material_nodes={}
surface=unreal.load_asset(materials+'/M_V2_Surface_Master')
api.set_material_usage(surface,unreal.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
api.recompile_material(surface)
unreal.EditorAssetLibrary.save_loaded_asset(surface)
report['assets'].append(surface.get_path_name())

def texture(name, source, folder=materials+'/Textures', limit=1024, srgb=False):
    task=unreal.AssetImportTask(); task.filename=str(source);task.destination_path=folder
    task.destination_name=name;task.automated=True;task.save=True;task.replace_existing=True
    tools.import_asset_tasks([task]); obj=unreal.load_asset(folder+'/'+name)
    if not obj:raise RuntimeError('Missing texture '+name)
    obj.set_editor_property('srgb',srgb);obj.set_editor_property('max_texture_size',limit)
    obj.set_editor_property('never_stream',False)
    unreal.EditorAssetLibrary.save_loaded_asset(obj)
    report['assets'].append(obj.get_path_name())
    return obj

def new_material(name, folder=materials):
    obj=unreal.load_asset(folder+'/'+name) or tools.create_asset(name,folder,unreal.Material,unreal.MaterialFactoryNew())
    # Python references can root expressions in UE 5.8; deletion then asserts.
    # Reuse the deterministic graph instead of destroying existing nodes.
    material_nodes[obj.get_path_name()] = list(api.get_material_expressions(obj))
    return obj

def node(mat, kind, **properties):
    entries=material_nodes[mat.get_path_name()]
    # Serialized expression order can change. Types and connections define the graph.
    obj=next((entry for entry in entries if isinstance(entry,kind)),None)
    if obj is not None:entries.remove(obj)
    else:obj=api.create_material_expression(mat,kind)
    for key,value in properties.items():obj.set_editor_property(key,value)
    return obj

def constant(mat,value):return node(mat,unreal.MaterialExpressionConstant,r=value)
def color(mat,rgb):return node(mat,unreal.MaterialExpressionVectorParameter,parameter_name='Color',default_value=unreal.LinearColor(*rgb,1))
def connect(a,output,b,input):
    if not api.connect_material_expressions(a,output,b,input):raise RuntimeError('Material connection failed '+input)
def prop(a,output,mat,field):
    if not api.connect_material_property(a,output,field):raise RuntimeError('Material property connection failed '+str(field))
def save_material(mat,skeletal=False):
    if skeletal:api.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    api.recompile_material(mat);unreal.EditorAssetLibrary.save_loaded_asset(mat)
    report['assets'].append(mat.get_path_name())

felt=texture('T_V2_HeroFeltDetail',root/'ArtSource/Blender/Textures/T_V2_HeroFeltDetail.png',limit=512)
mat=new_material('M_V2_HeroFelt')
world=node(mat,unreal.MaterialExpressionWorldPosition)
local=node(mat,unreal.MaterialExpressionTransformPosition,
    transform_source_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_WORLD,
    transform_type=unreal.MaterialPositionTransformSource.TRANSFORMPOSSOURCE_LOCAL)
connect(world,'',local,'')
xy=node(mat,unreal.MaterialExpressionComponentMask,r=True,g=True,b=False,a=False);connect(local,'',xy,'')
scale=node(mat,unreal.MaterialExpressionMultiply);connect(xy,'',scale,'A');connect(constant(mat,1/98),'',scale,'B')
offset=node(mat,unreal.MaterialExpressionAdd);connect(scale,'',offset,'A');connect(constant(mat,.5),'',offset,'B')
sample=node(mat,unreal.MaterialExpressionTextureSample,texture=felt);connect(offset,'',sample,'')
green=color(mat,(.012,.073,.040))
brass=node(mat,unreal.MaterialExpressionConstant3Vector,constant=unreal.LinearColor(.32,.205,.072,1))
pattern=node(mat,unreal.MaterialExpressionLinearInterpolate);connect(green,'RGB',pattern,'A');connect(brass,'',pattern,'B');connect(sample,'G',pattern,'Alpha')
weave=node(mat,unreal.MaterialExpressionMultiply);connect(pattern,'',weave,'A');connect(sample,'R',weave,'B')
prop(weave,'',mat,unreal.MaterialProperty.MP_BASE_COLOR)
prop(constant(mat,.91),'',mat,unreal.MaterialProperty.MP_ROUGHNESS)
prop(constant(mat,.14),'',mat,unreal.MaterialProperty.MP_SPECULAR)
save_material(mat)
instance=unreal.load_asset(materials+'/Instances/MI_V2_TableFelt')
api.set_material_instance_parent(instance,mat)
api.set_material_instance_vector_parameter_value(instance,'Color',unreal.LinearColor(.012,.073,.040,1))
api.update_material_instance(instance);unreal.EditorAssetLibrary.save_loaded_asset(instance)
report['assets'].append(instance.get_path_name())

for name,rgb,rough,spec in (
    ('MI_V2_TableWood',(.12,.047,.018),.48,.24),('MI_V2_ChairWood',(.075,.03,.014),.57,.20),
    ('MI_V2_ChairCushion',(.075,.029,.018),.85,.13),('MI_V2_DominoIvory',(.69,.61,.46),.64,.20),
    ('MI_V2_DominoSelected',(.78,.68,.49),.61,.20),('MI_V2_DominoGroove',(.004,.005,.004),.80,.12)):
    instance=unreal.load_asset(materials+'/Instances/'+name)
    api.set_material_instance_vector_parameter_value(instance,'Color',unreal.LinearColor(*rgb,1))
    api.set_material_instance_scalar_parameter_value(instance,'Roughness',rough)
    api.set_material_instance_scalar_parameter_value(instance,'Specular',spec)
    api.set_material_instance_scalar_parameter_value(instance,'DetailStrength',.65 if 'Wood' in name else 0)
    api.update_material_instance(instance);unreal.EditorAssetLibrary.save_loaded_asset(instance)
    report['assets'].append(instance.get_path_name())

tea_mats=[]
for name,rgb,rough,spec,metal in (
    ('M_V2_TeaBrass',(.30,.175,.047),.32,.35,.72),('M_V2_TeaGlass',(.18,.055,.009),.18,.60,0),
    ('M_V2_TeaLiquid',(.018,.004,.001),.22,.5,0)):
    m=new_material(name);prop(color(m,rgb),'RGB',m,unreal.MaterialProperty.MP_BASE_COLOR)
    for field,value in ((unreal.MaterialProperty.MP_ROUGHNESS,rough),(unreal.MaterialProperty.MP_SPECULAR,spec),(unreal.MaterialProperty.MP_METALLIC,metal)):
        prop(constant(m,value),'',m,field)
    save_material(m);tea_mats.append(m)
task=unreal.AssetImportTask();task.filename=str(root/'ArtSource/Blender/Exports/Props/SM_V2_ArmuduTea.fbx')
task.destination_path='/Game/Art/V2/Props';task.destination_name='SM_V2_ArmuduTea'
task.automated=True;task.save=True;task.replace_existing=True
options=unreal.FbxImportUI();options.import_as_skeletal=False;options.import_materials=False;options.import_textures=False
options.static_mesh_import_data=unreal.FbxStaticMeshImportData();options.static_mesh_import_data.combine_meshes=True
options.static_mesh_import_data.auto_generate_collision=False;task.options=options;tools.import_asset_tasks([task])
tea_mesh=unreal.load_asset('/Game/Art/V2/Props/SM_V2_ArmuduTea')
for i,m in enumerate(tea_mats):tea_mesh.set_material(i,m)
unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem).remove_collisions(tea_mesh)
unreal.EditorAssetLibrary.save_loaded_asset(tea_mesh);report['assets'].append(tea_mesh.get_path_name())

source=root/'ArtSource/Fab/Characters/CartoonGameMan/free_cartoon_game_man_character_rigged/textures'
skin=texture('T_V2_OpponentSkinAtlas',root/'ArtSource/Blender/Exports/Characters/Final/T_V2_OpponentSkinAtlas.png',character+'/Textures',1024,True)
eyes=texture('T_V2_OpponentEyes',source/'Std_Eye_L_Diffuse.png',character+'/Textures',256,True)
hair=texture('T_V2_OpponentHair',source/'Classic_Taper_Diffuse.jpeg',character+'/Textures',512,True)
detail=unreal.load_asset(materials+'/Textures/T_V2_FeltWeave')
char_mats={}
for slot,name,rgb,rough,tex,channel,tiling in (
    ('M_Stage5_Skin','M_V2_Detailed_Skin',(1,1,1),.68,skin,1,1),
    ('M_Stage5_Hair','M_V2_Detailed_Hair',(.45,.32,.22),.8,hair,0,1),
    ('M_Stage5_Eyes','M_V2_Detailed_Eyes',(1,1,1),.32,eyes,0,1),
    ('M_Stage5_Lower','M_V2_Detailed_Lower',(.03,.04,.05),.88,detail,0,18),
    ('M_Stage5_Upper','M_V2_Detailed_Upper',(.05,.12,.14),.84,detail,0,18)):
    m=new_material(name,character+'/Materials')
    uv=node(m,unreal.MaterialExpressionTextureCoordinate,coordinate_index=channel,u_tiling=tiling,v_tiling=tiling)
    s=node(m,unreal.MaterialExpressionTextureSample,texture=tex);connect(uv,'',s,'')
    mult=node(m,unreal.MaterialExpressionMultiply);connect(color(m,rgb),'RGB',mult,'A');connect(s,'RGB',mult,'B')
    prop(mult,'',m,unreal.MaterialProperty.MP_BASE_COLOR)
    prop(constant(m,rough),'',m,unreal.MaterialProperty.MP_ROUGHNESS)
    prop(constant(m,.16 if 'Skin' in slot else .24),'',m,unreal.MaterialProperty.MP_SPECULAR)
    save_material(m,True);char_mats[slot]=m
skeleton=unreal.load_asset(character+'/Skeletons/SKEL_V2_CartoonGameMan')
task=unreal.AssetImportTask();task.filename=str(root/'ArtSource/Blender/Exports/Characters/Final/SK_V2_Seated_Detailed.fbx')
task.destination_path=character+'/Meshes';task.destination_name='SK_V2_Seated_Detailed'
task.automated=True;task.save=True;task.replace_existing=True
options=unreal.FbxImportUI();options.import_as_skeletal=True;options.import_mesh=True;options.import_materials=False
options.import_textures=False;options.import_animations=False;options.create_physics_asset=False;options.skeleton=skeleton
options.skeletal_mesh_import_data=unreal.FbxSkeletalMeshImportData();task.options=options
tools.import_asset_tasks([task]);mesh=unreal.load_asset(character+'/Meshes/SK_V2_Seated_Detailed')
if not mesh or mesh.get_editor_property('skeleton') != skeleton:raise RuntimeError('Detailed mesh must use the existing skeleton')
slots=list(mesh.get_editor_property('materials'))
for slot in slots:
    key=str(slot.get_editor_property('material_slot_name'))
    if key not in char_mats:raise RuntimeError('Unexpected material slot '+key)
    slot.set_editor_property('material_interface',char_mats[key])
mesh.set_editor_property('materials',slots)
sub=unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
if sub.get_lod_count(mesh)<2:
    if not sub.regenerate_lod(mesh,2,False,False):raise RuntimeError('Skeletal LOD1 generation failed')
lod_settings=unreal.load_asset(character+'/Meshes/LOD_V2_Opponent')
if not lod_settings:
    factory=unreal.DataAssetFactory();factory.set_editor_property('data_asset_class',unreal.SkeletalMeshLODSettings)
    lod_settings=tools.create_asset('LOD_V2_Opponent',character+'/Meshes',unreal.SkeletalMeshLODSettings,factory)
base=unreal.SkeletalMeshLODGroupSettings();base.set_editor_property('screen_size',unreal.PerPlatformFloat(default=1))
base_reduction=base.get_editor_property('reduction_settings')
base_reduction.set_editor_property('num_of_triangles_percentage',1.0)
base_reduction.set_editor_property('num_of_vert_percentage',1.0)
base.set_editor_property('reduction_settings',base_reduction)
reduced=unreal.SkeletalMeshLODGroupSettings();reduced.set_editor_property('screen_size',unreal.PerPlatformFloat(default=.5))
reduction=reduced.get_editor_property('reduction_settings')
reduction.set_editor_property('num_of_triangles_percentage',.40)
reduction.set_editor_property('num_of_vert_percentage',.40)
reduced.set_editor_property('reduction_settings',reduction)
lod_settings.set_editor_property('lod_groups',[base,reduced])
unreal.EditorAssetLibrary.save_loaded_asset(lod_settings);report['assets'].append(lod_settings.get_path_name())
mesh.set_editor_property('lod_settings',lod_settings)
if not sub.regenerate_lod(mesh,2,True,True):raise RuntimeError('Configured skeletal LOD1 failed')
unreal.EditorAssetLibrary.save_loaded_asset(mesh);report['assets'].append(mesh.get_path_name())
report['lods'].append({'mesh':mesh.get_path_name(),'lod_count':sub.get_lod_count(mesh),
    'vertices':[sub.get_num_verts(mesh,i) for i in range(sub.get_lod_count(mesh))], 'screen_size':.5,'lod1_ratio':.4,
    'slots':[str(s.get_editor_property('material_slot_name')) for s in slots]})

task=unreal.AssetImportTask();task.filename=str(root/'ArtSource/Blender/Exports/Domino/SM_V2_MenuChain.fbx')
task.destination_path='/Game/Art/V2/Domino';task.destination_name='SM_V2_MenuChain'
task.automated=True;task.save=True;task.replace_existing=True
options=unreal.FbxImportUI();options.import_as_skeletal=False;options.import_materials=False;options.import_textures=False
options.static_mesh_import_data=unreal.FbxStaticMeshImportData();options.static_mesh_import_data.combine_meshes=True
options.static_mesh_import_data.auto_generate_collision=False;task.options=options;tools.import_asset_tasks([task])
chain=unreal.load_asset('/Game/Art/V2/Domino/SM_V2_MenuChain')
chain.set_material(0,unreal.load_asset(materials+'/Instances/MI_V2_DominoIvory'))
chain.set_material(1,unreal.load_asset(materials+'/Instances/MI_V2_DominoGroove'))
unreal.EditorAssetLibrary.save_loaded_asset(chain);report['assets'].append(chain.get_path_name())

static=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
for path,ratio,screen in (
    ('/Game/Art/V2/Furniture/SM_V2_CafeChair_A',.55,.22),
    ('/Game/Art/V2/Fab/Characters/SittingPeople/Meshes/SM_Fab_Patron_003',.45,.50),
    ('/Game/Art/V2/Fab/RoundTableAndChairs/Meshes/SM_Fab_RoundTableAndChairs',.55,.38)):
    asset=unreal.load_asset(path)
    settings=unreal.StaticMeshReductionOptions()
    settings.auto_compute_lod_screen_size=False
    settings.reduction_settings=[unreal.StaticMeshReductionSettings(percent_triangles=1,screen_size=1),
        unreal.StaticMeshReductionSettings(percent_triangles=ratio,screen_size=screen)]
    static.set_lods(asset,settings)
    unreal.EditorAssetLibrary.save_loaded_asset(asset)
    report['assets'].append(asset.get_path_name())
    report['lods'].append({'mesh':asset.get_path_name(),'lod_count':static.get_lod_count(asset),
        'screen_sizes':list(static.get_lod_screen_sizes(asset)), 'lod1_ratio':ratio})
(out/'generated_assets.json').write_text(json.dumps(report,indent=2))
unreal.log('FINAL_PRODUCT_ASSETS_PASS '+json.dumps(report))
