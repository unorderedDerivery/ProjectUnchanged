# Flyers, stickers and neon for the villa, built in Blender and exported next to the other art (Tools/art/fbx).
# Text is real geometry in Malgun Gothic, so Hangul shows in game without fonts or textures.
# Each part's frame: back on the wall at X 0, front +X, Unreal centimetres; Blender gets x/100, -y/100, z/100.
# The places they hang are fictional; no real shop, number or event is named.
#
# Run inside Blender (or through the BlenderMCP socket). Import with Tools/art/import_art.py, then make_materials.py.

import math
import os
import bpy

OUT = r"C:\Users\c9606\Desktop\unreal\ProjectUnchanged\Tools\art\fbx"
# UNCHANGED_FN_ONLY=SM_FloorSign5,SM_FloorSign6 writes only those files and leaves the other FBX as they are
ONLY = [n for n in os.environ.get("UNCHANGED_FN_ONLY", "").split(",") if n]
FONT_BOLD = bpy.data.fonts.load(r"C:\Windows\Fonts\malgunbd.ttf", check_existing=True)
FONT = bpy.data.fonts.load(r"C:\Windows\Fonts\malgun.ttf", check_existing=True)

for o in list(bpy.data.objects):
    if o.name.startswith(("FN_", "SM_Flyer", "SM_Sticker", "SM_Poster", "SM_Neon", "SM_Exit", "SM_FloorSign")):
        bpy.data.objects.remove(o, do_unlink=True)


def material(name, rgb):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.diffuse_color = (*rgb, 1.0)
    return m


M = {k: material("M_" + k, v) for k, v in {
    "PaperWhite": (0.88, 0.86, 0.80), "InkBlack": (0.05, 0.05, 0.06), "InkRed": (0.70, 0.08, 0.08),
    "PrintYellow": (0.95, 0.78, 0.10), "PrintCyan": (0.10, 0.60, 0.75), "PrintPink": (0.92, 0.30, 0.55),
    "PrintNavy": (0.06, 0.07, 0.16), "Plastic": (0.12, 0.12, 0.12),
    "NeonPink": (1.0, 0.25, 0.6), "NeonCyan": (0.2, 0.9, 1.0), "NeonGreen": (0.1, 1.0, 0.35), "SignWhite": (0.95, 0.97, 0.95),
}.items()}


def box(parts, mat, x0, x1, y0, y1, z0, z1):
    bpy.ops.mesh.primitive_cube_add(size=1)
    o = bpy.context.active_object
    o.scale = ((x1 - x0) / 100.0, (y1 - y0) / 100.0, (z1 - z0) / 100.0)
    o.location = ((x0 + x1) / 200.0, -(y0 + y1) / 200.0, (z0 + z1) / 200.0)
    bpy.ops.object.transform_apply(location=True, scale=True)
    o.data.materials.append(M[mat])
    parts.append(o)
    return o


def disc(parts, mat, x, y, z, radius, depth):
    bpy.ops.mesh.primitive_cylinder_add(vertices=24, radius=radius / 100.0, depth=depth / 100.0)
    o = bpy.context.active_object
    o.rotation_euler = (0.0, math.radians(90.0), 0.0)
    o.location = (x / 100.0, -y / 100.0, z / 100.0)
    bpy.ops.object.transform_apply(location=True, rotation=True)
    o.data.materials.append(M[mat])
    parts.append(o)
    return o


def text(parts, body, mat, y, z, size, x=0.0, depth=0.15, bold=True, bevel=0.0, align="CENTER"):
    """Text on the YZ plane reading left to right for someone facing the wall; y, z are the centre in Unreal cm"""
    curve = bpy.data.curves.new("FN_text", "FONT")
    curve.body = body
    curve.font = FONT_BOLD if bold else FONT
    curve.size = size / 100.0
    curve.extrude = depth / 200.0
    curve.bevel_depth = bevel / 100.0
    curve.align_x = align
    curve.align_y = "CENTER"
    o = bpy.data.objects.new("FN_text", curve)
    bpy.context.scene.collection.objects.link(o)
    # lying in XY facing +Z -> standing in the wall plane facing +X, reading toward Blender +Y (Unreal -Y)
    o.rotation_euler = (math.radians(90.0), 0.0, math.radians(90.0))
    o.location = ((x + depth * 0.5) / 100.0, -y / 100.0, z / 100.0)
    bpy.context.view_layer.objects.active = o
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    bpy.ops.object.convert(target="MESH")
    o = bpy.context.active_object
    bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    o.data.materials.clear()
    o.data.materials.append(M[mat])
    parts.append(o)
    return o


def export(name, parts):
    bpy.ops.object.select_all(action="DESELECT")
    for p in parts:
        p.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    o = bpy.context.active_object
    o.name = name
    o.data.name = name
    bpy.context.scene.cursor.location = (0.0, 0.0, 0.0)
    bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
    bpy.ops.object.select_all(action="DESELECT")
    o.select_set(True)
    if ONLY and name not in ONLY:
        return o
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, apply_scale_options="FBX_SCALE_ALL",
                             axis_forward="X", axis_up="Z", bake_space_transform=True, mesh_smooth_type="FACE", add_leaf_bones=False)
    return o


made = []

# --- flyers and stickers (centred on their own middle, so they can be tilted where they hang) ---

# the locksmith sticker every Korean apartment door collects
p = []
box(p, "PrintYellow", 0.0, 0.12, -4.5, 4.5, -2.6, 2.6)
text(p, "열쇠·도어락", "InkBlack", 0.0, 0.8, 1.6, x=0.12, depth=0.04)
text(p, "24시 출장", "InkRed", 0.0, -1.3, 1.2, x=0.12, depth=0.04)
made.append(export("SM_StickerKey", p))

