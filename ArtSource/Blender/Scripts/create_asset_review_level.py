"""Build an isolated Unreal review map without touching CafeGameplay_V2."""

import unreal


MAP = "/Game/Art/V2/Validation/L_V2_AssetReview"
if unreal.EditorAssetLibrary.does_asset_exist(MAP):
    unreal.EditorLevelLibrary.load_level(MAP)
    for existing in unreal.EditorLevelLibrary.get_all_level_actors():
        if existing.get_actor_label() in {
            "ReviewFloor", "V2HeroTable", "V2Chair", "V2Tile", "HumanHeightReference_170cm",
            "ReviewSun", "ReviewSky", "AssetReviewCamera", "TileDetailCamera",
        }:
            unreal.EditorLevelLibrary.destroy_actor(existing)
elif not unreal.EditorLevelLibrary.new_level(MAP):
    raise RuntimeError("Could not create the isolated asset review level")


def place_mesh(path, label, location, scale=None):
    mesh = unreal.EditorAssetLibrary.load_asset(path)
    if not mesh:
        raise RuntimeError("Missing mesh " + path)
    actor = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(*location))
    actor.set_actor_label(label)
    actor.static_mesh_component.set_static_mesh(mesh)
    if scale:
        actor.set_actor_scale3d(unreal.Vector(*scale))
    return actor


place_mesh("/Engine/BasicShapes/Cube", "ReviewFloor", (0, 0, -5), (6, 6, 0.1))
place_mesh("/Game/Art/V2/Furniture/SM_V2_DominoTable_Hero", "V2HeroTable", (0, 0, 0))
place_mesh("/Game/Art/V2/Furniture/SM_V2_CafeChair_A", "V2Chair", (-100, 0, 0))
place_mesh("/Game/Art/V2/Domino/SM_V2_DominoTile", "V2Tile", (0, 0, 75.35))
place_mesh("/Engine/BasicShapes/Cylinder", "HumanHeightReference_170cm", (0, 175, 85), (0.28, 0.28, 1.7))

sun = unreal.EditorLevelLibrary.spawn_actor_from_class(
    unreal.DirectionalLight, unreal.Vector(0, 0, 250), unreal.Rotator(-40, -35, 0))
sun.set_actor_label("ReviewSun")
sky = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 250))
sky.set_actor_label("ReviewSky")

camera_pos = unreal.Vector(-265, -285, 175)
camera_target = unreal.Vector(-5, 0, 60)
camera_rot = unreal.MathLibrary.find_look_at_rotation(camera_pos, camera_target)
camera = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.CameraActor, camera_pos, camera_rot)
camera.set_actor_label("AssetReviewCamera")
camera.camera_component.set_editor_property("field_of_view", 60.0)

tile_camera_pos = unreal.Vector(-24, -30, 94)
tile_camera_rot = unreal.MathLibrary.find_look_at_rotation(tile_camera_pos, unreal.Vector(0, 0, 75.35))
tile_camera = unreal.EditorLevelLibrary.spawn_actor_from_class(unreal.CameraActor, tile_camera_pos, tile_camera_rot)
tile_camera.set_actor_label("TileDetailCamera")
tile_camera.camera_component.set_editor_property("field_of_view", 30.0)

if not unreal.EditorLevelLibrary.save_current_level():
    raise RuntimeError("Could not save asset review level")
unreal.log("V2_REVIEW_LEVEL_PASS " + MAP)
