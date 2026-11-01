"""Read-only check of the existing placed cafe actor after loading the real map."""
import json
from pathlib import Path
import unreal

root = Path(unreal.Paths.project_dir())
out = root / 'Saved/PremiumGameplayTable1'
out.mkdir(parents=True, exist_ok=True)
unreal.EditorLevelLibrary.load_level('/Game/Maps/CafeGameplay_V2')
actors = [a for a in unreal.EditorLevelLibrary.get_all_level_actors()
          if 'DominoCafeEnvironmentV2' in a.get_class().get_name()]
assert len(actors) == 1
actor = actors[0]
meshes = {c.get_name(): c for c in actor.get_components_by_class(unreal.StaticMeshComponent)}
table = meshes['BlenderHeroTable']
prefix = '/Game/Art/V2/'
assert table.static_mesh.get_path_name() == prefix + 'Furniture/SM_V2_DominoTable_Hero.SM_V2_DominoTable_Hero'
assert table.get_material(0).get_path_name() == prefix + 'Premium31/Materials/M_PM31_Walnut.M_PM31_Walnut'
assert table.get_material(1).get_path_name() == prefix + 'Materials/Instances/MI_V2_TableFelt.MI_V2_TableFelt'
scale = table.get_editor_property('relative_scale3d')
assert abs(scale.x - .96) < .001 and abs(scale.y - 1.248) < .001 and abs(scale.z - 1) < .001
data = {'table': {}, 'chairs': [], 'lights': [], 'post_process': {}}

def describe(component):
    loc = component.get_editor_property('relative_location')
    rot = component.get_editor_property('relative_rotation')
    assert component.get_collision_enabled() == unreal.CollisionEnabled.NO_COLLISION
    assert not component.get_editor_property('generate_overlap_events')
    return {'name': component.get_name(), 'mesh': component.static_mesh.get_path_name(),
            'materials': [component.get_material(i).get_path_name() for i in range(component.get_num_materials())],
            'location': [loc.x, loc.y, loc.z], 'yaw': rot.yaw,
            'visible': component.get_editor_property('visible'), 'collision': 'NoCollision', 'overlap': False}

data['table'] = describe(table)
assert all(abs(v) < .001 for v in data['table']['location'])
expected = [('Local', [-109.76, 0, 0], -90), ('Across', [109.76, 0, 0], 90),
            ('Left', [0, -125.888, 0], 0), ('Right', [0, 125.888, 0], 180)]
for suffix, location, yaw in expected:
    chair = meshes['PremiumLoungeHero' + suffix]
    item = describe(chair)
    assert item['mesh'] == prefix + 'Premium31/Meshes/SM_PM31_LoungeChair.SM_PM31_LoungeChair'
    assert item['visible'] and all(abs(a-b) < .001 for a,b in zip(item['location'], location))
    assert abs(item['yaw'] - yaw) < .001
    data['chairs'].append(item)
assert all(not c.get_editor_property('visible') for n,c in meshes.items() if n.startswith('BlenderChair'))
for component in actor.get_components_by_class(unreal.LightComponent):
    data['lights'].append({'name': component.get_name(), 'intensity': component.get_editor_property('intensity'),
                           'temperature': component.get_editor_property('temperature'),
                           'visible': component.get_editor_property('visible'),
                           'cast_shadows': component.get_editor_property('cast_shadows')})
for component in actor.get_components_by_class(unreal.PostProcessComponent):
    settings = component.get_editor_property('settings')
    data['post_process'] = {'exposure_bias': settings.auto_exposure_bias,
                            'bloom': settings.bloom_intensity, 'vignette': settings.vignette_intensity}
assert abs(data['post_process']['exposure_bias'] - 1.85) < .001
(out / 'scene_validation.json').write_text(json.dumps(data, indent=2), encoding='utf-8')
unreal.log('PGT1_SCENE_VALIDATED')
unreal.SystemLibrary.quit_editor()
