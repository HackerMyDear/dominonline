"""Create only a warm woven-carpet variant; preserve all existing art assets.

Run in an Unreal Editor session or standalone Editor Python commandlet; this
asset-only script has no dependency on the palette C++ build. It duplicates
the authored carpet material, reuses its one existing texture sample,
and remaps green-dominant motifs to luminance-matched walnut in the shader.
No image editing, texture import, mesh import or original material save occurs.
"""

import hashlib
import json
from pathlib import Path

import unreal


SOURCE = "/Game/Art/V2/Materials/M_V2_WovenCarpet"
TEXTURE = "/Game/Art/V2/Materials/Textures/T_V2_WovenCarpet"
DESTINATION = "/Game/Art/V2/Palette/M_V2_WarmWovenCarpet"
MARKER = "DominonlineWarmPalette/"
api = unreal.MaterialEditingLibrary
library = unreal.EditorAssetLibrary
root = Path(unreal.Paths.project_dir())


def asset_file(package):
    if not package.startswith("/Game/"):
        raise RuntimeError("Expected a project asset: " + package)
    return root / "Content" / (package[len("/Game/"):] + ".uasset")


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


protected = {str(asset_file(package)): digest(asset_file(package))
             for package in (SOURCE, TEXTURE)}
source = unreal.load_asset(SOURCE)
if not isinstance(source, unreal.Material):
    raise RuntimeError("Expected the original woven-carpet material")


def graph_parts(material):
    expressions = list(api.get_material_expressions(material))
    samples = [node for node in expressions
               if isinstance(node, unreal.MaterialExpressionTextureSample)]
    colors = [node for node in expressions
              if isinstance(node, unreal.MaterialExpressionVectorParameter)
              and str(node.get_editor_property("parameter_name")) == "Color"]
    output = api.get_material_property_input_node(
        material, unreal.MaterialProperty.MP_BASE_COLOR)
    if len(samples) != 1 or len(colors) != 1 or not isinstance(output, unreal.MaterialExpressionMultiply):
        raise RuntimeError("Unexpected carpet graph; no broad graph replacement is permitted")
    texture = samples[0].get_editor_property("texture")
    if not texture or texture.get_path_name().split(".")[0] != TEXTURE:
        raise RuntimeError("The carpet graph must retain its original woven texture")
    return expressions, samples[0], colors[0], output


source_expressions, source_sample, source_color, source_output = graph_parts(source)
source_inputs = list(api.get_inputs_for_material_expression(source, source_output))
if len(source_inputs) != 2 or source_inputs[0] != source_sample or source_inputs[1] != source_color:
    raise RuntimeError("Expected the authored texture RGB × Color graph; original left untouched")

# Verify the actual source before creating or changing the one new palette asset.
if library.does_asset_exist(DESTINATION):
    material = unreal.load_asset(DESTINATION)
else:
    library.make_directory("/Game/Art/V2/Palette")
    material = library.duplicate_asset(SOURCE, DESTINATION)
if not isinstance(material, unreal.Material):
    raise RuntimeError("Could not create the isolated warm carpet material")
expressions, sample, color, output = graph_parts(material)
existing = {}
for expression in expressions:
    description = expression.get_editor_property("desc")
    if description.startswith(MARKER):
        if description in existing:
            raise RuntimeError("Duplicate warm-palette node marker")
        existing[description] = expression


def node(label, kind, **properties):
    marker = MARKER + label
    expression = existing.get(marker)
    if expression is not None and not isinstance(expression, kind):
        raise RuntimeError("Warm-palette node type changed: " + label)
    if expression is None:
        expression = api.create_material_expression(material, kind, -900, 100 * len(existing))
        if expression is None:
            raise RuntimeError("Could not create warm-palette node: " + label)
        expression.set_editor_property("desc", marker)
        existing[marker] = expression
    for key, value in properties.items():
        expression.set_editor_property(key, value)
    return expression


