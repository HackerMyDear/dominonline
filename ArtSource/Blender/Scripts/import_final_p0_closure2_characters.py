"""Import only the three fitted FinalP0 main opponents into the existing rig.

Run in the fully initialized Unreal Editor Python session. Root coordinates this
script. Every new texture/material is isolated from shared background parents.
No animation, skeleton, clothing, patron or map package is reimported or saved.
"""
from pathlib import Path
import unreal, json, hashlib

ROOT=Path(unreal.Paths.project_dir())
SOURCE=ROOT/'ArtSource/Blender/Exports/Characters/FinalP0Closure2'
OUT=ROOT/'Saved/Validation/FinalP0Closure2/Characters'
OUT.mkdir(parents=True,exist_ok=True)
CHAR='/Game/Art/V2/Characters/MainOpponents'
NEW='/Game/Art/V2/FinalP0Closure2/Characters'
SLOTS=['M_Stage5_Skin','M_Stage5_Upper','M_Stage5_Lower','M_Stage5_Hair','M_Stage5_Eyes']
KINDS=('Young','Mature','Elder')
SKIN_TINT={'Young':(.95,.96,.95),'Mature':(.93,.90,.86),'Elder':(.97,.96,.92)}
api=unreal.MaterialEditingLibrary
asset_tools=unreal.AssetToolsHelpers.get_asset_tools()
skeletal=unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
report={'assets':[],'variants':[],'animations_changed':False,'background_parents_changed':False,
        'new_skeletons':0,'new_bones':0,'material_slots':SLOTS,'hair_blend_mode':'opaque',
        'material_revision':'closure2_native_correction_v4','skin_specular':.16,'skin_source_normal_strength':.08,'new_subsurface':False,
        'lod_policy':'accessories intact and refit .14cm to LOD1 head; eye .62, other surfaces .42',
        'skin_textures':3,'skin_texture_max':1024,'skin_response_max':512,'hair_response_max':256}

def protected_packages():
    paths=[CHAR+'/Skeletons/SKEL_V2_CartoonGameMan']
    paths += [CHAR+'/Animations/A_V2_'+clip for clip in ('Idle_Young','Idle_Mature','Idle_Elder','PlayDomino','Shuffle')]
    paths += [CHAR+'/Materials/M_V2_Identity_'+n for n in ('Young_Skin','Mature_Skin','Elder_Skin','Upper','Lower','Hair','Eyes')]
    result={}
    for path in paths:
        physical=ROOT/'Content'/Path(path.removeprefix('/Game/')+'.uasset')
        if not physical.exists():raise RuntimeError('Required protected source package missing '+str(physical))
        result[path]=hashlib.sha256(physical.read_bytes()).hexdigest()
    return result

def texture(name,size,data=False,normal=False):
    task=unreal.AssetImportTask()
    task.filename=str(SOURCE/(name+'.png'));task.destination_path=NEW+'/Textures';task.destination_name=name
    task.automated=True;task.replace_existing=True;task.save=True
    asset_tools.import_asset_tasks([task])
    tex=unreal.load_asset(NEW+'/Textures/'+name)
    if not tex:raise RuntimeError('FinalP0 texture missing '+name)
    tex.set_editor_property('max_texture_size',size)
    tex.set_editor_property('srgb',not data)
    tex.set_editor_property('never_stream',False)
    if data:tex.set_editor_property('compression_settings',unreal.TextureCompressionSettings.TC_NORMALMAP if normal else unreal.TextureCompressionSettings.TC_DEFAULT)
    unreal.EditorAssetLibrary.save_loaded_asset(tex)
    report['assets'].append(tex.get_path_name())
    return tex

