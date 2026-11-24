# Imports the pictures in Tools/art/photos into /Game/Unchanged/Data/Photos (always cooked) as UI textures, and sets the
# text of the records that are now pictures. Safe to run again.
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import glob
import json
import os
import tempfile
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, "photos")
DEST = "/Game/Unchanged/Data/Photos"
TABLE = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(HERE), "content_seed", "DT_UnchangedEvidence.json")

# record -> the little text it keeps beside its picture
PICTURE_RECORDS = {"EV-5-N8": "사진 두 장. 글은 없다."}

tasks = []
for path in glob.glob(os.path.join(SRC, "*.png")):
    t = unreal.AssetImportTask()
    t.filename = path
    t.destination_path = DEST
    t.destination_name = os.path.splitext(os.path.basename(path))[0]
    t.automated = True
    t.replace_existing = True
    t.save = True
    tasks.append(t)
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
for t in tasks:
    for p in t.imported_object_paths:
        tex = unreal.load_asset(p)
        tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("never_stream", True)
        unreal.EditorAssetLibrary.save_loaded_asset(tex, False)
        unreal.log_warning("IMPORTED " + p)

library = unreal.DataTableFunctionLibrary


def apply(rows):
    out = []
    for r in rows:
        r = dict(r)
        if r["Name"] in PICTURE_RECORDS:
            r["RawText"] = PICTURE_RECORDS[r["Name"]]
        out.append(r)
    return out


table = unreal.load_asset(TABLE)
path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
if not library.export_data_table_to_json_file(table, path):
    raise RuntimeError("export failed")
with open(path, encoding="utf-8") as f:
    rows = json.load(f)
os.remove(path)
if not library.fill_data_table_from_json_string(table, json.dumps(apply(rows), ensure_ascii=False)):
    raise RuntimeError("fill failed")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
