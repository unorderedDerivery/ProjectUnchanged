# 2026-11-12: the door the plan doesn't have no longer harms whoever walks past it. The corridor is too narrow to keep
# clear of it. It harms whoever puts a hand to it: investigating, knocking, or leaving cargo. Floor 4's board says so.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

BOARD = "EV-4-01"
OLD = "2. 대피 안내도에 없는 문에는 다가가지 마십시오. 맞은편 벽을 따라 지나가십시오."
NEW = "2. 대피 안내도에 없는 문에는 손대지 마십시오. 살펴보지도, 화물을 두지도 마십시오."

library = unreal.DataTableFunctionLibrary


def export_rows(table):
    path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
    if not library.export_data_table_to_json_file(table, path):
        raise RuntimeError("export failed")
    with open(path, encoding="utf-8") as f:
        rows = json.load(f)
    os.remove(path)
    return rows


def apply(rows):
    out = []
    hit = False
    for r in rows:
        r = dict(r)
        if r["Name"] == BOARD:
            if OLD not in r["RawText"]:
                raise RuntimeError("already applied")
            r["RawText"] = r["RawText"].replace(OLD, NEW)
            hit = True
        out.append(r)
    if not hit:
        raise RuntimeError("EV-4-01 is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
if NEW not in after.get(BOARD, {}).get("RawText", ""):
    raise RuntimeError("the change did not land; not saving")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
