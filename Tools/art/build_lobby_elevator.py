# Builds the lobby, office and elevator art in Blender and exports one FBX per mesh into Tools/art/fbx.
# Sizes match the greybox boxes in UnchangedVilla.cpp / UnchangedInteractables.cpp; collision stays with those boxes.
# Coordinates below are Unreal centimetres in the part's own frame (+X front, Z up); Blender gets x/100, -y/100, z/100
# because the FBX import flips Y.
#
# Run inside Blender (Scripting tab, or the BlenderMCP execute_code command). Then import with Tools/art/import_art.py.

import os
import bpy

OUT = os.path.join(os.path.dirname(os.path.abspath(__file__)) if "__file__" in dir() else r"C:\Users\c9606\Desktop\unreal\ProjectUnchanged\Tools\art", "fbx")
if not os.path.isdir(OUT):
    OUT = r"C:\Users\c9606\Desktop\unreal\ProjectUnchanged\Tools\art\fbx"
os.makedirs(OUT, exist_ok=True)

for o in list(bpy.data.objects):
    bpy.data.objects.remove(o, do_unlink=True)


def material(name, rgb, metal=0.0, rough=0.5, emit=0.0):
    m = bpy.data.materials.get(name) or bpy.data.materials.new(name)
    m.use_nodes = True
    bsdf = m.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (*rgb, 1.0)
    bsdf.inputs["Metallic"].default_value = metal
    bsdf.inputs["Roughness"].default_value = rough
    if emit > 0.0:
        bsdf.inputs["Emission Color"].default_value = (*rgb, 1.0)
        bsdf.inputs["Emission Strength"].default_value = emit
    m.diffuse_color = (*rgb, 1.0)
    return m


M = {
    "Steel": material("M_Steel", (0.55, 0.56, 0.57), 0.9, 0.35),
    "SteelDark": material("M_SteelDark", (0.22, 0.23, 0.24), 0.8, 0.45),
    "Rubber": material("M_Rubber", (0.045, 0.045, 0.045), 0.0, 0.9),
    "Light": material("M_LightPanel", (0.95, 0.94, 0.88), 0.0, 0.4, 3.0),
    "Wood": material("M_Wood", (0.32, 0.21, 0.13), 0.0, 0.6),
    "WoodDark": material("M_WoodDark", (0.16, 0.11, 0.07), 0.0, 0.6),
    "Laminate": material("M_Laminate", (0.70, 0.68, 0.62), 0.0, 0.45),
    "Glass": material("M_Glass", (0.10, 0.13, 0.14), 0.2, 0.08),
    "Aluminum": material("M_Aluminum", (0.62, 0.62, 0.64), 0.85, 0.4),
    "Mailbox": material("M_Mailbox", (0.40, 0.41, 0.38), 0.6, 0.5),
    "Slot": material("M_Slot", (0.03, 0.03, 0.03), 0.0, 0.8),
    "Fabric": material("M_Fabric", (0.17, 0.19, 0.22), 0.0, 0.85),
    "Paper": material("M_Paper", (0.84, 0.81, 0.71), 0.0, 0.9),
    "Plastic": material("M_Plastic", (0.12, 0.12, 0.12), 0.0, 0.5),
    "Amber": material("M_Amber", (0.95, 0.62, 0.2), 0.0, 0.4, 2.0),
}


def box(parts, mat, x0, x1, y0, y1, z0, z1, bevel=0.0):
    """Axis-aligned box from Unreal cm bounds"""
    bpy.ops.mesh.primitive_cube_add(size=1)
    o = bpy.context.active_object
    o.scale = ((x1 - x0) / 100.0, (y1 - y0) / 100.0, (z1 - z0) / 100.0)
    o.location = ((x0 + x1) / 200.0, -(y0 + y1) / 200.0, (z0 + z1) / 200.0)
    bpy.ops.object.transform_apply(location=True, scale=True)
    if bevel > 0.0:
        mod = o.modifiers.new("Bevel", "BEVEL")
        mod.width = bevel / 100.0
        mod.segments = 2
        mod.limit_method = "ANGLE"
        bpy.ops.object.modifier_apply(modifier=mod.name)
    o.data.materials.append(M[mat])
    parts.append(o)
    return o


