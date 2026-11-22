"""Rename the Rodin clip assets made by import_avatar.py to readable names in Avatar/Animations.
Run after import_avatar.py: UnrealEditor-Cmd Dominonline.uproject -run=pythonscript -script=<this file>"""
import unreal as ue

DEST = "/Game/Art/V2/Characters/Avatar"
NAMES = {
    "000085": "SitIdle",
    "000080": "SitFootShake",
    "000093": "StandIdle",
    "000025": "HappyIdle",
    "000050": "SadIdle",
    "000030": "JoyJump",
    "000063": "TauntWatch",
    "000041": "PointForward",
    "000089": "Walk",
}
lib = ue.EditorAssetLibrary
registry = ue.AssetRegistryHelpers.get_asset_registry()
registry.scan_paths_synchronous([DEST], True)  # commandlet starts with an unscanned registry

for clip, name in NAMES.items():
    old = f"{DEST}/SK_AvatarCC_Base_BoneRoot_human_{clip}"
    new = f"{DEST}/Animations/A_Avatar_{name}"
    if lib.does_asset_exist(new):
        if lib.does_asset_exist(old):
            lib.delete_asset(new)  # fresh re-import replaces the old renamed clip
        else:
            ue.log("AVATAR keep " + new)
            continue
    if not lib.does_asset_exist(old):
        raise RuntimeError("Missing clip " + old)
    if not lib.rename_asset(old, new):
        raise RuntimeError("Rename failed " + old)
    ue.log("AVATAR renamed " + new)

redirectors = [a.get_asset() for a in registry.get_assets_by_path(DEST, recursive=True)
               if a.asset_class_path.asset_name == "ObjectRedirector"]
if redirectors:
    ue.AssetToolsHelpers.get_asset_tools().fixup_referencers(redirectors)
ue.log("AVATAR redirectors fixed: %d" % len(redirectors))
