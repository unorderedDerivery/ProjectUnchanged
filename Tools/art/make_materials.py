# Builds the game's look in materials: real-world surfaces with grime, a soft anime rim light, and two-tone Korean villa walls.
#   M_UnchangedSurface  every prop and greybox part; parameter "Color" so the existing tints keep working
#   M_UnchangedWall     two-tone corridor paint by height within a storey (260cm), a trim line, grime low on the wall
#   M_UnchangedFloor    worn 40cm tiles with grout and stains
# Then instances for the modelled meshes' materials, assigned to their slots.
# Editor closed:  UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import os
import unreal

# the masters are only built when missing; clearing an existing graph in the commandlet trips an engine assert.
# Set UNCHANGED_REBUILD_MASTERS=1 after deleting the three M_Unchanged* assets to build them again.
REBUILD = os.environ.get("UNCHANGED_REBUILD_MASTERS") == "1"

DIR = "/Game/Unchanged/Art/Materials"
ART = "/Game/Unchanged/Art"
tools = unreal.AssetToolsHelpers.get_asset_tools()
mel = unreal.MaterialEditingLibrary
eal = unreal.EditorAssetLibrary


def fresh_material(name):
    """A new empty material, or None when it already exists and should be left alone"""
    path = DIR + "/" + name
    if eal.does_asset_exist(path):
        return None
    return tools.create_asset(name, DIR, unreal.Material, unreal.MaterialFactoryNew())


class Graph:
    def __init__(self, material):
        self.m = material
        self.x = -1600

    def node(self, cls, **props):
        e = mel.create_material_expression(self.m, cls, self.x, 0)
        self.x += 40
        for k, v in props.items():
            e.set_editor_property(k, v)
        return e

    def scalar(self, name, value):
        return self.node(unreal.MaterialExpressionScalarParameter, parameter_name=name, default_value=value)

    def vector(self, name, rgb):
        return self.node(unreal.MaterialExpressionVectorParameter, parameter_name=name, default_value=unreal.LinearColor(*rgb, 1.0))

    def const(self, value):
        return self.node(unreal.MaterialExpressionConstant, r=value)

    def wire(self, src, dst, pin="", out=""):
        if not mel.connect_material_expressions(src, out, dst, pin):
            raise RuntimeError("could not wire %s -> %s.%s" % (src.get_name(), dst.get_name(), pin))

    def op(self, cls, a, b, **props):
        e = self.node(cls, **props)
        self.wire(a, e, "A")
        self.wire(b, e, "B")
        return e

    def mul(self, a, b):
        return self.op(unreal.MaterialExpressionMultiply, a, b)

    def add(self, a, b):
        return self.op(unreal.MaterialExpressionAdd, a, b)

    def lerp(self, a, b, alpha):
        e = self.node(unreal.MaterialExpressionLinearInterpolate)
        self.wire(a, e, "A")
        self.wire(b, e, "B")
        self.wire(alpha, e, "Alpha")
        return e

    def one(self, cls, src, **props):
        e = self.node(cls, **props)
        self.wire(src, e, "")
        return e

    def iff(self, a, b, greater, less, equal=None):
        e = self.node(unreal.MaterialExpressionIf)
        self.wire(a, e, "A")
        self.wire(b, e, "B")
        self.wire(greater, e, "A > B")
        self.wire(less, e, "A < B")
        self.wire(equal if equal is not None else less, e, "A == B")
        return e

    def noise(self, scale, levels=4):
        # unconnected position is the absolute world position, so stains stay put across parts and floors
        return self.node(unreal.MaterialExpressionNoise, scale=scale, levels=levels, output_min=0.0, output_max=1.0, quality=1)

    def out(self, src, prop):
        if not mel.connect_material_property(src, "", prop):
            raise RuntimeError("could not wire to %s" % prop)


def grime_and_rim(g, base, grime_default=0.35):
    """base colour with world-space stains, roughness variation and a soft rim; returns (colour, roughness, emissive)"""
    grime_color = g.vector("GrimeColor", (0.09, 0.075, 0.06))
    grime_amount = g.scalar("GrimeAmount", grime_default)
    blotch = g.noise(0.0045, 5)
    speck = g.noise(0.06, 3)
    stain = g.one(unreal.MaterialExpressionSaturate, g.mul(g.mul(blotch, speck), g.const(2.2)))
    color = g.lerp(base, grime_color, g.mul(stain, grime_amount))
    rough = g.add(g.scalar("Roughness", 0.6), g.mul(stain, g.const(0.25)))
    rim = g.mul(g.mul(g.node(unreal.MaterialExpressionFresnel, exponent=4.0), g.vector("RimColor", (0.55, 0.72, 0.95))), g.scalar("RimAmount", 0.12))
    glow = g.mul(g.vector("EmissiveColor", (1.0, 1.0, 1.0)), g.scalar("EmissiveStrength", 0.0))
    return color, rough, g.add(rim, glow)


