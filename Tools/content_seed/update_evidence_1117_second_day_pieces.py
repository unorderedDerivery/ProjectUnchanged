# 2026-11-17: a floor's second day has records of its own again, and how many differs from floor to floor (3, 1, 3, 2
# on floors 3 to 6; floor 2 is the tutorial and keeps its own way). They are not posted overnight by nobody: the thing on
# the floor is what carries paper about, and what it had on the first day lies in the corridor on the second, after
# each floor's habit.
#   floor 3 tears and scatters: the lower pieces of two torn reports and the lunch order turn up on day 4. The report on
#           the pages turning (EV-3-N3) becomes two torn pieces for this; EV-3-T6 is its lower piece
#   floor 4 takes one of what belongs together: the lower piece about the blinking lamps turns up on day 6
#   floor 5 copies: the two photos it had turn up on day 8 together with two more sheets it made itself
#   floor 6 copies and turns round: the report on the second stair door and the copy of it turn up together on day 10
# What turns up on a second day is never the only word on that day's danger: the upper piece, read the day before,
# already says that something happens. On floors 5 and 6 the second day's paper is real and made up mixed, so the day
# a sheet appears tells nothing about it.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

# name: (the day it lay there from, the day it does now)
DAYS = {
    "EV-3-T2": (3, 4), "EV-3-T3": (3, 4),
    "EV-4-T5": (5, 6),
    "EV-5-N8": (7, 8), "EV-5-C2": (7, 8), "EV-5-C3": (7, 8),
    "EV-6-N5": (9, 10), "EV-6-N5B": (9, 10),
}

SPLIT = "EV-3-N3"
SPLIT_OLD = ("현장 보고 · 탐사 05조 · 20:40\n위치: 3층 304호\n확인: 문 안쪽에서 종이 넘기는 소리가 남.\n"
             "사례 1. 소리가 나는 중 상자를 내밂 → 대원 손가락 부상.\n사례 2. 소리가 그친 뒤 적재 → 이상 없음.")
UPPER = {
    "Medium": "TornPage", "ClaimedAuthor": "불명", "ClaimedTime": "unknown",
    "FoundAt": "3층 가운데 복도 바닥",
    "RawText": "현장 보고 · 탐사 05조 · 20:40\n위치: 3층 304호\n확인: 문 안쪽에서 종이 넘기는 소리가 남.\n사례 1. 소리가 나는 중 상자를 내밂 →",
    "DesignNote": "위쪽. EV-3-T6과 이어진다. 종이 넘기는 소리 수칙(R3_NOT_WHILE_READING). 3일차에 읽고 302·304호 앞을 지나며 "
                  "듣는다. 이 조각만으로 '소리가 나는 동안 내밀면 무슨 일이 난다'까지 읽힌다. 5층의 흉내 낸 보고(EV-5-C2)가 "
                  "이 조각의 '확인:' 줄을 통째로 옮겼다.",
}
LOWER = {
    "Name": "EV-3-T6", "AppliesToFloor": "F3", "Medium": "TornPage", "ClaimedAuthor": "불명", "ClaimedTime": "unknown",
    "FoundAt": "3층 게시판 앞 바닥", "RecoveryDay": 4,
    "RawText": "손가락이 문틈 쪽으로 당겨짐. 대원 손가락 부상.\n사례 2. 소리가 그친 뒤 적재 → 이상 없음.",
    "DesignNote": "아래쪽. EV-3-N3과 이어진다. 4일차에 가운데 복도에 떨어져 있다: 그것이 가져갔다가 흘린 조각. "
                  "첫 줄이 다른 아래쪽 조각들과 같지 않게 시작한다.",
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
    if any(r["Name"] == LOWER["Name"] for r in rows):
        raise RuntimeError("already applied")
    out = []
    moved = 0
    split = False
    for r in rows:
        r = dict(r)
        days = DAYS.get(r["Name"])
        if days:
            if r["RecoveryDay"] != days[0]:
                raise RuntimeError(r["Name"] + " is not on day " + str(days[0]))
            r["RecoveryDay"] = days[1]
            moved += 1
        out.append(r)
        if r["Name"] == SPLIT:
            if r["RawText"] != SPLIT_OLD or r["RecoveryDay"] != 3:
                raise RuntimeError(SPLIT + " no longer reads as expected")
            r.update(UPPER)
            lower = dict(r)
            lower.update(LOWER)
            out.append(lower)
            split = True
    if moved != len(DAYS) or not split:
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
if after[SPLIT]["RawText"] != UPPER["RawText"] or after.get(LOWER["Name"], {}).get("RawText") != LOWER["RawText"]:
    raise RuntimeError("the split did not land; not saving")
unreal.log_warning("second-day pieces in, rows: " + str(len(after)))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
