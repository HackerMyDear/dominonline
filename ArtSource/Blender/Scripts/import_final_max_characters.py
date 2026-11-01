"""Coordinated full-editor import of FinalMax character meshes and five clips.

Uses the audited named-slot/imported-normal/LOD contract, never changes rest
skeletons, and retains .42/.65/.9 s play and 2.2 s shuffle presentation timings.
Root executes this in its one fully initialized Unreal Editor Python session.
"""
import unreal, json
from pathlib import Path

ROOT=Path(unreal.Paths.project_dir())
source=(ROOT/'ArtSource/Blender/Scripts/import_heavy_visual_characters.py').read_text()
source=source.replace('Characters/HeavyVisualPass','Characters/FinalMax')
source=source.replace('Saved/Validation/HeavyVisualPass','Saved/Validation/FinalMaxVisual')
source=source.replace('T_Heavy_','T_FinalMax_')
source=source.replace('HEAVY_VISUAL_CHARACTERS_IMPORT_PASS','FINAL_MAX_CHARACTER_MESH_IMPORT_PASS')
source=source.replace('heavy_character_import_assets.json','final_max_character_import_assets.json')
source=source.replace('vector(mat, .52, .28, .18)','vector(mat, .43, .285, .225)')
source=source.replace("colour = binary(mat, unreal.MaterialExpressionMultiply, neck, '', vertex, '')", """desaturated = node(mat, unreal.MaterialExpressionDesaturation)
    connect(neck, '', desaturated, '')
    connect(constant(mat, .18), '', desaturated, 'Fraction')
    colour = binary(mat, unreal.MaterialExpressionMultiply, desaturated, '', vertex, '')""")
source=source.replace('constant(mat, .24)','constant(mat, .18)')
source=source.replace('constant(mat, .44)','constant(mat, .20)')
source=source.replace('constant(eyes, .27)','constant(eyes, .31)')
source=source.replace("'animations_changed': False", "'animations_changed': True")
exec(compile(source,'audited_final_max_character_import','exec'),globals())

# Clothing retains the authored vest/cardigan vertex regions and avoids broad
# white highlights. Only the existing tiny weave texture is sampled.
weave=unreal.load_asset('/Game/Art/V2/Materials/Textures/T_V2_FeltWeave')
if not weave:raise RuntimeError('Approved existing weave texture missing')
for name,roughness,tiling in [('Upper',.89,20),('Lower',.90,18)]:
    mat=material('M_V2_Identity_'+name)
    vertex=node(mat,unreal.MaterialExpressionVertexColor)
    fabric=sample(mat,weave)
    uv=next((e for e in api.get_material_expressions(mat) if isinstance(e,unreal.MaterialExpressionTextureCoordinate)),None)
    if uv:
        uv.set_editor_property('u_tiling',tiling);uv.set_editor_property('v_tiling',tiling)
    detail=binary(mat,unreal.MaterialExpressionMultiply,fabric,'R',constant(mat,.16),'')
    detail=binary(mat,unreal.MaterialExpressionAdd,detail,'',constant(mat,.84),'')
    colour=binary(mat,unreal.MaterialExpressionMultiply,vertex,'',parameter(mat),'RGB')
    colour=binary(mat,unreal.MaterialExpressionMultiply,colour,'',detail,'')
    prop(colour,'',mat,unreal.MaterialProperty.MP_BASE_COLOR)
    prop(constant(mat,roughness),'',mat,unreal.MaterialProperty.MP_ROUGHNESS)
    prop(constant(mat,.12),'',mat,unreal.MaterialProperty.MP_SPECULAR)
    save(mat)

for clip,expected_duration in [('Idle_Young',6.7),('Idle_Mature',7.3),('Idle_Elder',8.1),('PlayDomino',.9),('Shuffle',2.2)]:
    name='A_V2_'+clip
    options=unreal.FbxImportUI()
    options.automated_import_should_detect_type=False
    options.mesh_type_to_import=unreal.FBXImportType.FBXIT_ANIMATION
    options.import_mesh=False;options.import_animations=True
    options.import_materials=False;options.import_textures=False;options.skeleton=skeleton
    options.anim_sequence_import_data.set_editor_property('animation_length',unreal.FBXAnimationLengthImportType.FBXALIT_EXPORTED_TIME)
    task=unreal.AssetImportTask()
    task.filename=str(SOURCE/(name+'.fbx'))
    task.destination_path=CHAR+'/Animations';task.destination_name=name
    task.automated=True;task.replace_existing=True;task.save=True;task.options=options
    tools.import_asset_tasks([task])
    anim=unreal.load_asset(CHAR+'/Animations/'+name)
    if not anim or anim.get_editor_property('skeleton')!=skeleton:raise RuntimeError('Compatible FinalMax animation required '+name)
    if abs(anim.get_play_length()-expected_duration)>.035:raise RuntimeError('FinalMax clip duration mismatch '+name)
    unreal.EditorAssetLibrary.save_loaded_asset(anim)
    report['assets'].append(anim.get_path_name())
report['assets']=list(dict.fromkeys(report['assets']))
report['animations']=['A_V2_'+name for name in ('Idle_Young','Idle_Mature','Idle_Elder','PlayDomino','Shuffle')]
report['opaque_material_slots']=5
report['skin_specular']=.18
report['skin_normal_strength']=.20
report['skin_desaturation']=.18
report['timing_seconds']={'release':.42,'reveal':.65,'play':.9,'shuffle':2.2}
(OUT/'final_max_character_import_assets.json').write_text(json.dumps(report,indent=2))
unreal.log('FINAL_MAX_CHARACTERS_IMPORT_PASS '+json.dumps(report))