def connect(source_node, source_pin, target_node, target_pin):
    if not api.connect_material_expressions(source_node, source_pin, target_node, target_pin):
        raise RuntimeError("Material connection failed: " + source_pin + " → " + target_pin)


# A relative channel mask works at dark textile luminance without turning the
# cream, brass or burgundy motifs into a flat tint. Epsilon keeps black safe.
difference = node("GreenMinusRed", unreal.MaterialExpressionSubtract)
connect(sample, "G", difference, "A")
connect(sample, "R", difference, "B")
channel_sum = node("GreenPlusRed", unreal.MaterialExpressionAdd)
connect(sample, "G", channel_sum, "A")
connect(sample, "R", channel_sum, "B")
safe_sum = node("SafeChannelSum", unreal.MaterialExpressionAdd, const_b=0.0001)
connect(channel_sum, "", safe_sum, "A")
ratio = node("RelativeGreen", unreal.MaterialExpressionDivide)
connect(difference, "", ratio, "A")
connect(safe_sum, "", ratio, "B")
gain = node("GreenMaskGain", unreal.MaterialExpressionMultiply, const_b=2.0)
connect(ratio, "", gain, "A")
mask = node("GreenMask", unreal.MaterialExpressionSaturate)
connect(gain, "", mask, "")

# Rec.709 luminance retains each texel's weave and brightness. Normalize the
# walnut RGB ratio so its weighted luminance is exactly one.
weights = node("LuminanceWeights", unreal.MaterialExpressionConstant3Vector,
               constant=unreal.LinearColor(0.2126, 0.7152, 0.0722, 1))
luminance = node("WovenLuminance", unreal.MaterialExpressionDotProduct)
connect(sample, "RGB", luminance, "A")
connect(weights, "", luminance, "B")
walnut = (0.30, 0.23, 0.16)
walnut_luminance = sum(value * weight for value, weight in zip(walnut, (0.2126, 0.7152, 0.0722)))
walnut_ratio = node("WalnutRatio", unreal.MaterialExpressionConstant3Vector,
                    constant=unreal.LinearColor(*(value / walnut_luminance for value in walnut), 1))
warm = node("WarmWovenMotifs", unreal.MaterialExpressionMultiply)
connect(luminance, "", warm, "A")
connect(walnut_ratio, "", warm, "B")
remap = node("WarmMotifRemap", unreal.MaterialExpressionLinearInterpolate)
connect(sample, "RGB", remap, "A")
connect(warm, "", remap, "B")
connect(mask, "", remap, "Alpha")
connect(remap, "", output, "A")
# Color, roughness, specular and every other authored property remain inherited
# from the original duplicate. No second texture sample is introduced.
api.recompile_material(material)
if not library.save_loaded_asset(material):
    raise RuntimeError("Could not save the warm carpet variant")

final_expressions = list(api.get_material_expressions(material))
sample_count = sum(isinstance(expression, unreal.MaterialExpressionTextureSample)
                   for expression in final_expressions)
if sample_count != 1:
    raise RuntimeError("Warm carpet variant must retain exactly one texture sample")
unchanged = all(digest(Path(path)) == before for path, before in protected.items())
if not unchanged:
    raise RuntimeError("Original carpet preservation check failed")
report = {
    "new_asset": DESTINATION,
    "original_material": SOURCE,
    "reused_texture": TEXTURE,
    "original_files_unchanged": unchanged,
    "texture_sample_count": sample_count,
    "new_static_alu_nodes": len(existing),
    "source_graph": [expression.get_class().get_name() for expression in source_expressions],
    "protected_sha256": protected,
}
report_directory = root / "Saved" / "PaletteValidation"
report_directory.mkdir(parents=True, exist_ok=True)
(report_directory / "EnvironmentMaterial.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
unreal.log("DOMINONLINE_WARM_CARPET_READY " + json.dumps(report))
