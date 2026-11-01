import json
from pathlib import Path
import unreal

data = {}
for kind in ('Young','Mature','Elder'):
    mesh=unreal.load_asset('/Game/Art/V2/Characters/MainOpponents/Meshes/SK_V2_Seated_'+kind)
    items=[]
    for slot in mesh.get_editor_property('materials'):
        material=slot.material_interface
        entry={'slot':str(slot.material_slot_name),'material':material.get_path_name(),'expressions':[]}
        while isinstance(material,unreal.MaterialInstanceConstant):
            material=material.get_editor_property('parent')
        if isinstance(material,unreal.Material):
            entry['shading_model']=str(material.get_editor_property('shading_model'))
            for node in unreal.MaterialEditingLibrary.get_material_expressions(material):
                info={'type':node.get_class().get_name()}
                if isinstance(node,unreal.MaterialExpressionVectorParameter):
                    info.update(parameter=str(node.get_editor_property('parameter_name')),value=str(node.get_editor_property('default_value')))
                elif isinstance(node,unreal.MaterialExpressionScalarParameter):
                    info.update(parameter=str(node.get_editor_property('parameter_name')),value=node.get_editor_property('default_value'))
                elif isinstance(node,unreal.MaterialExpressionConstant): info['value']=node.get_editor_property('r')
                elif isinstance(node,unreal.MaterialExpressionTextureSample):
                    tex=node.get_editor_property('texture')
                    info.update(texture=tex.get_path_name() if tex else None,srgb=tex.get_editor_property('srgb') if tex else None)
                entry['expressions'].append(info)
        items.append(entry)
    data[kind]=items
unreal.EditorLevelLibrary.load_level('/Game/Maps/CafeGameplay_V2')
for actor in unreal.EditorLevelLibrary.get_all_level_actors():
    if 'DominoCafeEnvironmentV2' not in actor.get_class().get_name(): continue
    scene={'lights':[],'post_process':{}}
    for component in actor.get_components_by_class(unreal.LightComponent):
        scene['lights'].append({'name':component.get_name(),'intensity':component.get_editor_property('intensity'),
            'temperature':component.get_editor_property('temperature'),'channels':str(component.get_editor_property('lighting_channels')),
            'visible':component.get_editor_property('visible'),'shadows':component.get_editor_property('cast_shadows')})
    for component in actor.get_components_by_class(unreal.PostProcessComponent):
        settings=component.get_editor_property('settings')
        scene['post_process']={'exposure_bias':settings.auto_exposure_bias,'bloom':settings.bloom_intensity,'vignette':settings.vignette_intensity}
    assert abs(scene['post_process']['exposure_bias']-1.35)<.001
    data['scene']=scene
out=Path(unreal.Paths.project_dir())/'Saved/PremiumVisual4/material_audit.json'
out.write_text(json.dumps(data,indent=2),encoding='utf-8')
unreal.log('PV4_MATERIAL_AUDIT_READY')
unreal.SystemLibrary.quit_editor()