def finish(m, color, rough, emissive, metallic=None):
    g = Graph(m)
    g.out(color, unreal.MaterialProperty.MP_BASE_COLOR)
    g.out(rough, unreal.MaterialProperty.MP_ROUGHNESS)
    g.out(emissive, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    if metallic is not None:
        g.out(metallic, unreal.MaterialProperty.MP_METALLIC)
    mel.layout_material_expressions(m)
    mel.recompile_material(m)
    eal.save_loaded_asset(m, False)


# --- props and greybox parts ---
m = fresh_material("M_UnchangedSurface")
if m:
    g = Graph(m)
    color, rough, emissive = grime_and_rim(g, g.vector("Color", (0.6, 0.6, 0.6)))
    finish(m, color, rough, emissive, g.scalar("Metallic", 0.0))

# --- corridor walls: lower band dark green-grey, upper cream, a trim line at 105cm, darker near the floor ---
m = fresh_material("M_UnchangedWall")
if m:
    g = Graph(m)
    z = g.one(unreal.MaterialExpressionComponentMask, g.node(unreal.MaterialExpressionWorldPosition), r=False, g=False, b=True, a=False)
    storey = g.scalar("StoreyHeight", 260.0)
    h = g.mul(g.one(unreal.MaterialExpressionFrac, g.op(unreal.MaterialExpressionDivide, z, storey)), storey)
    upper = g.vector("UpperColor", (0.62, 0.58, 0.47))
    lower = g.vector("LowerColor", (0.16, 0.22, 0.19))
    trim = g.vector("TrimColor", (0.07, 0.09, 0.08))
    band = g.scalar("BandHeight", 105.0)
    paint = g.iff(h, band, upper, lower)
    half = g.const(2.5)
    is_trim = g.mul(g.iff(h, g.add(band, half), g.const(0.0), g.const(1.0)), g.iff(h, g.op(unreal.MaterialExpressionSubtract, band, half), g.const(1.0), g.const(0.0)))
    paint = g.lerp(paint, trim, is_trim)
    # scuffs and damp collect near the floor
    low = g.one(unreal.MaterialExpressionSaturate, g.op(unreal.MaterialExpressionDivide, g.op(unreal.MaterialExpressionSubtract, g.const(30.0), h), g.const(30.0)))
    paint = g.lerp(paint, g.vector("DampColor", (0.05, 0.05, 0.04)), g.mul(low, g.const(0.55)))
    color, rough, emissive = grime_and_rim(g, paint, 0.45)
    finish(m, color, rough, emissive)

# --- floors: worn 40cm tiles, two tones, dark grout ---
m = fresh_material("M_UnchangedFloor")
if m:
    g = Graph(m)
    wp = g.node(unreal.MaterialExpressionWorldPosition)
    tile = g.scalar("TileSize", 40.0)
    x = g.op(unreal.MaterialExpressionDivide, g.one(unreal.MaterialExpressionComponentMask, wp, r=True, g=False, b=False, a=False), tile)
    y = g.op(unreal.MaterialExpressionDivide, g.one(unreal.MaterialExpressionComponentMask, wp, r=False, g=True, b=False, a=False), tile)
    fx = g.one(unreal.MaterialExpressionFrac, x)
    fy = g.one(unreal.MaterialExpressionFrac, y)
    grout_w = g.const(0.035)
    grout = g.one(unreal.MaterialExpressionSaturate, g.add(g.iff(fx, grout_w, g.const(0.0), g.const(1.0)), g.iff(fy, grout_w, g.const(0.0), g.const(1.0))))
    checker = g.one(unreal.MaterialExpressionFrac, g.op(unreal.MaterialExpressionDivide, g.add(g.one(unreal.MaterialExpressionFloor, x), g.one(unreal.MaterialExpressionFloor, y)), g.const(2.0)))
    tone = g.iff(checker, g.const(0.25), g.vector("TileB", (0.30, 0.29, 0.26)), g.vector("TileA", (0.40, 0.38, 0.34)))
    floor_color = g.lerp(tone, g.vector("GroutColor", (0.06, 0.06, 0.055)), grout)
    color, rough, emissive = grime_and_rim(g, floor_color, 0.5)
    finish(m, color, rough, emissive)

# --- instances for the modelled meshes ---
SURFACE = unreal.load_asset(DIR + "/M_UnchangedSurface")
LOOKS = {
    # imported material: colour, roughness, metallic, grime, emissive strength, rim
    "M_Steel": ((0.52, 0.54, 0.56), 0.32, 0.9, 0.25, 0.0, 0.18),
    "M_SteelDark": ((0.20, 0.21, 0.22), 0.45, 0.8, 0.3, 0.0, 0.12),
    "M_Rubber": ((0.04, 0.04, 0.04), 0.9, 0.0, 0.2, 0.0, 0.05),
    "M_LightPanel": ((0.95, 0.93, 0.86), 0.4, 0.0, 0.1, 6.0, 0.0),
    "M_Wood": ((0.36, 0.22, 0.12), 0.55, 0.0, 0.4, 0.0, 0.12),
    "M_WoodDark": ((0.15, 0.10, 0.06), 0.6, 0.0, 0.35, 0.0, 0.1),
    "M_Laminate": ((0.74, 0.71, 0.63), 0.4, 0.0, 0.35, 0.0, 0.12),
    "M_Glass": ((0.06, 0.10, 0.12), 0.05, 0.3, 0.15, 0.0, 0.35),
    "M_Aluminum": ((0.62, 0.63, 0.66), 0.35, 0.85, 0.3, 0.0, 0.2),
    "M_Mailbox": ((0.34, 0.40, 0.38), 0.5, 0.6, 0.45, 0.0, 0.15),
    "M_Slot": ((0.02, 0.02, 0.02), 0.8, 0.0, 0.1, 0.0, 0.0),
    "M_Fabric": ((0.20, 0.13, 0.15), 0.85, 0.0, 0.4, 0.0, 0.08),
    "M_Paper": ((0.86, 0.82, 0.70), 0.9, 0.0, 0.35, 0.0, 0.05),
    "M_Plastic": ((0.10, 0.10, 0.11), 0.45, 0.0, 0.3, 0.0, 0.15),
    "M_Amber": ((1.0, 0.55, 0.15), 0.4, 0.0, 0.0, 8.0, 0.0),
    # flyers: printed paper, a little dirty, no rim so the print reads
    "M_PaperWhite": ((0.86, 0.84, 0.77), 0.9, 0.0, 0.3, 0.0, 0.0),
    "M_InkBlack": ((0.04, 0.04, 0.05), 0.8, 0.0, 0.1, 0.0, 0.0),
    "M_InkRed": ((0.62, 0.06, 0.06), 0.8, 0.0, 0.2, 0.0, 0.0),
    "M_PrintYellow": ((0.92, 0.74, 0.08), 0.75, 0.0, 0.3, 0.0, 0.0),
    "M_PrintCyan": ((0.08, 0.52, 0.66), 0.75, 0.0, 0.3, 0.0, 0.0),
    "M_PrintPink": ((0.85, 0.25, 0.48), 0.75, 0.0, 0.3, 0.0, 0.0),
    "M_PrintNavy": ((0.05, 0.06, 0.13), 0.75, 0.0, 0.25, 0.0, 0.0),
    # neon and signs glow; the villa makes them flicker and adds coloured light beside them
    "M_NeonPink": ((1.0, 0.22, 0.58), 0.4, 0.0, 0.0, 22.0, 0.0),
    "M_NeonCyan": ((0.18, 0.85, 1.0), 0.4, 0.0, 0.0, 18.0, 0.0),
    "M_NeonGreen": ((0.08, 1.0, 0.32), 0.4, 0.0, 0.05, 9.0, 0.0),
    "M_SignWhite": ((0.95, 0.97, 0.95), 0.4, 0.0, 0.0, 7.0, 0.0),
}
instances = {}
for name, (rgb, rough, metal, grime, glow, rim) in LOOKS.items():
    mi_name = "MI_" + name[2:]
    path = DIR + "/" + mi_name
    mi = unreal.load_asset(path) if eal.does_asset_exist(path) else tools.create_asset(mi_name, DIR, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, SURFACE)
    mel.set_material_instance_vector_parameter_value(mi, "Color", unreal.LinearColor(*rgb, 1.0))
    mel.set_material_instance_scalar_parameter_value(mi, "Roughness", rough)
    mel.set_material_instance_scalar_parameter_value(mi, "Metallic", metal)
    mel.set_material_instance_scalar_parameter_value(mi, "GrimeAmount", grime)
    mel.set_material_instance_scalar_parameter_value(mi, "RimAmount", rim)
    if glow > 0.0:
        mel.set_material_instance_vector_parameter_value(mi, "EmissiveColor", unreal.LinearColor(*rgb, 1.0))
        mel.set_material_instance_scalar_parameter_value(mi, "EmissiveStrength", glow)
    eal.save_loaded_asset(mi, False)
    instances[name] = mi

for asset in eal.list_assets(ART, recursive=False):
    mesh = unreal.load_asset(asset)
    if not isinstance(mesh, unreal.StaticMesh):
        continue
    slots = mesh.get_editor_property("static_materials")
    changed = 0
    for i, slot in enumerate(slots):
        mat = slot.get_editor_property("material_interface")
        key = mat.get_name() if mat else ""
        if key.startswith("MI_"):
            key = "M_" + key[3:]
        if key in instances:
            slot.set_editor_property("material_interface", instances[key])
            changed += 1
    mesh.set_editor_property("static_materials", slots)
    eal.save_loaded_asset(mesh, False)
    unreal.log_warning("LOOK %s slots=%d replaced=%d" % (mesh.get_name(), len(slots), changed))

unreal.log_warning("MATERIALS DONE")
