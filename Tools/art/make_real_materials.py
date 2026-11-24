# Photo materials from the CC0 textures in Tools/art/textures (fetch_textures.py).
# Textures go to /Game/Unchanged/Art/Textures; the masters project them by world position, because the greybox boxes
# and the Blender parts have stretched UVs:
#   M_RealWall     plastered wall above 105cm, peeling paint below (desaturated and tinted), trim line, damp at the floor
#   M_RealFloor    dirty tiles from above
#   M_RealSurface  every part; untextured until an instance sets TextureAmount, so flyers and neon stay as they were
# The old M_Unchanged* masters' instances are re-parented here, and the code points at these.
# Editor closed:  UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import glob
import os
import unreal

SRC = os.path.join(os.path.dirname(os.path.abspath(__file__)), "textures")
TEX = "/Game/Unchanged/Art/Textures"
DIR = "/Game/Unchanged/Art/Materials"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary

WORLD_TEX = unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions01/Texturing/WorldAlignedTexture")
WORLD_NOR = unreal.load_asset("/Engine/Functions/Engine_MaterialFunctions01/Texturing/WorldAlignedNormal")
WHITE = unreal.load_asset("/Engine/EngineResources/WhiteSquareTexture")
FLAT = unreal.load_asset("/Engine/EngineMaterials/FlatNormal")

# --- textures ---
tasks = []
for path in sorted(glob.glob(os.path.join(SRC, "*", "*.jpg"))):
    name = "T_" + os.path.splitext(os.path.basename(path))[0]
    if eal.does_asset_exist(TEX + "/" + name):
        continue
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = TEX
    t.destination_name = name
    t.replace_existing = True
    t.automated = True
    t.save = False
    tasks.append(t)
tools.import_asset_tasks(tasks)
for asset in eal.list_assets(TEX, recursive=False):
    tex = unreal.load_asset(asset)
    if not isinstance(tex, unreal.Texture2D):
        continue
    n = tex.get_name()
    if "_nor_dx_" in n:
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
        tex.set_editor_property("srgb", False)
    elif "_arm_" in n:
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
        tex.set_editor_property("srgb", False)
    eal.save_loaded_asset(tex, False)


def texture(asset, kind):
    res = "2k" if asset in ("plastered_wall_04", "peeling_painted_wall", "dirty_tiles") else "1k"
    return unreal.load_asset("%s/T_%s_%s_%s" % (TEX, asset, kind, res))


# --- graph helpers ---
class Graph:
    def __init__(self, material):
        self.m = material
        self.x = -2000

    def node(self, cls, **props):
        e = mel.create_material_expression(self.m, cls, self.x, 0)
        self.x += 40
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def wire(self, src, dst, pin="", out=""):
        if not mel.connect_material_expressions(src, out, dst, pin):
            raise RuntimeError("could not wire %s.%s -> %s.%s" % (src.get_name(), out, dst.get_name(), pin))

    def scalar(self, name, value):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def vector(self, name, rgb):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))

    def const(self, value):
        return self.node(unreal.MaterialExpressionConstant, r=value)

    def const3(self, rgb):
        return self.node(unreal.MaterialExpressionConstant3Vector, constant=unreal.LinearColor(rgb[0], rgb[1], rgb[2], 1.0))

    def op(self, cls, a, b, a_out="", b_out=""):
        e = self.node(cls)
        self.wire(a, e, "A", a_out)
        self.wire(b, e, "B", b_out)
        return e

    def mul(self, a, b, a_out="", b_out=""):
        return self.op(unreal.MaterialExpressionMultiply, a, b, a_out, b_out)

    def add(self, a, b):
        return self.op(unreal.MaterialExpressionAdd, a, b)

    def sub(self, a, b):
        return self.op(unreal.MaterialExpressionSubtract, a, b)

    def div(self, a, b):
        return self.op(unreal.MaterialExpressionDivide, a, b)

    def lerp(self, a, b, alpha, a_out="", b_out=""):
        e = self.node(unreal.MaterialExpressionLinearInterpolate)
        self.wire(a, e, "A", a_out)
        self.wire(b, e, "B", b_out)
        self.wire(alpha, e, "Alpha")
        return e

    def one(self, cls, src, out="", **props):
        e = self.node(cls, **props)
        self.wire(src, e, "", out)
        return e

    def mask(self, src, channel, out=""):
        flags = {c: c == channel for c in "rgba"}
        return self.one(unreal.MaterialExpressionComponentMask, src, out, r=flags["r"], g=flags["g"], b=flags["b"], a=flags["a"])

    def iff(self, a, b, greater, less):
        e = self.node(unreal.MaterialExpressionIf)
        self.wire(a, e, "A")
        self.wire(b, e, "B")
        self.wire(greater, e, "A > B")
        self.wire(less, e, "A < B")
        self.wire(less, e, "A == B")
        return e

    def tex_object(self, name, default):
        return self.node(unreal.MaterialExpressionTextureObjectParameter, parameter_name=name, texture=default)

    def world_texture(self, tex_obj, size, normal=False):
        """returns (node, output name) of a world-projected sample on all three axes"""
        e = self.node(unreal.MaterialExpressionMaterialFunctionCall)
        e.set_editor_property("material_function", WORLD_NOR if normal else WORLD_TEX)
        self.wire(tex_obj, e, "TextureObject")
        self.wire(size, e, "TextureSize")
        return e, "XYZ Texture"

    def noise(self, scale, levels=4):
        return self.node(unreal.MaterialExpressionNoise, scale=scale, levels=levels, output_min=0.0, output_max=1.0, quality=1)

    def out(self, src, prop, src_out=""):
        if not mel.connect_material_property(src, src_out, prop):
            raise RuntimeError("could not wire to %s" % prop)


