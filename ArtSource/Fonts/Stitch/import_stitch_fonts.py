"""Import the exact Stitch sans fonts as inline, cooked Unreal FontFace assets.

Run sequentially with UnrealEditor-Cmd -ExecutePythonScript=<this file>.
Do not use -run=pythonscript: FontFace import caches font subfaces through Slate,
and a Python commandlet does not initialize FSlateApplication in Unreal 5.8.
The static files are generated from official Google Fonts variable sources at
400 (Plus Jakarta Sans body) and 700 (Epilogue heading); each includes Ə and ə.
OFL licenses and original source URLs are kept alongside the font files.
"""
import json
from pathlib import Path

import unreal


if "-run=" in unreal.SystemLibrary.get_command_line().lower():
    raise RuntimeError("FontFace import needs Slate. Launch the normal editor with "
                       "-ExecutePythonScript=<this file>, not a commandlet.")

project = Path(unreal.Paths.project_dir()).resolve()
source = project / "ArtSource/Fonts/Stitch"
destination = "/Game/UI/V2/Fonts/Stitch"
faces = [
    ("plusjakartasans/PlusJakartaSans-Regular.ttf", "FF_Stitch_Body"),
    ("epilogue/Epilogue-Bold.ttf", "FF_Stitch_Heading"),
]
tasks = []
for relative, name in faces:
    filename = source / relative
    if not filename.is_file():
        raise RuntimeError(f"Missing Stitch font source: {filename}")
    asset_path = f"{destination}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
        existing = unreal.load_asset(asset_path)
        if not isinstance(existing, unreal.FontFace):
            raise RuntimeError(f"Refusing to replace a non-font asset: {asset_path}")
        previous = existing.get_editor_property("source_filename")
        if Path(previous).name != filename.name:
            raise RuntimeError(f"Refusing to replace an unrelated font: {asset_path}")
    task = unreal.AssetImportTask()
    task.filename = str(filename)
    task.destination_path = destination
    task.destination_name = name
    task.automated = True
    task.save = True
    task.replace_existing = True
    factory = unreal.FontFileImportFactory()
    factory.set_editor_property("batch_create_font_asset", unreal.BatchCreateFontAsset.NO)
    task.factory = factory
    tasks.append(task)

unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
report = []
for relative, name in faces:
    asset_path = f"{destination}/{name}"
    face = unreal.load_asset(asset_path)
    if not isinstance(face, unreal.FontFace):
        raise RuntimeError(f"Stitch FontFace import failed: {asset_path}")
    # Inline data is available without runtime network access or loose TTF files.
    face.set_editor_property("loading_policy", unreal.FontLoadingPolicy.INLINE)
    if not unreal.EditorAssetLibrary.save_loaded_asset(face):
        raise RuntimeError(f"Could not save Stitch FontFace: {asset_path}")
    report.append({"asset": face.get_path_name(), "source": relative,
                   "loading_policy": str(face.get_editor_property("loading_policy"))})

out = project / "Saved/StitchFonts"
out.mkdir(parents=True, exist_ok=True)
(out / "ImportedFonts.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
unreal.log("Stitch fonts imported: " + json.dumps(report))