# meshes that block as one box; Unreal reads a UCX_ object as the mesh's simple collision
BOXED = {"SM_Bench", "SM_FileCabinet", "SM_Mailboxes", "SM_OfficeDesk", "SM_ElevatorLeaf", "SM_LobbyCounter", "SM_FrontDoor"}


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
    hull = None
    if name in BOXED:
        xs = [v.co.x for v in o.data.vertices]
        ys = [v.co.y for v in o.data.vertices]
        zs = [v.co.z for v in o.data.vertices]
        bpy.ops.mesh.primitive_cube_add(size=1)
        hull = bpy.context.active_object
        hull.name = "UCX_" + name + "_00"
        hull.scale = (max(xs) - min(xs), max(ys) - min(ys), max(zs) - min(zs))
        hull.location = ((max(xs) + min(xs)) / 2, (max(ys) + min(ys)) / 2, (max(zs) + min(zs)) / 2)
        bpy.ops.object.transform_apply(location=True, scale=True)
        bpy.context.scene.cursor.location = (0.0, 0.0, 0.0)
        bpy.ops.object.origin_set(type="ORIGIN_CURSOR")
        bpy.ops.object.select_all(action="DESELECT")
        hull.select_set(True)
    o.select_set(True)
    bpy.ops.export_scene.fbx(filepath=os.path.join(OUT, name + ".fbx"), use_selection=True, apply_scale_options="FBX_SCALE_ALL",
                             axis_forward="X", axis_up="Z", bake_space_transform=True, mesh_smooth_type="FACE", add_leaf_bones=False)
    if hull:
        bpy.data.objects.remove(hull, do_unlink=True)
    return o


made = []

# --- elevator -----------------------------------------------------------------
# car frame: origin on the car floor centre, +X out through the doors, walls' inner faces at X -100 and Y +-100,
# the door wall from X 90 to 110, ceiling at 235. The panel stands on the +Y wall from X -5 to 25.

# one door leaf, centred on its own middle like the box it replaces (4 x 56 x 212)
p = []
box(p, "Steel", -1.6, 1.6, -27.4, 27.4, -105.5, 105.5, 0.4)
box(p, "SteelDark", -2.0, 2.0, -27.6, 27.6, -106.0, -98.0)
box(p, "Rubber", -2.1, 2.1, -28.0, -26.8, -98.0, 106.0)
box(p, "Rubber", -2.1, 2.1, 26.8, 28.0, -98.0, 106.0)
made.append(export("SM_ElevatorLeaf", p))

p = []
box(p, "Rubber", -99.0, 89.0, -99.0, 99.0, 0.0, 0.6)
# back wall: three brushed panels on a dark backing, skirting below
box(p, "SteelDark", -100.0, -99.6, -100.0, 100.0, 0.0, 235.0)
for y0 in (-97.0, -32.0, 33.0):
    box(p, "Steel", -99.6, -99.1, y0, y0 + 64.0, 9.0, 229.0, 0.2)
box(p, "Rubber", -99.6, -98.8, -99.0, 99.0, 0.0, 9.0)
# side walls
for side in (-1.0, 1.0):
    box(p, "SteelDark", -100.0, 90.0, side * 99.6 - 0.2, side * 99.6 + 0.2, 0.0, 235.0)
    for x0 in (-97.0, -33.0, 31.0):
        box(p, "Steel", x0, x0 + 57.0, side * 99.1 - 0.25, side * 99.1 + 0.25, 9.0, 229.0, 0.2)
    box(p, "Rubber", -99.0, 89.0, side * 98.9 - 0.4, side * 98.9 + 0.4, 0.0, 9.0)
# ceiling with a light panel
box(p, "SteelDark", -100.0, 90.0, -100.0, 100.0, 233.5, 235.0)
box(p, "Light", -65.0, 55.0, -55.0, 55.0, 232.8, 233.5)
box(p, "Steel", -67.0, 57.0, -57.0, 57.0, 233.2, 233.6)
# handrails: back wall, and the -Y wall (the panel takes the other)
box(p, "Steel", -95.0, -91.0, -80.0, 80.0, 88.0, 92.0, 1.2)
for y in (-75.0, 0.0, 75.0):
    box(p, "Steel", -99.1, -94.0, y - 1.5, y + 1.5, 89.0, 91.0)