# a delivery menu: red header, lines of dishes
p = []
box(p, "PaperWhite", 0.0, 0.1, -10.5, 10.5, -15.0, 15.0)
box(p, "InkRed", 0.1, 0.14, -10.5, 10.5, 9.0, 15.0)
text(p, "중화요리", "PaperWhite", 0.0, 12.0, 3.4, x=0.14, depth=0.04)
for i, dish in enumerate(("짜장면", "짬뽕", "탕수육", "볶음밥")):
    text(p, dish, "InkBlack", -3.0, 5.5 - i * 3.6, 2.0, x=0.1, depth=0.04, bold=False)
    box(p, "InkBlack", 0.1, 0.13, 2.0, 8.0, 5.3 - i * 3.6, 5.7 - i * 3.6)
text(p, "신속배달", "InkRed", 0.0, -12.0, 2.6, x=0.1, depth=0.04)
made.append(export("SM_FlyerMenu", p))

# a cram school flyer, cyan
p = []
box(p, "PaperWhite", 0.0, 0.1, -10.5, 10.5, -15.0, 15.0)
box(p, "PrintCyan", 0.1, 0.14, -10.5, 10.5, 4.0, 15.0)
text(p, "수학 전문", "PaperWhite", 0.0, 11.0, 3.0, x=0.14, depth=0.04)
text(p, "학원", "PaperWhite", 0.0, 6.8, 3.6, x=0.14, depth=0.04)
for i in range(5):
    box(p, "InkBlack", 0.1, 0.13, -8.0, 8.0 - (i % 2) * 4.0, 1.0 - i * 2.6, 1.5 - i * 2.6)
box(p, "PrintPink", 0.1, 0.14, -10.5, 10.5, -15.0, -11.5)
made.append(export("SM_FlyerAcademy", p))

# a torn room-for-rent flyer, half gone
p = []
box(p, "PaperWhite", 0.0, 0.1, -9.0, 9.0, -6.0, 9.0)
text(p, "원룸", "InkRed", 0.0, 5.0, 4.0, x=0.1, depth=0.04)
text(p, "임대", "InkRed", 0.0, 0.0, 4.0, x=0.1, depth=0.04)
for i in range(3):
    box(p, "PaperWhite", 0.0, 0.1, -9.0 + i * 6.0, -4.0 + i * 6.0, -9.0 + (i % 2) * 1.5, -6.0)
made.append(export("SM_FlyerTorn", p))

# a night live poster: navy, neon-coloured shapes, a made-up show
p = []
box(p, "PrintNavy", 0.0, 0.1, -21.0, 21.0, -30.0, 30.0)
disc(p, "PrintPink", 0.12, -6.0, 6.0, 13.0, 0.04)
disc(p, "PrintCyan", 0.14, 8.0, 12.0, 7.0, 0.04)
box(p, "PrintYellow", 0.12, 0.15, -21.0, 21.0, -19.0, -17.5)
text(p, "MIDNIGHT", "SignWhite", 0.0, -8.0, 6.0, x=0.16, depth=0.05)
text(p, "LIVE", "PrintPink", 0.0, -15.0, 6.5, x=0.16, depth=0.05)
text(p, "11.13 SAT  23:00", "SignWhite", 0.0, -24.0, 2.6, x=0.12, depth=0.04, bold=False)
made.append(export("SM_PosterLive", p))

# --- neon and signs (back on the wall at X 0) ---

# exit sign over a stair door: green field, running figure, the word
p = []
box(p, "Plastic", 0.0, 3.0, -21.0, 21.0, -8.0, 8.0)
box(p, "NeonGreen", 3.0, 3.3, -20.0, 20.0, -7.0, 7.0)
text(p, "비상구", "SignWhite", -4.0, 0.0, 7.5, x=3.3, depth=0.2)
# a stick figure on the left (Unreal +Y is the viewer's left), running out
box(p, "SignWhite", 3.3, 3.5, 11.0, 14.0, 1.0, 5.0)
box(p, "SignWhite", 3.3, 3.5, 9.5, 12.0, -2.5, 1.5)
box(p, "SignWhite", 3.3, 3.5, 12.0, 15.5, -5.5, -3.5)
box(p, "SignWhite", 3.3, 3.5, 7.5, 10.0, -6.0, -4.0)
disc(p, "SignWhite", 3.4, 10.5, 4.5, 1.5, 0.2)
made.append(export("SM_ExitSign", p))

# pink neon over the counter: the welcome nobody receives
p = []
text(p, "입주를 환영합니다", "NeonPink", 0.0, 0.0, 16.0, x=3.0, depth=1.2)
for y in (-62.0, 0.0, 62.0):
    box(p, "Plastic", 0.0, 3.0, y - 1.0, y + 1.0, -1.0, 1.0)
made.append(export("SM_NeonWelcome", p))

# cyan neon over the office door
p = []
box(p, "Plastic", 0.0, 1.5, -26.0, 26.0, -8.5, 8.5)
text(p, "관리실", "NeonCyan", 0.0, 0.0, 11.0, x=1.5, depth=1.2)
made.append(export("SM_NeonOffice", p))

# floor numbers for the elevator halls
# (the elevator and the register go up to 10; the floor above that has no sign)
for floor in range(2, 11):
    p = []
    box(p, "Plastic", 0.0, 1.5, -22.0, 22.0, -18.0, 18.0)
    # three characters have to fit the same plate
    text(p, "%dF" % floor, "NeonCyan", 0.0, 0.0, 26.0 if floor < 10 else 19.0, x=1.5, depth=1.5)
    made.append(export("SM_FloorSign%d" % floor, p))

print("exported:", ", ".join(o.name for o in made))