pools={}
def material(name):
    path=NEW+'/Materials/'+name
    mat=unreal.load_asset(path)
    if not mat:mat=asset_tools.create_asset(name,NEW+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    if not mat:raise RuntimeError('FinalP0 material creation failed '+name)
    # Do not delete expressions while Python wrappers still reference them.
    pools[mat.get_path_name()]=list(api.get_material_expressions(mat))
    return mat

def node(mat,kind,**properties):
    pool=pools[mat.get_path_name()]
    obj=next((e for e in pool if isinstance(e,kind)),None)
    if obj is None:obj=api.create_material_expression(mat,kind)
    else:pool.remove(obj)
    for key,value in properties.items():obj.set_editor_property(key,value)
    return obj

def connect(source,output,target,input_name):
    if not api.connect_material_expressions(source,output,target,input_name):
        raise RuntimeError('FinalP0 expression connection failed '+target.get_class().get_name()+' '+input_name)

def prop(source,output,mat,property_name):
    if not api.connect_material_property(source,output,property_name):
        raise RuntimeError('FinalP0 material property failed '+mat.get_path_name()+' '+str(property_name))

def constant(mat,value):
    return node(mat,unreal.MaterialExpressionConstant,r=value)

def vector(mat,value):
    return node(mat,unreal.MaterialExpressionConstant3Vector,constant=unreal.LinearColor(*value,1))

def tint(mat):
    return node(mat,unreal.MaterialExpressionVectorParameter,parameter_name='Color',default_value=unreal.LinearColor(1,1,1,1))

def binary(mat,kind,a,ao,b,bo):
    result=node(mat,kind);connect(a,ao,result,'A');connect(b,bo,result,'B');return result

def multiply(mat,a,ao,b,bo=''):
    return binary(mat,unreal.MaterialExpressionMultiply,a,ao,b,bo)

def sample(mat,tex,uv=0,normal=False):
    coord=node(mat,unreal.MaterialExpressionTextureCoordinate,coordinate_index=uv)
    result=node(mat,unreal.MaterialExpressionTextureSample,texture=tex)
    result.set_editor_property('sampler_type',unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal
      else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if tex.get_editor_property('srgb') else unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)
    connect(coord,'',result,'');return result

def save(mat):
    mat.set_editor_property('blend_mode',unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property('two_sided',False)
    api.set_material_usage(mat,unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    api.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    report['assets'].append(mat.get_path_name())

def create_skin(kind,albedo,response,normal_texture):
    mat=material('M_P0_'+kind+'_Skin')
    skin=sample(mat,albedo,1);packed=sample(mat,response,1)
    vc=node(mat,unreal.MaterialExpressionVertexColor)
    # Head alpha is now zero throughout scalp/forehead. Keep the preexisting
    # neck override for the under-collar UV region, without any crown boundary.
    neck=node(mat,unreal.MaterialExpressionLinearInterpolate)
    connect(skin,'RGB',neck,'A');connect(vector(mat,(.52,.365,.305)),'',neck,'B');connect(vc,'A',neck,'Alpha')
    colour=multiply(mat,neck,'',vc,'')
    colour=multiply(mat,colour,'',tint(mat),'')
    colour=multiply(mat,colour,'',packed,'A')
    prop(colour,'',mat,unreal.MaterialProperty.MP_BASE_COLOR)
    prop(packed,'R',mat,unreal.MaterialProperty.MP_ROUGHNESS)
    prop(constant(mat,.16),'',mat,unreal.MaterialProperty.MP_SPECULAR)
    oldnormal=sample(mat,normal_texture,1,True)
    softened=node(mat,unreal.MaterialExpressionLinearInterpolate)
    connect(vector(mat,(0,0,1)),'',softened,'A');connect(oldnormal,'RGB',softened,'B');connect(constant(mat,.08),'',softened,'Alpha')
    porexy=binary(mat,unreal.MaterialExpressionAppendVector,packed,'G',packed,'B')
    pore=node(mat,unreal.MaterialExpressionConstantBiasScale,bias=-.5,scale=.18)
    connect(porexy,'',pore,'')
    pore3=binary(mat,unreal.MaterialExpressionAppendVector,pore,'',constant(mat,0),'')
    merged=binary(mat,unreal.MaterialExpressionAdd,softened,'',pore3,'')
    normalized=node(mat,unreal.MaterialExpressionNormalize);connect(merged,'',normalized,'')
    prop(normalized,'',mat,unreal.MaterialProperty.MP_NORMAL)
    # Under-collar UVs wrap an unrelated source atlas. Native unlit confirmed
    # their albedo is clean; stop that detail perturbing the neck's shading.
    neck_normal=node(mat,unreal.MaterialExpressionLinearInterpolate)
    connect(normalized,'',neck_normal,'A');connect(vector(mat,(0,0,1)),'',neck_normal,'B');connect(vc,'A',neck_normal,'Alpha')
    prop(neck_normal,'',mat,unreal.MaterialProperty.MP_NORMAL)
    save(mat);return mat

def create_hair(kind,albedo,response):
    mat=material('M_P0_'+kind+'_Hair')
    vc=node(mat,unreal.MaterialExpressionVertexColor)
    packed=sample(mat,response)
    colour=multiply(mat,vc,'',tint(mat),'')
    response_colour=packed
    response_output='R'
    roughness=packed;rough_output='G'
    if kind=='Elder':
        cloth=node(mat,unreal.MaterialExpressionLinearInterpolate)
        connect(constant(mat,.85),'',cloth,'A');connect(packed,'R',cloth,'B');connect(vc,'A',cloth,'Alpha')
        response_colour=cloth;response_output=''
        roughness=node(mat,unreal.MaterialExpressionLinearInterpolate)
        connect(constant(mat,.88),'',roughness,'A');connect(packed,'G',roughness,'B');connect(vc,'A',roughness,'Alpha');rough_output=''
    colour=multiply(mat,colour,'',response_colour,response_output)
    # Native corrective: dark fitted roots avoid a separately shaded skin lip.
    prop(colour,'',mat,unreal.MaterialProperty.MP_BASE_COLOR)
    prop(roughness,rough_output,mat,unreal.MaterialProperty.MP_ROUGHNESS)
    prop(constant(mat,.14),'',mat,unreal.MaterialProperty.MP_SPECULAR)
    if kind=='Young':
        fibrexy=binary(mat,unreal.MaterialExpressionAppendVector,packed,'B',packed,'A')
        fibre=node(mat,unreal.MaterialExpressionConstantBiasScale,bias=-.5,scale=.70);connect(fibrexy,'',fibre,'')
        fibre3=binary(mat,unreal.MaterialExpressionAppendVector,fibre,'',constant(mat,1),'')
        normal=node(mat,unreal.MaterialExpressionNormalize);connect(fibre3,'',normal,'')
        prop(normal,'',mat,unreal.MaterialProperty.MP_NORMAL)
    save(mat);return mat

def main():
    manifest=json.loads((SOURCE/'final_p0_character_manifest.json').read_text())
    assert manifest['new_bones']==0 and not manifest['animations_changed']
    before=protected_packages()
    skeleton=unreal.load_asset(CHAR+'/Skeletons/SKEL_V2_CartoonGameMan')
    lod=unreal.load_asset(CHAR+'/Meshes/LOD_V2_Identity')
    normal=unreal.load_asset(CHAR+'/Textures/T_V2_OpponentNormalAtlas')
    if not skeleton or not lod or not normal:raise RuntimeError('Existing rig/LOD/normal contracts required')
    response=texture('T_P0_SkinResponse',512,True)
    hair_response=texture('T_P0_HairResponse',256,True)
    eye_texture=texture('T_P0_Eyes',512)
    eyes=material('M_P0_Eyes')
    eye=sample(eyes,eye_texture)
    prop(multiply(eyes,eye,'RGB',tint(eyes),''),'',eyes,unreal.MaterialProperty.MP_BASE_COLOR)
    prop(constant(eyes,.20),'',eyes,unreal.MaterialProperty.MP_ROUGHNESS)
    prop(constant(eyes,.38),'',eyes,unreal.MaterialProperty.MP_SPECULAR)
    save(eyes)
    upper=unreal.load_asset(CHAR+'/Materials/M_V2_Identity_Upper')
    lower=unreal.load_asset(CHAR+'/Materials/M_V2_Identity_Lower')
    if not upper or not lower:raise RuntimeError('Untouched existing clothes required')
    for kind in KINDS:
        albedo=texture('T_P0_'+kind+'_Skin',1024)
        cleaned_normal=texture('T_P0_'+kind+'_Normal',512,True,True)
        skin=create_skin(kind,albedo,response,cleaned_normal)
        hair=create_hair(kind,albedo,hair_response)
        options=unreal.FbxImportUI()
        options.automated_import_should_detect_type=False
        options.mesh_type_to_import=unreal.FBXImportType.FBXIT_SKELETAL_MESH
        options.import_as_skeletal=True;options.import_mesh=True
        options.import_materials=False;options.import_textures=False;options.import_animations=False
        options.create_physics_asset=False;options.skeleton=skeleton
        options.skeletal_mesh_import_data=unreal.FbxSkeletalMeshImportData()
        options.skeletal_mesh_import_data.set_editor_property('import_uniform_scale',1.0)
        options.skeletal_mesh_import_data.set_editor_property('normal_import_method',unreal.FBXNormalImportMethod.FBXNIM_IMPORT_NORMALS_AND_TANGENTS)
        options.skeletal_mesh_import_data.set_editor_property('vertex_color_import_option',unreal.VertexColorImportOption.REPLACE)
        task=unreal.AssetImportTask()
        task.filename=str(SOURCE/f'SK_V2_Seated_{kind}.fbx')
        task.destination_path=CHAR+'/Meshes';task.destination_name='SK_V2_Seated_'+kind
        task.automated=True;task.replace_existing=True;task.save=True;task.options=options
        asset_tools.import_asset_tasks([task])
        mesh=unreal.load_asset(CHAR+'/Meshes/'+task.destination_name)
        if not mesh or mesh.get_editor_property('skeleton')!=skeleton:raise RuntimeError('FinalP0 skeleton mismatch '+kind)
        slots=list(mesh.get_editor_property('materials'))
        mapping={'M_Stage5_Skin':skin,'M_Stage5_Hair':hair,'M_Stage5_Eyes':eyes,'M_Stage5_Upper':upper,'M_Stage5_Lower':lower}
        if len(slots)!=5 or set(str(s.get_editor_property('material_slot_name')) for s in slots)!=set(SLOTS):
            raise RuntimeError('Exactly five named opaque FinalP0 slots required '+kind)
        for slot in slots:slot.set_editor_property('material_interface',mapping[str(slot.get_editor_property('material_slot_name'))])
        mesh.set_editor_property('materials',slots)
        mesh.set_editor_property('lod_settings',lod)
        if not skeletal.regenerate_lod(mesh,2,True,True):raise RuntimeError('FinalP0 two-LOD preparation failed '+kind)
        # The shared auto-reduction asset overrides custom imported LOD1 in UE5.8.
        # Remove the per-mesh reference; ImportLOD then disables reduction and
        # renders the authored low-detail source. Shared LODSettings is untouched.
        mesh.set_editor_property('lod_settings',None)
        returned=skeletal.import_lod(mesh,1,str(SOURCE/f'SK_V2_Seated_{kind}_LOD1.fbx'))
        if returned!=1 or skeletal.get_lod_count(mesh)!=2:raise RuntimeError('Authored FinalP0 LOD1 import failed '+kind)
        # ImportLOD can refresh the slot wrappers; check names and parents again.
        slots=list(mesh.get_editor_property('materials'))
        if len(slots)!=5:raise RuntimeError('FinalP0 LOD import duplicated material slots '+kind)
        for slot in slots:
            name=str(slot.get_editor_property('material_slot_name'))
            if name not in mapping:raise RuntimeError('Unexpected FinalP0 LOD slot '+name)
            slot.set_editor_property('material_interface',mapping[name])
        mesh.set_editor_property('materials',slots)
        unreal.EditorAssetLibrary.save_loaded_asset(mesh)
        report['assets'].append(mesh.get_path_name())
        dcc=next(v for v in manifest['variants'] if v['identity']==kind)
        report['variants'].append({'identity':kind,'mesh':mesh.get_path_name(),'skeleton':skeleton.get_path_name(),
            'lod_count':skeletal.get_lod_count(mesh),'lod_vertices':[skeletal.get_num_verts(mesh,i) for i in range(2)],
            'triangles_dcc':[dcc['lod0']['triangles'],dcc['lod1']['triangles']],
            'source_rest_sha256':dcc['source_rest_sha256'],
            'slots':[str(s.get_editor_property('material_slot_name')) for s in slots],
            'materials':[s.get_editor_property('material_interface').get_path_name() for s in slots]})
    after=protected_packages()
    if before!=after:raise RuntimeError('FinalP0 import changed protected rig/clip/shared parent packages')
    report['protected_package_sha256']=after
    report['protected_packages_unchanged']=True
    report['assets']=list(dict.fromkeys(report['assets']))
    (OUT/'character_import_assets.json').write_text(json.dumps(report,indent=2))
    unreal.log('FINAL_P0_CHARACTERS_IMPORT_PASS '+json.dumps(report))

if __name__=='__main__':
    main()
