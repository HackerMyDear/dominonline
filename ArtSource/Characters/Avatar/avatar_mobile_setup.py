import unreal
ROOT = '/Game/Art/V2/Characters/Avatar'
assets = unreal.EditorAssetLibrary
unreal.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([ROOT], True)
mesh = assets.load_asset(ROOT + '/SK_Avatar')
if not mesh: raise RuntimeError('Missing avatar mesh')
for name in ('BaseColor', 'Normal', 'Roughness', 'Metallic'):
    texture = assets.load_asset(ROOT + '/Textures/T_Avatar_' + name)
    if not texture: raise RuntimeError('Missing avatar texture ' + name)
    texture.set_editor_property('lod_group', unreal.TextureGroup.TEXTUREGROUP_PROJECT01)
    assets.save_loaded_asset(texture, False)
settings = assets.load_asset(ROOT + '/LOD_Avatar') if assets.does_asset_exist(ROOT + '/LOD_Avatar') else None
if not settings:
    factory = unreal.DataAssetFactory()
    factory.set_editor_property('data_asset_class', unreal.SkeletalMeshLODSettings)
    settings = unreal.AssetToolsHelpers.get_asset_tools().create_asset('LOD_Avatar', ROOT, unreal.SkeletalMeshLODSettings, factory)
groups = []
for ratio, screen in ((1.0, 1.0), (0.5, 0.45), (0.25, 0.2)):
    group = unreal.SkeletalMeshLODGroupSettings()
    group.set_editor_property('screen_size', unreal.PerPlatformFloat(default=screen))
    reduction = group.get_editor_property('reduction_settings')
    reduction.set_editor_property('num_of_triangles_percentage', ratio)
    reduction.set_editor_property('num_of_vert_percentage', ratio)
    group.set_editor_property('reduction_settings', reduction)
    groups.append(group)
settings.set_editor_property('lod_groups', groups)
assets.save_loaded_asset(settings, False)
mesh.set_editor_property('lod_settings', settings)
skeletal = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem)
if not skeletal.regenerate_lod(mesh, 3, True, True): raise RuntimeError('Avatar LOD generation failed')
assets.save_loaded_asset(mesh, False)
unreal.log('AVATAR_MOBILE lods=%d vertices=%s' % (skeletal.get_lod_count(mesh), [skeletal.get_num_verts(mesh, i) for i in range(skeletal.get_lod_count(mesh))]))