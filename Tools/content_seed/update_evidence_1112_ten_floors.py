# 2026-11-12: the building has ten floors now. The office ledger lists floors 9 and 10 as well.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

LEDGER = "EV-L-02"
ANCHOR = "8층  801 ~ 809    입주 없음"
ADDED = "\n9층  901 ~ 909    입주 없음\n10층  1001 ~ 1009    입주 없음"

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
    found = False
    for r in rows:
        r = dict(r)
        if r["Name"] == LEDGER:
            found = True
            if "9층" in r["RawText"]:
                raise RuntimeError("already applied")
            if ANCHOR not in r["RawText"]:
                raise RuntimeError("the ledger has no floor 8 line to add under")
            r["RawText"] = r["RawText"].replace(ANCHOR, ANCHOR + ADDED)
        out.append(r)
    if not found:
        raise RuntimeError("the ledger row is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
if "10층" not in after.get(LEDGER, {}).get("RawText", ""):
    raise RuntimeError("the change did not land; not saving")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("the table could not be saved; is the editor open?")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
