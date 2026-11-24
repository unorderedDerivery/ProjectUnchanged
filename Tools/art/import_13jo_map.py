# 2026-11-20: imports Tools/art/photos13/T_EV7_Map13.png (Tools/map/make_13jo_map.py, a stand-in until Astra draws it) into
# /Game/Unchanged/Data/Photos as a UI texture, and adds the record EV-7-MAP (13조의 지도) whose picture it is.
# Safe to run again for the picture; the record is added once.
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile
import unreal

HERE = os.path.dirname(os.path.abspath(__file__))
PNG = os.path.join(HERE, "photos13", "T_EV7_Map13.png")
DEST = "/Game/Unchanged/Data/Photos"
TABLE = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(HERE), "content_seed", "DT_UnchangedEvidence.json")
NL = chr(10)

t = unreal.AssetImportTask()
t.filename = PNG
t.destination_path = DEST
t.destination_name = "T_EV7_Map13"
t.automated = True
t.replace_existing = True
t.save = True
unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks([t])
for p in t.imported_object_paths:
    tex = unreal.load_asset(p)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
    tex.set_editor_property("mip_gen_settings", unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    tex.set_editor_property("never_stream", True)
    unreal.EditorAssetLibrary.save_loaded_asset(tex, False)
    unreal.log_warning("IMPORTED " + p)

ROW = {"Name": "EV-7-MAP", "FoundAt": "7층 중앙 계단 문 옆 벽에 붙은 약도", "AppliesToFloor": "F7", "Medium": "HandNote", "ClaimedAuthor": "탐사 13조",
       "ClaimedTime": "unknown", "RecoveryDay": 11,
       "RawText": "13조가 골목을 걸으며 그린 약도." + NL + "동쪽 네 집 자리에는 길 대신 '위로'라고만 적혀 있다." + NL + "귀퉁이에 손바닥 그림과 '왼' 한 자.",
       "DesignNote": "진짜. 서쪽 구역의 길은 실제 평면 그대로다. 7층 동쪽 집들은 8층을 거쳐 간다('위로'). 지름길은 지도에 없다(7층 수칙 11). 손바닥과 '왼'은 왼손 퍼즐의 실마리. 그림은 임시(Tools/map/make_13jo_map.py), 아스트라가 다시 그린다."}

library = unreal.DataTableFunctionLibrary


def apply(rows):
    if any(r["Name"] == ROW["Name"] for r in rows):
        return rows
    template = next(r for r in rows if r["Name"] == "EV-6-N7")
    r = dict(template)
    r.update(ROW)
    return [dict(x) for x in rows] + [r]


table = unreal.load_asset(TABLE)
path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
library.export_data_table_to_json_file(table, path)
with open(path, encoding="utf-8") as f:
    rows = json.load(f)
os.remove(path)
if not library.fill_data_table_from_json_string(table, json.dumps(apply(rows), ensure_ascii=False)):
    raise RuntimeError("fill failed")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline=NL) as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write(NL)
