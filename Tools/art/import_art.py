# Imports every FBX in Tools/art/fbx (or UNCHANGED_FBX) into /Game/Unchanged/Art and logs each mesh's bounds. Editor closed:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import os, glob, unreal
SRC = os.environ.get("UNCHANGED_FBX", os.path.join(os.path.dirname(os.path.abspath(__file__)), "fbx"))
DEST = "/Game/Unchanged/Art"
ONLY = [n for n in os.environ.get("UNCHANGED_FBX_ONLY", "").split(",") if n]
tasks = []
for path in sorted(glob.glob(os.path.join(SRC, "*.fbx"))):
    name = os.path.splitext(os.path.basename(path))[0]
    if ONLY and name not in ONLY:
        continue
    ui = unreal.FbxImportUI()
    ui.import_mesh = True
    ui.import_as_skeletal = False
    ui.import_materials = True
    ui.import_textures = True
    ui.import_animations = False
    ui.static_mesh_import_data.combine_meshes = True
    # collision comes from UCX_ boxes exported with the mesh (build_lobby_elevator.py)
    ui.static_mesh_import_data.auto_generate_collision = False
    ui.static_mesh_import_data.generate_lightmap_u_vs = True
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = DEST
    t.destination_name = name
    t.replace_existing = True
    t.automated = True
    t.save = True
    t.options = ui
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    for p in t.imported_object_paths:
        a = unreal.load_asset(p)
        if isinstance(a, unreal.StaticMesh):
            b = a.get_bounding_box()
            body = a.get_editor_property("body_setup")
            boxes = len(body.get_editor_property("agg_geom").get_editor_property("box_elems")) if body else 0
            convex = len(body.get_editor_property("agg_geom").get_editor_property("convex_elems")) if body else 0
            unreal.log_warning("MESH %s min=%s max=%s collision boxes=%d convex=%d" % (a.get_name(), b.min, b.max, boxes, convex))
# the axis probe used once to check Blender -> Unreal orientation is not art
if unreal.EditorAssetLibrary.does_asset_exist(DEST + "/SM_Probe"):
    unreal.EditorAssetLibrary.delete_asset(DEST + "/SM_Probe")

