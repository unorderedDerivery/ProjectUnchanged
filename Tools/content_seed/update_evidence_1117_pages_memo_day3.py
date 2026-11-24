# 2026-11-17: 05조's report on the pages turning (EV-3-N3) hangs from day 3, not day 4. The floor is the same floor on
# both of its days: the doors it speaks of turn their pages from the first visit (UnchangedDemoContent.cpp), and a
# report by a team that came before us does not appear overnight in a building nobody else is in. It is read on day 3
# and first acted on on day 4, when the cargo goes to those doors (Docs/기획/이틀의_짜임_다시_짜기.html).
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NAME = "EV-3-N3"
OLD = 4
NEW = 3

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
    done = False
    for r in rows:
        r = dict(r)
        if r["Name"] == NAME:
            if r["RecoveryDay"] != OLD:
                raise RuntimeError("already applied, or the record no longer reads as expected")
            r["RecoveryDay"] = NEW
            done = True
        out.append(r)
    if not done:
        raise RuntimeError(NAME + " is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
if after[NAME]["RecoveryDay"] != NEW:
    raise RuntimeError("the change did not land; not saving")
unreal.log_warning(NAME + " -> day " + str(after[NAME]["RecoveryDay"]))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
