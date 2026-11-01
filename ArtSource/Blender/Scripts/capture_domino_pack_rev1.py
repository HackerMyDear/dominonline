"""Capture the 28 imported faces in Unreal without saving a level."""
import unreal
import runpy
from pathlib import Path

if '-ReimportDominoPack' in unreal.SystemLibrary.get_command_line():
    runpy.run_path(str(Path(__file__).with_name('import_domino_pack_rev1.py')))

unreal.EditorLevelLibrary.load_level('/Game/Art/V2/Validation/L_V2_AssetReview')
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
index = 0
for left in range(7):
    for right in range(left, 7):
        name = f'SM_Domino_{left}{right}'
        mesh = unreal.load_asset('/Game/Art/V2/Domino/PackRev1/' + name)
        if not mesh:
            raise RuntimeError('Missing imported domino: ' + name)
        actor = actors.spawn_actor_from_class(unreal.StaticMeshActor,
            unreal.Vector((index % 7 - 3) * 6.5, (index // 7 - 1.5) * 5, 1200))
        actor.static_mesh_component.set_static_mesh(mesh)
        actor.set_actor_label('PackReview_' + name)
        index += 1

light = actors.spawn_actor_from_class(unreal.PointLight, unreal.Vector(-15, -15, 1245))
light.point_light_component.set_editor_property('intensity', 50)
light.point_light_component.set_editor_property('attenuation_radius', 200)
position = unreal.Vector(0, 0, 1240)
rotation = unreal.MathLibrary.find_look_at_rotation(position, unreal.Vector(0, 0, 1200))
rotation.yaw = -90
camera = actors.spawn_actor_from_class(unreal.CameraActor, position, rotation)
camera.camera_component.set_editor_property('field_of_view', 66)
unreal.SystemLibrary.execute_console_command(None, 'r.BloomQuality 0')
unreal.log('DOMINO_PACK_BUILD_SETTINGS ' + str(unreal.get_editor_subsystem(
    unreal.StaticMeshEditorSubsystem).get_lod_build_settings(mesh, 0)))

elapsed = 0
task = None
def capture(delta):
    global elapsed, task
    elapsed += delta
    if elapsed < 2:
        return
    if task is None:
        task = unreal.AutomationLibrary.take_high_res_screenshot(1600, 900,
            'DominoPackRev1_All28', camera=camera, delay=1)
    if task.is_valid_task() and not task.is_task_done() and elapsed < 60:
        return
    if task.is_valid_task() and task.is_task_done():
        unreal.log('DOMINO_PACK_CAPTURE_COMPLETE count=' + str(index))
    else:
        unreal.log_error('DOMINO_PACK_CAPTURE_FAILED')
    unreal.unregister_slate_post_tick_callback(callback)
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)
    unreal.SystemLibrary.execute_console_command(None, 'QUIT_EDITOR')

callback = unreal.register_slate_post_tick_callback(capture)
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