box(p, "Steel", -80.0, 60.0, -95.0, -91.0, 88.0, 92.0, 1.2)
for x in (-75.0, -10.0, 55.0):
    box(p, "Steel", x - 1.5, x + 1.5, -99.1, -94.0, 89.0, 91.0)
# inside face of the door wall around the opening, and the header the floor number shows on
box(p, "Steel", 88.4, 90.0, -99.0, -57.0, 0.0, 235.0)
box(p, "Steel", 88.4, 90.0, 57.0, 99.0, 0.0, 235.0)
box(p, "SteelDark", 88.4, 90.0, -57.0, 57.0, 213.0, 235.0)
box(p, "Aluminum", 86.0, 90.0, -57.0, 57.0, 0.0, 0.8)
made.append(export("SM_ElevatorCar", p))

# the hall side of the door wall: a frame round the opening and a call plate; the ELEVATOR sign sits at X 112, Z 223
p = []
box(p, "Steel", 110.0, 111.6, -70.0, -56.0, 0.0, 214.0, 0.3)
box(p, "Steel", 110.0, 111.6, 56.0, 70.0, 0.0, 214.0, 0.3)
box(p, "SteelDark", 110.0, 111.4, -70.0, 70.0, 214.0, 233.0, 0.3)
box(p, "Aluminum", 108.0, 114.0, -57.0, 57.0, 0.0, 0.8)
box(p, "SteelDark", 110.0, 111.0, 80.0, 92.0, 95.0, 127.0, 0.3)
box(p, "Amber", 111.0, 112.2, 84.0, 88.0, 108.0, 112.0, 0.4)
made.append(export("SM_ElevatorHall", p))

# --- lobby ----------------------------------------------------------------------

# reception counter, 80 x 260 x 100, origin on the floor, customer side +X
p = []
box(p, "WoodDark", -36.0, 34.0, -126.0, 126.0, 0.0, 8.0)
box(p, "Wood", -38.0, 36.0, -128.0, 128.0, 8.0, 96.0, 0.5)
for y in (-86.0, -29.0, 29.0, 86.0):
    box(p, "WoodDark", 36.0, 37.2, y - 1.5, y + 1.5, 10.0, 94.0)
box(p, "Laminate", -40.0, 44.0, -132.0, 132.0, 96.0, 100.0, 0.6)
box(p, "WoodDark", -39.0, -38.0, -110.0, 110.0, 20.0, 80.0)
box(p, "Paper", -14.0, 6.0, 52.0, 80.0, 100.0, 101.6)
box(p, "Paper", -12.0, 8.0, 54.0, 82.0, 101.6, 102.4)
box(p, "Plastic", -20.0, -2.0, -80.0, -60.0, 100.0, 107.0, 0.8)
made.append(export("SM_LobbyCounter", p))

# front door, 10 x 120 x 220: aluminium frame, two dark glass leaves, push bars on the lobby side (+X)
p = []
box(p, "Aluminum", -5.0, 5.0, -60.0, -56.0, 0.0, 220.0, 0.3)
box(p, "Aluminum", -5.0, 5.0, 56.0, 60.0, 0.0, 220.0, 0.3)
box(p, "Aluminum", -5.0, 5.0, -60.0, 60.0, 211.0, 220.0, 0.3)
box(p, "Aluminum", -5.0, 5.0, -56.0, 56.0, 0.0, 2.0)
box(p, "Aluminum", -3.0, 3.0, -1.0, 1.0, 2.0, 211.0)
for side in (-1.0, 1.0):
    lo, hi = sorted((side * 1.0, side * 56.0))
    box(p, "Glass", -1.0, 1.0, lo, hi, 12.0, 203.0)
    box(p, "Aluminum", -3.0, 3.0, lo, hi, 2.0, 12.0)
    box(p, "Aluminum", -3.0, 3.0, lo, hi, 203.0, 211.0)
    blo, bhi = sorted((side * 8.0, side * 48.0))
    box(p, "Steel", 5.5, 8.0, blo, bhi, 98.0, 102.0, 0.8)
    for y in (side * 10.0, side * 46.0):
        box(p, "Steel", 3.0, 5.5, y - 1.0, y + 1.0, 99.0, 101.0)
