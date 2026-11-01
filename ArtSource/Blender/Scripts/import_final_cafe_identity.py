import unreal, json
from pathlib import Path
root=Path(unreal.Paths.project_dir())
exec(compile((root/'ArtSource/Blender/Scripts/import_final_product_assets.py').read_text().split('felt=texture',1)[0],'material_helpers','exec'))
tex=texture('T_V2_WovenCarpet',root/'ArtSource/Blender/Textures/T_V2_WovenCarpet.png',limit=512,srgb=True)
mat=new_material('M_V2_WovenCarpet')
s=node(mat,unreal.MaterialExpressionTextureSample,texture=tex)
mult=node(mat,unreal.MaterialExpressionMultiply);connect(s,'RGB',mult,'A');connect(color(mat,(.65,.65,.65)),'RGB',mult,'B')
prop(mult,'',mat,unreal.MaterialProperty.MP_BASE_COLOR)
prop(constant(mat,.94),'',mat,unreal.MaterialProperty.MP_ROUGHNESS)
prop(constant(mat,.12),'',mat,unreal.MaterialProperty.MP_SPECULAR)
save_material(mat)
task=unreal.AssetImportTask();task.filename=str(root/'ArtSource/Fonts/CormorantGaramond/CormorantGaramond-Bold.ttf')
task.destination_path='/Game/UI/V2/Fonts';task.destination_name='FF_V2_Brand'
task.automated=True;task.save=True;task.replace_existing=True
tools.import_asset_tasks([task])
face=unreal.load_asset('/Game/UI/V2/Fonts/FF_V2_Brand')
if not isinstance(face,unreal.FontFace):raise RuntimeError('Expected runtime FontFace')
face.set_editor_property('loading_policy',unreal.FontLoadingPolicy.INLINE)
unreal.EditorAssetLibrary.save_loaded_asset(face);report['assets'].append(face.get_path_name())
# Native BrandText constructs a runtime composite provider from this cooked face.
# UE 5.8 does not expose FTypefaceEntry to Python.
(out/'identity_assets.json').write_text(json.dumps(report,indent=2))
unreal.log('FINAL_CAFE_IDENTITY_PASS')
