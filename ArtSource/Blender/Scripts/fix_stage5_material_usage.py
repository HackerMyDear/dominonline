"""Mark generated Stage 5 materials for skeletal-mesh rendering without reimporting assets."""

import unreal


ROOT = "/Game/Art/V2/Characters/MainOpponents/Materials/"
NAMES = (
    "M_V2_Opponent_Skin",
    "M_V2_Opponent_Hair",
    "M_V2_Opponent_Eyes",
    "M_V2_Opponent_Lower",
    "M_V2_Opponent_Upper",
)

for name in NAMES:
    material = unreal.EditorAssetLibrary.load_asset(ROOT + name)
    if not material:
        raise RuntimeError("Missing generated Stage 5 material: " + name)
    unreal.MaterialEditingLibrary.set_material_usage(
        material, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH
    )
    unreal.MaterialEditingLibrary.recompile_material(material)
    unreal.EditorAssetLibrary.save_loaded_asset(material)
    unreal.log("STAGE5_MATERIAL_USAGE_PASS " + material.get_path_name())
