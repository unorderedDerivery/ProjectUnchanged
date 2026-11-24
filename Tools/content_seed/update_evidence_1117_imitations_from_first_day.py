# 2026-11-17: what the thing hung itself hangs from the first of a floor's two days too, among the real records. Left on
# the second day, anything new on a wall that day was plainly its work: every real record had been there the day
# before, and whatever was photographed is gone from the wall. Told apart by what they say, not by when they appear.
# Floor 5's sheet of one line five times hangs beside the company's case sheet from day 7; floor 6's two copies
# beside their originals from day 9, like the other three pairs.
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
    "EV-5-C3": (8, 7),
    "EV-6-N4B": (10, 9), "EV-6-N5B": (10, 9),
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
unreal.log_warning("imitations moved to their floor's first day: " + str(len(DAYS)))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
