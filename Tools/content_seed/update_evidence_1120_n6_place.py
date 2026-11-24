# 2026-11-20: 08-6 (EV-8-N6) moved from beyond the bridge to beside floor 8's board at the top of the north-west stair,
# so it is read before the first blinking lamp (day 12). Only FoundAt changes.
# Run with the editor closed:  UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
OLD, NEW = "8층 다리 건너편 벽", "8층 북서쪽 안쪽 계단 꼭대기, 게시판 옆 벽"
library = unreal.DataTableFunctionLibrary


def apply(rows):
    out = []
    for r in rows:
        r = dict(r)
        if r["Name"] == "EV-8-N6":
            if r["FoundAt"] != OLD:
                raise RuntimeError("already applied, or EV-8-N6 no longer reads as expected")
            r["FoundAt"] = NEW
        out.append(r)
    return out


path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
table = unreal.load_asset(ASSET)
library.export_data_table_to_json_file(table, path)
with open(path, encoding="utf-8") as f:
    rows = json.load(f)
if not library.fill_data_table_from_json_string(table, json.dumps(apply(rows), ensure_ascii=False)):
    raise RuntimeError("fill failed")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline=chr(10)) as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write(chr(10))
