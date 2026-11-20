"""Move venue assets out of the always-cooked /Game/Art/V2 tree into /Game/Venues/<Name>
and label each folder with its own pak chunk so the base game never contains them.
Run: UnrealEditor-Cmd Dominonline.uproject -run=pythonscript -script=<this file>"""

import unreal

VENUES = {"Atelye": 101, "GolSahili": 102, "NarHeyeti": 103}
lib = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

for venue, chunk in VENUES.items():
    old = "/Game/Art/V2/Venues/" + venue
    new = "/Game/Venues/" + venue
    if lib.does_directory_exist(old) and lib.list_assets(old, recursive=True):
        if not lib.rename_directory(old, new):
            raise RuntimeError("rename failed " + old)
        unreal.log("VENUE_MOVE %s -> %s" % (old, new))

    label_path = new + "/PAL_Venue_" + venue
    label = lib.load_asset(label_path)
    if not label:
        label = tools.create_asset("PAL_Venue_" + venue, new, unreal.PrimaryAssetLabel, None)
    rules = unreal.PrimaryAssetRules()
    rules.set_editor_property("priority", 10)
    rules.set_editor_property("chunk_id", chunk)
    rules.set_editor_property("apply_recursively", True)
    rules.set_editor_property("cook_rule", unreal.PrimaryAssetCookRule.ALWAYS_COOK)
    label.set_editor_property("rules", rules)
    label.set_editor_property("label_assets_in_my_directory", True)
    label.set_editor_property("is_runtime_label", False)
    lib.save_loaded_asset(label)
    unreal.log("VENUE_LABEL %s chunk=%d" % (label_path, chunk))

# Fix any redirectors left behind and remove the empty old tree.
registry = unreal.AssetRegistryHelpers.get_asset_registry()
redirectors = [a.get_asset() for a in registry.get_assets_by_path("/Game/Art/V2/Venues", recursive=True)
               if str(a.asset_class_path.asset_name) == "ObjectRedirector"]
if redirectors:
    tools.fixup_referencers(redirectors)
for venue in VENUES:
    for path in lib.list_assets("/Game/Venues/" + venue, recursive=True):
        if not lib.load_asset(path):
            raise RuntimeError("missing after move " + path)
lib.delete_directory("/Game/Art/V2/Venues")
unreal.log("VENUE_MOVE_DONE")
