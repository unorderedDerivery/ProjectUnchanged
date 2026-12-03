# Makes /Game/Unchanged/Art/Floor78/Materials/M_F7_ChalkWidget: the material floor 7's chalk letters are drawn with.
# The letters are widgets on the wall (AUnchangedVilla::LayChalk), and a widget's own material is unlit: they glowed in
# the dark like signs. This one is lit, so chalk is as bright as the wall it is on. It takes the parameters a widget
# component sets on its material (SlateUI, TintColorAndOpacity, OpacityFromTexture, BackColor).
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import unreal

DEST = "/Game/Unchanged/Art/Floor78/Materials"
NAME = "M_F7_ChalkWidget"
lib = unreal.MaterialEditingLibrary
path = DEST + "/" + NAME
if unreal.EditorAssetLibrary.does_asset_exist(path):
    unreal.EditorAssetLibrary.delete_asset(path)
mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset(NAME, DEST, unreal.Material, unreal.MaterialFactoryNew())
mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
mat.set_editor_property("opacity_mask_clip_value", 0.35)

tex = lib.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0)
tex.set_editor_property("parameter_name", "SlateUI")
tex.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
tint = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 300)
tint.set_editor_property("parameter_name", "TintColorAndOpacity")
tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
for name, value, y in (("OpacityFromTexture", 1.0, 500),):
    p = lib.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, -700, y)
    p.set_editor_property("parameter_name", name)
    p.set_editor_property("default_value", value)
back = lib.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -700, 650)
back.set_editor_property("parameter_name", "BackColor")
back.set_editor_property("default_value", unreal.LinearColor(0, 0, 0, 0))

color = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 0)
lib.connect_material_expressions(tex, "RGB", color, "A")
lib.connect_material_expressions(tint, "RGB", color, "B")
alpha = lib.create_material_expression(mat, unreal.MaterialExpressionMultiply, -350, 250)
lib.connect_material_expressions(tex, "A", alpha, "A")
lib.connect_material_expressions(tint, "A", alpha, "B")
rough = lib.create_material_expression(mat, unreal.MaterialExpressionConstant, -350, 450)
rough.set_editor_property("r", 0.95)

lib.connect_material_property(color, "", unreal.MaterialProperty.MP_BASE_COLOR)
lib.connect_material_property(alpha, "", unreal.MaterialProperty.MP_OPACITY_MASK)
lib.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
lib.recompile_material(mat)
unreal.log_warning("CHALKMAT saved=%s" % unreal.EditorAssetLibrary.save_loaded_asset(mat, False))
