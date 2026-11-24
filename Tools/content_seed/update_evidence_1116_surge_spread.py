# 2026-11-16: floor 5's swell gathers to the middle of the bar, stands up there and runs out from it over the whole
# floor; only the dead ends at the four tips of the H are out of its way. 10조's report (EV-5-N3) says so.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NAME = "EV-5-N3"
OLD = ("확인: 가운데 복도의 물이 한쪽 끝으로 빠진 뒤, 그 끝에서 벽에서 벽까지 솟아 복도를 따라 밀려옴.\n"
       "사례 1. 그때 가운데 복도에 서 있던 대원 → 물에 쓸려 넘어짐. 발목 부상.\n"
       "사례 2. 물이 빠지는 것을 보고 옆 복도로 비켜 선 대원 → 이상 없음.")
NEW = ("확인: 복도의 물이 가운데 복도 한가운데로 모여 솟은 뒤, 무너지며 사방으로 쏟아져 나옴.\n"
       "사례 1. 그때 복도에 서 있던 대원 → 물에 쓸려 넘어짐. 발목 부상.\n"
       "사례 2. 물이 모이는 것을 보고 복도 끝 막다른 곳으로 들어간 대원 → 이상 없음.")
OLD_NOTE = "솟은 물이 지나갈 때 가운데 복도에 서 있지 않는다. 화물과는 상관없다."
NEW_NOTE = "솟은 물이 쏟아져 나올 때 복도에 서 있지 않는다. H자 네 끝의 막다른 곳만 안전하다. 화물과는 상관없다."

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
            if OLD not in r["RawText"]:
                raise RuntimeError("already applied, or the report no longer reads as expected")
            r["RawText"] = r["RawText"].replace(OLD, NEW)
            r["DesignNote"] = r["DesignNote"].replace(OLD_NOTE, NEW_NOTE)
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
if NEW not in after[NAME]["RawText"]:
    raise RuntimeError("the change did not land; not saving")
unreal.log_warning(NAME + " -> " + after[NAME]["RawText"].split("\n")[2])
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
