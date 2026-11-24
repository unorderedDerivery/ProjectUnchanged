# 2026-11-17: floor 2 is where the game is learned and is the exception to "every record hangs from the first of a
# floor's two days": its three notes go back to day 2, with the light, the reply and the knock from inside they are about.
# Run after update_evidence_1117_records_from_first_day.py, which moved them to day 1.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

# name: (the day it hung from, the day it hangs from now)
DAYS = {
    "EV-2-N1": (1, 2), "EV-2-N2": (1, 2), "EV-2-N3": (1, 2),
}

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
    done = 0
    for r in rows:
        r = dict(r)
        days = DAYS.get(r["Name"])
        if days:
            if r["RecoveryDay"] != days[0]:
                raise RuntimeError("already applied, or " + r["Name"] + " is not on day " + str(days[0]))
            r["RecoveryDay"] = days[1]
            done += 1
        out.append(r)
    if done != len(DAYS):
        raise RuntimeError("a record is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for name, days in DAYS.items():
    if after[name]["RecoveryDay"] != days[1]:
        raise RuntimeError(name + " did not land; not saving")
unreal.log_warning("floor 2's notes back on day 2: " + str(len(DAYS)))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