def new_material(name):
    path = DIR + "/" + name
    if eal.does_asset_exist(path):
        return None
    return tools.create_asset(name, DIR, unreal.Material, unreal.MaterialFactoryNew())


def grime_rim(g, color, rough, grime_default):
    """world-space stains on top of the photo, and the soft blue rim that keeps the anime edge"""
    blotch = g.noise(0.0045, 5)
    speck = g.noise(0.06, 3)
    stain = g.one(unreal.MaterialExpressionSaturate, g.mul(g.mul(blotch, speck), g.const(2.2)))
    amount = g.mul(stain, g.scalar("GrimeAmount", grime_default))
    color = g.lerp(color, g.vector("GrimeColor", (0.07, 0.06, 0.05)), amount)
    rough = g.one(unreal.MaterialExpressionSaturate, g.add(rough, g.mul(amount, g.const(0.2))))
    rim = g.mul(g.mul(g.node(unreal.MaterialExpressionFresnel, exponent=4.0), g.vector("RimColor", (0.55, 0.72, 0.95))), g.scalar("RimAmount", 0.08))
    glow = g.mul(g.vector("EmissiveColor", (1.0, 1.0, 1.0)), g.scalar("EmissiveStrength", 0.0))
    return color, rough, g.add(rim, glow)


def finish(g, color, rough, emissive, normal, normal_out="", metallic=None, ao=None):
    g.out(color, unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(rough, unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(emissive, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    g.out(normal, unreal.MaterialProperty.MP_NORMAL, normal_out)
    if metallic is not None:
        g.out(metallic, unreal.MaterialProperty.MP_METALLIC)
    if ao is not None:
        g.out(ao, unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    mel.layout_material_expressions(g.m)
    mel.recompile_material(g.m)
    eal.save_loaded_asset(g.m, False)


# --- M_RealSurface ---
m = new_material("M_RealSurface")
if m:
    g = Graph(m)
    size = g.vector("TexSize", (200.0, 200.0, 200.0))
    amount = g.scalar("TextureAmount", 0.0)
    albedo, albedo_out = g.world_texture(g.tex_object("Albedo", WHITE), size)
    arm, arm_out = g.world_texture(g.tex_object("ARM", WHITE), size)
    nor, nor_out = g.world_texture(g.tex_object("Normal", FLAT), size, normal=True)
    color = g.vector("Color", (0.6, 0.6, 0.6))
    # ColorOnPhoto 1 lets a part's own colour (the doors' MID "Color") tint the photo too
    photo_tint = g.mul(g.vector("Tint", (1.0, 1.0, 1.0)), g.lerp(g.const3((1.0, 1.0, 1.0)), color, g.scalar("ColorOnPhoto", 0.0)))
    photo = g.mul(g.mul(albedo, photo_tint, albedo_out), g.scalar("Brightness", 1.0))
    base = g.lerp(color, photo, amount)
    rough = g.lerp(g.scalar("Roughness", 0.6), g.mul(g.mask(arm, "g", arm_out), g.scalar("RoughnessScale", 1.0)), amount)
    metal = g.lerp(g.scalar("Metallic", 0.0), g.mask(arm, "b", arm_out), g.mul(amount, g.scalar("UseTextureMetal", 0.0)))
    ao = g.lerp(g.const(1.0), g.mask(arm, "r", arm_out), amount)
    normal = g.lerp(g.const3((0.0, 0.0, 1.0)), nor, amount, b_out=nor_out)
    base, rough, emissive = grime_rim(g, base, rough, 0.2)
    finish(g, base, rough, emissive, normal, metallic=metal, ao=ao)

# --- M_RealWall ---
m = new_material("M_RealWall")
if m:
    g = Graph(m)
    up_albedo, up_out = g.world_texture(g.tex_object("UpperAlbedo", texture("plastered_wall_04", "diff")), g.vector("UpperSize", (320.0, 320.0, 320.0)))
    up_arm, up_arm_out = g.world_texture(g.tex_object("UpperARM", texture("plastered_wall_04", "arm")), g.vector("UpperSize2", (320.0, 320.0, 320.0)))
    up_nor, up_nor_out = g.world_texture(g.tex_object("UpperNormal", texture("plastered_wall_04", "nor_dx")), g.vector("UpperSize3", (320.0, 320.0, 320.0)), normal=True)
    lo_albedo, lo_out = g.world_texture(g.tex_object("LowerAlbedo", texture("peeling_painted_wall", "diff")), g.vector("LowerSize", (180.0, 180.0, 180.0)))
    lo_arm, lo_arm_out = g.world_texture(g.tex_object("LowerARM", texture("peeling_painted_wall", "arm")), g.vector("LowerSize2", (180.0, 180.0, 180.0)))
    lo_nor, lo_nor_out = g.world_texture(g.tex_object("LowerNormal", texture("peeling_painted_wall", "nor_dx")), g.vector("LowerSize3", (180.0, 180.0, 180.0)), normal=True)

    upper = g.mul(up_albedo, g.vector("UpperTint", (0.95, 0.9, 0.78)), up_out)
    # the pink peeling paint becomes the dark green-grey of an old corridor
    grey = g.one(unreal.MaterialExpressionDesaturation, lo_albedo, lo_out)
    lower = g.mul(g.mul(grey, g.vector("LowerColor", (0.22, 0.32, 0.27))), g.const(2.0))

    z = g.mask(g.node(unreal.MaterialExpressionWorldPosition), "b")
    storey = g.scalar("StoreyHeight", 260.0)
    h = g.mul(g.one(unreal.MaterialExpressionFrac, g.div(z, storey)), storey)
    band = g.scalar("BandHeight", 105.0)
    is_upper = g.iff(h, band, g.const(1.0), g.const(0.0))
    color = g.lerp(lower, upper, is_upper)
    half = g.const(2.5)
    is_trim = g.mul(g.iff(h, g.add(band, half), g.const(0.0), g.const(1.0)), g.iff(h, g.sub(band, half), g.const(1.0), g.const(0.0)))
    color = g.lerp(color, g.vector("TrimColor", (0.06, 0.08, 0.07)), is_trim)
    low = g.one(unreal.MaterialExpressionSaturate, g.div(g.sub(g.const(30.0), h), g.const(30.0)))
    color = g.lerp(color, g.vector("DampColor", (0.04, 0.04, 0.035)), g.mul(low, g.const(0.5)))

    rough = g.lerp(g.mask(lo_arm, "g", lo_arm_out), g.mask(up_arm, "g", up_arm_out), is_upper)
    ao = g.lerp(g.mask(lo_arm, "r", lo_arm_out), g.mask(up_arm, "r", up_arm_out), is_upper)
    normal = g.lerp(lo_nor, up_nor, is_upper, a_out=lo_nor_out, b_out=up_nor_out)
    color, rough, emissive = grime_rim(g, color, rough, 0.3)
    finish(g, color, rough, emissive, normal, ao=ao)

# --- M_RealFloor ---
m = new_material("M_RealFloor")
if m:
    g = Graph(m)
    size = g.vector("TexSize", (226.0, 226.0, 226.0))
    albedo, albedo_out = g.world_texture(g.tex_object("Albedo", texture("dirty_tiles", "diff")), size)
    arm, arm_out = g.world_texture(g.tex_object("ARM", texture("dirty_tiles", "arm")), g.vector("TexSize2", (226.0, 226.0, 226.0)))
    nor, nor_out = g.world_texture(g.tex_object("Normal", texture("dirty_tiles", "nor_dx")), g.vector("TexSize3", (226.0, 226.0, 226.0)), normal=True)
    # a little of the terracotta's saturation taken out so the neon and door light carry the colour
    color = g.lerp(albedo, g.one(unreal.MaterialExpressionDesaturation, albedo, albedo_out), g.scalar("Desaturate", 0.35), a_out=albedo_out)
    color = g.mul(color, g.scalar("Brightness", 1.1))
    rough = g.mask(arm, "g", arm_out)
    ao = g.mask(arm, "r", arm_out)
    color, rough, emissive = grime_rim(g, color, rough, 0.25)
    finish(g, color, rough, emissive, nor, normal_out=nor_out, ao=ao)

# --- instances: re-parent and give the solid parts their photos ---
SURFACE = unreal.load_asset(DIR + "/M_RealSurface")
PHOTOS = {
    # instance: texture asset, size cm, tint, brightness, roughness scale, use texture metal
    "MI_Steel": ("metal_plate_02", 120.0, (0.85, 0.87, 0.9), 1.3, 0.8, 1.0),
    "MI_SteelDark": ("metal_plate_02", 120.0, (0.35, 0.36, 0.38), 1.0, 1.0, 1.0),
    "MI_Aluminum": ("metal_plate_02", 150.0, (0.9, 0.9, 0.92), 1.2, 0.9, 1.0),
    "MI_Wood": ("fine_grained_wood", 60.0, (1.0, 0.85, 0.7), 1.0, 1.0, 0.0),
    "MI_WoodDark": ("fine_grained_wood", 60.0, (0.45, 0.32, 0.22), 1.0, 1.0, 0.0),
    "MI_Mailbox": ("green_metal_rust", 100.0, (1.0, 1.0, 1.0), 1.0, 1.0, 1.0),
    "MI_Laminate": ("plastered_wall_04", 120.0, (0.95, 0.93, 0.86), 1.2, 0.7, 0.0),
}
for asset in eal.list_assets(DIR, recursive=False):
    mi = unreal.load_asset(asset)
    if not isinstance(mi, unreal.MaterialInstanceConstant):
        continue
    mel.set_material_instance_parent(mi, SURFACE)
    look = PHOTOS.get(mi.get_name())
    if look:
        tex, size, tint, bright, rough, metal = look
        mel.set_material_instance_texture_parameter_value(mi, "Albedo", texture(tex, "diff"))
        mel.set_material_instance_texture_parameter_value(mi, "ARM", texture(tex, "arm"))
        mel.set_material_instance_texture_parameter_value(mi, "Normal", texture(tex, "nor_dx"))
        mel.set_material_instance_vector_parameter_value(mi, "TexSize", unreal.LinearColor(size, size, size, 1.0))
        mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(tint[0], tint[1], tint[2], 1.0))
        mel.set_material_instance_scalar_parameter_value(mi, "Brightness", bright)
        mel.set_material_instance_scalar_parameter_value(mi, "RoughnessScale", rough)
        mel.set_material_instance_scalar_parameter_value(mi, "UseTextureMetal", metal)
        mel.set_material_instance_scalar_parameter_value(mi, "TextureAmount", 1.0)
    eal.save_loaded_asset(mi, False)
    unreal.log_warning("REAL %s textured=%s" % (mi.get_name(), bool(look)))

# the doors and other greybox parts get the painted metal through their own instance, made here for the code to use
path = DIR + "/MI_PaintedMetal"
mi = unreal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset("MI_PaintedMetal", DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
mel.set_material_instance_parent(mi, SURFACE)
mel.set_material_instance_texture_parameter_value(mi, "Albedo", texture("rusty_painted_metal", "diff"))
mel.set_material_instance_texture_parameter_value(mi, "ARM", texture("rusty_painted_metal", "arm"))
mel.set_material_instance_texture_parameter_value(mi, "Normal", texture("rusty_painted_metal", "nor_dx"))
mel.set_material_instance_vector_parameter_value(mi, "TexSize", unreal.LinearColor(150.0, 150.0, 150.0, 1.0))
mel.set_material_instance_scalar_parameter_value(mi, "TextureAmount", 1.0)
mel.set_material_instance_scalar_parameter_value(mi, "ColorOnPhoto", 1.0)
mel.set_material_instance_scalar_parameter_value(mi, "Brightness", 2.2)
mel.set_material_instance_scalar_parameter_value(mi, "UseTextureMetal", 0.0)
eal.save_loaded_asset(mi, False)
unreal.log_warning("REAL DONE")
