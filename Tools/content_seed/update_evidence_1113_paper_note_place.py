# 2026-11-13: 09조's slip about the sheet of paper on the water (EV-5-N6) moves from the south wall of the bar
# to the wall beside floor 5's board, so it is read before the paper is reached. Only where it was found changes.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NOTE = "EV-5-N6"
OLD = "5층 가운데 복도 남쪽 벽에 붙은 쪽지"
NEW = "5층 게시판 옆 벽에 붙은 쪽지"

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
    hits = 0
    for r in rows:
        r = dict(r)
        if r["Name"] == NOTE:
            if r["FoundAt"] != OLD:
                raise RuntimeError("already applied")
            r["FoundAt"] = NEW
            hits += 1
        out.append(r)
    if hits != 1:
        raise RuntimeError(NOTE + " is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
if after.get(NOTE, {}).get("FoundAt") != NEW:
    raise RuntimeError("the change did not land; not saving")
unreal.log_warning(NOTE + " -> " + after[NOTE]["FoundAt"])
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
