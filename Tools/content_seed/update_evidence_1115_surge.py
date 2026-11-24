# 2026-11-15: floor 5's swell no longer takes cargo set down as it passes; it runs down the middle corridor only and
# takes a flower from whoever stands in it. 10조's report (EV-5-N3) is the record that teaches it, so its two cases change.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NAME = "EV-5-N3"
OLD = ("확인: 복도 끝에서 물이 한 줄로 솟아 이쪽으로 밀려옴.\n"
       "사례 1. 그때 받침에 적재 → 상자가 쓸려 가 복도에 떠 있음.\n"
       "사례 2. 물이 문을 지나간 뒤 적재 → 이상 없음.")
NEW = ("확인: 가운데 복도의 물이 한쪽 끝으로 빠진 뒤, 그 끝에서 벽에서 벽까지 솟아 복도를 따라 밀려옴.\n"
       "사례 1. 그때 가운데 복도에 서 있던 대원 → 물에 쓸려 넘어짐. 발목 부상.\n"
       "사례 2. 물이 빠지는 것을 보고 옆 복도로 비켜 선 대원 → 이상 없음.")
OLD_NOTE = "가운데 세 줄은 밀려오는 물 수칙(R5_NOT_DURING_SURGE)."
NEW_NOTE = "가운데 세 줄은 밀려오는 물 수칙(R5_NOT_DURING_SURGE): 솟은 물이 지나갈 때 가운데 복도에 서 있지 않는다. 화물과는 상관없다."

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
