# 2026-11-17: 05조's report on the pages turning (EV-3-N3) names both doors that do it from day 4, 302 and 304, and
# hangs on the bar on the way to the west wing instead of beside 304 (UnchangedVilla.cpp, Floor3Notes). Beside one of
# the two doors it left the other one unexplained to whoever went there first.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NAME = "EV-3-N3"
OLD_AT = "3층 304호 옆 벽에 붙은 메모"
NEW_AT = "3층 가운데 복도, 서쪽 복도로 가는 길 벽에 붙은 메모"
OLD = "위치: 3층 304호\n확인: 문 안쪽에서 종이 넘기는 소리가 남."
NEW = "위치: 3층 302호, 304호\n확인: 두 집 모두 문 안쪽에서 종이 넘기는 소리가 남."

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
            if r["FoundAt"] != OLD_AT or OLD not in r["RawText"]:
                raise RuntimeError("already applied, or the record no longer reads as expected")
            r["FoundAt"] = NEW_AT
            r["RawText"] = r["RawText"].replace(OLD, NEW)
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
if after[NAME]["FoundAt"] != NEW_AT or NEW not in after[NAME]["RawText"]:
    raise RuntimeError("the change did not land; not saving")
unreal.log_warning(NAME + " -> " + after[NAME]["FoundAt"] + " / " + after[NAME]["RawText"].split("\n")[1])
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
