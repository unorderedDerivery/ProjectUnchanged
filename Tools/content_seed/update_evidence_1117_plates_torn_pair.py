# 2026-11-17: floor 3's two torn pieces about knocking (EV-3-T5 above, EV-3-T2 below) said what the board already says
# in its first line. They carry the floor's new rule instead: on the second visit two plates hang on each other's doors
# (307 and 308, UnchangedDemoContent.cpp), and the cargo goes by the floor's plan, not by the plate. Read on day 3,
# met on day 4. The pieces lie where they lay, in the east wing.
# The lower piece does not begin "대원 손목 부상." as the lower piece about the lit door does (EV-3-T4): two pieces that
# began alike were taken for one record lying in two places.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

CHANGES = {
    "EV-3-T5": {
        "old": "확인: 대원 1명이 습관대로 문을 노크함.",
        "RawText": "현장 보고 · 탐사 03조 · 19:52\n"
                   "확인: 문패 2개가 서로 바뀌어 달려 있음. 1개는 거꾸로임.\n"
                   "사례 1. 문패에 적힌 호수대로 적재 →",
        "DesignNote": "위쪽. EV-3-T2와 이어진다. 뒤바뀐 문패 수칙(R3_PLATE_BY_PLAN)을 하루 앞서 알린다: 4일차에 307호와 308호의 "
                      "문패가 서로 바뀌어 달려 있고 308호 자리의 것은 거꾸로다. 이 조각만으로 '문패대로 두면 무슨 일이 난다'까지 읽힌다.",
    },
    "EV-3-T2": {
        "old": "노크한 손의 손목이 꺾인 채로 확인됨.",
        "RawText": "문이 한 뼘 열렸다 닫힘. 대원 손목 부상.\n"
                   "사례 2. 대피 안내도의 자리대로 적재 → 이상 없음.",
        "DesignNote": "아래쪽. EV-3-T5와 이어진다. 믿을 것은 문패가 아니라 대피 안내도의 자리라는 것. "
                      "첫 줄이 불 켜진 문의 아래쪽(EV-3-T4, '대원 손목 부상.')과 같지 않게 시작한다.",
    },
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
        change = CHANGES.get(r["Name"])
        if change:
            if change["old"] not in r["RawText"]:
                raise RuntimeError("already applied, or " + r["Name"] + " no longer reads as expected")
            r["RawText"] = change["RawText"]
            r["DesignNote"] = change["DesignNote"]
            done += 1
        out.append(r)
    if done != len(CHANGES):
        raise RuntimeError("a piece is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for name, change in CHANGES.items():
    if after[name]["RawText"] != change["RawText"]:
        raise RuntimeError(name + " did not land; not saving")
unreal.log_warning("EV-3-T5 / EV-3-T2 -> " + after["EV-3-T5"]["RawText"].split("\n")[1])
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
