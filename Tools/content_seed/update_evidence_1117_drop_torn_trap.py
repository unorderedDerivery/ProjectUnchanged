# 2026-11-17: the torn piece at the end of floor 3's west corridor (EV-3-T6) goes. It read the same as the piece in
# front of 303 (EV-3-T4): both begin "대원 손목 부상." and end in a second case that came to no harm, so it looked like
# one record lying in two places rather than a wrong half. The building no longer lays it out (UnchangedVilla.cpp).
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

GONE = "EV-3-T6"
KEPT = "EV-3-T1"
OLD_NOTE = " EV-3-T6도 문법상 붙지만 서명이 달라 틀린 짝이다."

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
    if not any(r["Name"] == GONE for r in rows):
        raise RuntimeError("already applied: " + GONE + " is not there")
    out = []
    for r in rows:
        if r["Name"] == GONE:
            continue
        r = dict(r)
        if r["Name"] == KEPT:
            r["DesignNote"] = r["DesignNote"].replace(OLD_NOTE, "")
        out.append(r)
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
# filling replaces the table's rows with the ones given, so the row left out is gone
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = [r["Name"] for r in export_rows(table)]
if GONE in after or len(after) != len(wanted):
    raise RuntimeError("the change did not land; not saving")
unreal.log_warning(GONE + " removed, rows left: " + str(len(after)))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
