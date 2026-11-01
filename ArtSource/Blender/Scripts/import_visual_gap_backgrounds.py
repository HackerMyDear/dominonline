import unreal,json
from pathlib import Path
root=Path(unreal.Paths.project_dir());folder='/Game/Art/V2/VisualGap/Meshes';base='/Game/Art/V2/Characters/MainOpponents/Materials';outputs=[]
tools=unreal.AssetToolsHelpers.get_asset_tools();sub=unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
for kind in ('Mature','Young'):
    name='SM_V2_Background_'+kind
    task=unreal.AssetImportTask();task.filename=str(root/'ArtSource/Blender/Exports/VisualGap'/(name+'.fbx'));task.destination_path=folder;task.destination_name=name;task.automated=True;task.replace_existing=True;task.save=True
    options=unreal.FbxImportUI();options.import_as_skeletal=False;options.import_materials=False;options.import_textures=False;options.static_mesh_import_data=unreal.FbxStaticMeshImportData();options.static_mesh_import_data.combine_meshes=True;options.static_mesh_import_data.auto_generate_collision=False;task.options=options;tools.import_asset_tasks([task])
    mesh=unreal.load_asset(folder+'/'+name)
    for i,slot in enumerate(mesh.get_editor_property('static_materials')):
        key=str(slot.get_editor_property('material_slot_name')).replace('M_Stage5_','')
        mat=unreal.load_asset(base+'/M_V2_Identity_'+(kind+'_Skin' if key=='Skin' else key));assert mat,key
        mid=tools.create_asset('MI_V2_Background_'+kind+'_'+key,'/Game/Art/V2/VisualGap/Materials',unreal.MaterialInstanceConstant,unreal.MaterialInstanceConstantFactoryNew()) if not unreal.load_asset('/Game/Art/V2/VisualGap/Materials/MI_V2_Background_'+kind+'_'+key) else unreal.load_asset('/Game/Art/V2/VisualGap/Materials/MI_V2_Background_'+kind+'_'+key)
        api=unreal.MaterialEditingLibrary;api.set_material_instance_parent(mid,mat)
        rgb=(.69,.65,.53) if key=='Upper' and kind=='Mature' else (.17,.31,.34) if key=='Upper' else (.045,.045,.043) if key=='Lower' else (.055,.047,.038) if key=='Hair' else (.92,.91,.89)
        api.set_material_instance_vector_parameter_value(mid,'Color',unreal.LinearColor(*rgb,1));api.update_material_instance(mid);unreal.EditorAssetLibrary.save_loaded_asset(mid);outputs.append(mid.get_path_name());mesh.set_material(i,mid)
    sub.remove_collisions(mesh)
    reduction=unreal.StaticMeshReductionOptions();reduction.auto_compute_lod_screen_size=False;reduction.reduction_settings=[unreal.StaticMeshReductionSettings(percent_triangles=1,screen_size=1),unreal.StaticMeshReductionSettings(percent_triangles=.5,screen_size=.4)];sub.set_lods(mesh,reduction)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh);outputs.append(mesh.get_path_name())
(root/'Saved/Validation/VisualGapClosure/background_assets.json').write_text(json.dumps({'assets':outputs},indent=2))
