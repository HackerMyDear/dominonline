"""Import original cafe dressing; deterministic graphs without deleting rooted nodes."""
import unreal,json,re
from pathlib import Path
root=Path(unreal.Paths.project_dir())
api=unreal.MaterialEditingLibrary;asset_tools=unreal.AssetToolsHelpers.get_asset_tools()
folder='/Game/Art/V2/VisualGap';outputs=[];nodes={}
def node(m,kind,**props):
    choices=nodes[m.get_path_name()];n=next((a for a in choices if isinstance(a,kind)),None)
    if n is None:n=api.create_material_expression(m,kind)
    else:choices.remove(n)
    for k,v in props.items():n.set_editor_property(k,v)
    return n
def con(a,b,input,output=''):assert api.connect_material_expressions(a,output,b,input)
def output(a,m,p,channel=''):assert api.connect_material_property(a,channel,p)
def scalar(m,v):return node(m,unreal.MaterialExpressionConstant,r=v)
def mat(name,rgb,rough=.75,metal=0,spec=.24,texture_name=None,tile=(1,1)):
    m=unreal.load_asset(folder+'/Materials/'+name) or asset_tools.create_asset(name,folder+'/Materials',unreal.Material,unreal.MaterialFactoryNew())
    nodes[m.get_path_name()]=list(api.get_material_expressions(m))
    base=node(m,unreal.MaterialExpressionVectorParameter,parameter_name='Color',default_value=unreal.LinearColor(*rgb,1))
    if texture_name:
        task=unreal.AssetImportTask();task.filename=str(root/'ArtSource/Blender/Textures/VisualGap'/('T_V2_Gap'+texture_name+'.png'));task.destination_path=folder+'/Textures';task.destination_name='T_V2_Gap'+texture_name;task.automated=True;task.save=True;task.replace_existing=True;asset_tools.import_asset_tasks([task])
        tex=unreal.load_asset(task.destination_path+'/'+task.destination_name);tex.set_editor_property('max_texture_size',512);tex.set_editor_property('srgb',True);tex.set_editor_property('never_stream',False);unreal.EditorAssetLibrary.save_loaded_asset(tex);outputs.append(tex.get_path_name())
        uv=node(m,unreal.MaterialExpressionTextureCoordinate,u_tiling=tile[0],v_tiling=tile[1]);sample=node(m,unreal.MaterialExpressionTextureSample,texture=tex);con(uv,sample,'')
        mult=node(m,unreal.MaterialExpressionMultiply);con(base,mult,'A','RGB');con(sample,mult,'B','RGB');base=mult
    output(base,m,unreal.MaterialProperty.MP_BASE_COLOR,'RGB' if isinstance(base,unreal.MaterialExpressionVectorParameter) else '')
    for p,v in ((unreal.MaterialProperty.MP_ROUGHNESS,rough),(unreal.MaterialProperty.MP_SPECULAR,spec),(unreal.MaterialProperty.MP_METALLIC,metal)):output(scalar(m,v),m,p)
    api.recompile_material(m);unreal.EditorAssetLibrary.save_loaded_asset(m);outputs.append(m.get_path_name());return m
materials={
    'Gap_Walnut':mat('M_V2_GapWalnut',(.42,.30,.20),.52,0,.28,'Walnut',(1.2,1.2)),
    'Gap_Brass':mat('M_V2_GapBrass',(.25,.17,.064),.36,.67,.34),
    'Gap_Ceramic':mat('M_V2_GapCeramic',(.60,.54,.43),.50,0,.27),
    'Gap_Ink':mat('M_V2_GapInk',(.024,.062,.049),.72,0,.24),
    'Gap_Leaf':mat('M_V2_GapLeaf',(.035,.085,.042),.82,0,.18),
}
materials['Gap_Leaf'].set_editor_property('two_sided',True);api.recompile_material(materials['Gap_Leaf']);unreal.EditorAssetLibrary.save_loaded_asset(materials['Gap_Leaf'])
mat('M_V2_GapPlaster',(.63,.60,.54),.91,0,.13,'Plaster',(3,3))
mat('M_V2_GapFloor',(.34,.37,.34),.73,0,.21,'Floor',(7,7))
sub=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
for name in ('SM_V2_TeaCabinet','SM_V2_TeaTray','SM_V2_SugarDish','SM_V2_CafePlant','SM_V2_PendantShade'):
    task=unreal.AssetImportTask();task.filename=str(root/'ArtSource/Blender/Exports/VisualGap'/(name+'.fbx'));task.destination_path=folder+'/Meshes';task.destination_name=name;task.automated=True;task.save=True;task.replace_existing=True
    ui=unreal.FbxImportUI();ui.import_as_skeletal=False;ui.import_materials=False;ui.import_textures=False;ui.static_mesh_import_data=unreal.FbxStaticMeshImportData();ui.static_mesh_import_data.combine_meshes=True;ui.static_mesh_import_data.auto_generate_collision=False;task.options=ui;asset_tools.import_asset_tasks([task])
    mesh=unreal.load_asset(task.destination_path+'/'+name)
    for i,s in enumerate(mesh.get_editor_property('static_materials')):
        key=re.sub(r'[._]\d+$','',str(s.get_editor_property('material_slot_name')));assert key in materials,key;mesh.set_material(i,materials[key])
    sub.remove_collisions(mesh);unreal.EditorAssetLibrary.save_loaded_asset(mesh);outputs.append(mesh.get_path_name())
# Improve hero wood with the same restrained grain, preserving original mesh/source.
for name in ('MI_V2_TableWood','MI_V2_ChairWood'):
    instance=unreal.load_asset('/Game/Art/V2/Materials/Instances/'+name)
    api.set_material_instance_parent(instance,materials['Gap_Walnut']);api.set_material_instance_vector_parameter_value(instance,'Color',unreal.LinearColor(.42,.30,.20,1));api.update_material_instance(instance);unreal.EditorAssetLibrary.save_loaded_asset(instance);outputs.append(instance.get_path_name())
out=root/'Saved/Validation/VisualGapClosure';out.mkdir(parents=True,exist_ok=True);(out/'dressing_assets.json').write_text(json.dumps({'assets':sorted(set(outputs))},indent=2));unreal.log('VISUAL_GAP_DRESSING_READY')
