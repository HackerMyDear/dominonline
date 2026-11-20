"""Import the Global Dominonline brand texture into /Game/UI/V2/Branding/T_Official_Dominonline_Global."""
import unreal, json
from pathlib import Path

root = Path(unreal.Paths.project_dir())
task = unreal.AssetImportTask()
task.filename = str(root / "ArtSource/UI/V2/Branding/T_Official_Dominonline_Global.png")
task.destination_path = "/Game/UI/V2/Branding"
task.destination_name = "T_Official_Dominonline_Global"
task.automated = True
task.save = False
task.replace_existing = True
target = task.destination_path + "/" + task.destination_name
if unreal.EditorAssetLibrary.does_asset_exist(target):
    previous = unreal.load_asset(target).get_editor_property("asset_import_data").get_first_filename()
    if Path(previous).name != "T_Official_Dominonline_Global.png":
        raise RuntimeError("Refusing to overwrite an unrelated texture.")
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([task])
t = unreal.load_asset(target)
if not t:
    raise RuntimeError("Global logo import failed")
t.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_EDITOR_ICON)
t.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
t.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
t.set_editor_property("filter", unreal.TextureFilter.TF_BILINEAR)
t.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
t.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
t.set_editor_property("srgb", True)
t.set_editor_property("compression_no_alpha", False)
t.set_editor_property("max_texture_size", 1024)
t.set_editor_property("never_stream", True)
unreal.EditorAssetLibrary.save_loaded_asset(t)
out = root / "Saved/BrandingValidation"
out.mkdir(parents=True, exist_ok=True)
(out / "ImportedGlobalTexture.json").write_text(
    json.dumps(
        {
            "asset": t.get_path_name(),
            "size": [t.blueprint_get_size_x(), t.blueprint_get_size_y()],
            "compression": str(t.get_editor_property("compression_settings")),
            "group": str(t.get_editor_property("lod_group")),
            "filter": str(t.get_editor_property("filter")),
            "alpha_preserved": not t.get_editor_property("compression_no_alpha"),
        },
        indent=2,
    )
)