made.append(export("SM_FrontDoor", p))

# wall of mailboxes, back against the wall at X 0, 6 x 4 small doors
p = []
box(p, "SteelDark", 0.0, 30.0, -80.0, 80.0, 0.0, 12.0)
box(p, "Mailbox", 0.0, 30.0, -80.0, 80.0, 12.0, 172.0, 0.5)
box(p, "Mailbox", 0.0, 32.0, -81.0, 81.0, 172.0, 176.0, 0.5)
for row in range(4):
    for col in range(6):
        y0 = -76.0 + col * 25.5
        z0 = 32.0 + row * 34.5
        box(p, "Mailbox", 30.0, 30.8, y0, y0 + 24.0, z0, z0 + 32.0, 0.2)
        box(p, "Slot", 30.8, 31.2, y0 + 5.0, y0 + 19.0, z0 + 24.0, z0 + 26.0)
        box(p, "Paper", 30.8, 31.0, y0 + 8.0, y0 + 16.0, z0 + 4.0, z0 + 8.0)
made.append(export("SM_Mailboxes", p))

# waiting bench, 45 deep x 150 long x 45 high, back to the wall at -X
p = []
box(p, "Fabric", -22.0, 22.0, -75.0, 75.0, 38.0, 45.0, 1.5)
for y in (-68.0, 0.0, 68.0):
    box(p, "SteelDark", -20.0, 20.0, y - 2.0, y + 2.0, 34.0, 38.0)
    box(p, "SteelDark", -18.0, -14.0, y - 2.0, y + 2.0, 0.0, 34.0)
    box(p, "SteelDark", 14.0, 18.0, y - 2.0, y + 2.0, 0.0, 34.0)
made.append(export("SM_Bench", p))

# --- management office ------------------------------------------------------------

# the desk the ledger lies on, 130 x 70 x 75, drawers facing the office door (+Y)
p = []
box(p, "Wood", -65.0, 65.0, -35.0, 35.0, 72.0, 75.0, 0.4)
box(p, "WoodDark", 25.0, 63.0, -33.0, 33.0, 0.0, 72.0, 0.3)
for z0 in (4.0, 27.0, 50.0):
    box(p, "Wood", 27.0, 61.0, 33.0, 33.8, z0, z0 + 20.0, 0.2)
    box(p, "Steel", 40.0, 48.0, 33.8, 35.0, z0 + 15.0, z0 + 17.0)
for y in (-31.5, 31.5):
    box(p, "SteelDark", -63.0, -59.0, y - 1.5, y + 1.5, 0.0, 72.0)
box(p, "WoodDark", -60.0, 25.0, -33.0, -31.0, 30.0, 72.0)
# a desk lamp and a telephone
box(p, "Plastic", -52.0, -40.0, -26.0, -14.0, 75.0, 77.0, 0.5)
box(p, "Plastic", -47.0, -45.0, -21.0, -19.0, 77.0, 112.0)
box(p, "Plastic", -47.0, -31.0, -26.0, -14.0, 106.0, 114.0, 0.8)
box(p, "Plastic", -28.0, -10.0, 8.0, 28.0, 75.0, 82.0, 1.0)
made.append(export("SM_OfficeDesk", p))

# a filing cabinet for the corner, 45 x 50 x 130
p = []
box(p, "Mailbox", -22.5, 22.5, -25.0, 25.0, 0.0, 130.0, 0.4)
for z0 in (6.0, 47.0, 88.0):
    box(p, "Mailbox", 22.5, 23.3, -23.0, 23.0, z0, z0 + 38.0, 0.2)
    box(p, "Steel", 23.3, 24.5, -6.0, 6.0, z0 + 30.0, z0 + 32.0)
    box(p, "Paper", 23.3, 23.5, -4.0, 4.0, z0 + 24.0, z0 + 27.0)
made.append(export("SM_FileCabinet", p))

print("exported:", ", ".join(o.name for o in made))
