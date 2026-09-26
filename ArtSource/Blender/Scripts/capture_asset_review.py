"""Capture the isolated Unreal asset review camera for visual QA."""

import unreal


unreal.EditorLevelLibrary.load_level("/Game/Art/V2/Validation/L_V2_AssetReview")
camera_by_name = {
    actor.get_actor_label(): actor
    for actor in unreal.EditorLevelLibrary.get_all_level_actors()
    if isinstance(actor, unreal.CameraActor)
}
@unreal.AutomationScheduler.add_latent_command
def capture():
    for camera_name, filename in (("AssetReviewCamera", "V2AssetReview"),
                                  ("TileDetailCamera", "V2TileDetail")):
        task = unreal.AutomationLibrary.take_high_res_screenshot(
            1280, 720, filename, camera=camera_by_name[camera_name], delay=0.5)
        if not task.is_valid_task():
            unreal.log_error("V2_REVIEW_CAPTURE_INVALID " + filename)
            unreal.EditorPythonScripting.set_keep_python_script_alive(False)
            return
        while not task.is_task_done():
            yield
    unreal.log("V2_REVIEW_CAPTURE_DONE")
    unreal.EditorPythonScripting.set_keep_python_script_alive(False)


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
