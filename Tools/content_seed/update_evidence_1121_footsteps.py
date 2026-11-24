# 2026-11-21: the worker's own footsteps become a sign (Docs/기획/발소리_수칙_설계.html).
# Floor 3: the two torn pieces that carried the swapped plates (EV-3-T5 above, EV-3-T2 below) carry the grass underfoot
# instead; the plates no longer change places (UnchangedDemoContent.cpp). The upper piece, found on day 3, already says
# how the sound is got rid of: the rule holds from day 3, and a worker who only knew what not to do could not finish.
# Floor 4: a new report, EV-4-N7, on the bar's north wall (UnchangedVilla.cpp): the steps that stop sounding.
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
        "old": "확인: 문패 2개가 서로 바뀌어 달려 있음.",
        "RawText": "현장 보고 · 탐사 03조 · 19:52\n"
                   "확인: 복도를 걷는데 발밑에서 풀 밟는 소리가 남. 바닥은 그대로임.\n"
                   "사례 1. 비상계단에 들어갔다 나옴. 소리 그침. 적재 → 이상 없음.\n"
                   "사례 2. 소리가 나는 채로 적재 →",
        "DesignNote": "위쪽. EV-3-T2와 이어진다. 풀 밟는 소리 수칙(R3_NOT_ON_GRASS)을 싣는다: 소리가 나는 동안에는 두지 않고, "
                      "비상계단에 들어갔다 나오면 그친다. 수칙이 3일차부터 걸리므로 그치게 하는 법을 이 조각에 먼저 적었다. "
                      "2026-11-21에 뒤바뀐 문패 수칙을 빼고 이 내용으로 바꿨다.",
    },
    "EV-3-T2": {
        "old": "사례 2. 대피 안내도의 자리대로 적재",
        "RawText": "대원 발목 부상.\n"
                   "같은 날 소리가 한 번 더 남. 다시 비상계단에 다녀온 뒤 적재 → 이상 없음.",
        "DesignNote": "아래쪽. EV-3-T5와 이어진다. 소리가 나는 채로 두면 다친다는 것과, 하루에 한 번으로 끝나지 않는다는 것. "
                      "첫 줄이 불 켜진 문의 아래쪽(EV-3-T4, '대원 손목 부상.')과 같지 않다.",
    },
}

NEW_ROWS = [
    {
        "like": "EV-4-N4",
        "Name": "EV-4-N7",
        "FoundAt": "4층 가운데 복도 북쪽 벽에 붙은 메모",
        "ClaimedAuthor": "탐사 06조",
        "ClaimedTime": "20:15",
        "RawText": "현장 보고 · 탐사 06조 · 20:15\n"
                   "위치: 4층 가운데 복도\n"
                   "확인: 걷는 중에 내 발소리가 나지 않는 구간이 있음. 등 소리는 그대로임.\n"
                   "사례 1. 그대로 걸어감 → 세 걸음 뒤 대원 발목 부상.\n"
                   "사례 2. 세 걸음 물러나 기다림. 발소리가 돌아옴. 다시 걸어감 → 이상 없음.",
        "RecoveryDay": 5,
        "DesignNote": "탐사자 메모, 진짜. 발소리가 지워지는 수칙(R4_SILENT_STEPS)을 알리는 유일한 기록. 2026-11-21에 넣었다. "
                      "문패가 지워진 문(EV-4-N6)은 어겨도 다치지 않아 수칙에서 빼고 풍경과 기록으로 남겼다.",
    },
]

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
    names = {r["Name"] for r in rows}
    for new in NEW_ROWS:
        if new["Name"] in names:
            raise RuntimeError("already applied: " + new["Name"] + " is there")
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
        for new in NEW_ROWS:
            if r["Name"] == new["like"]:
                # the same kind of record as the one it follows, with its own words
                row = dict(r)
                row.update({k: v for k, v in new.items() if k != "like"})
                out.append(row)
                done += 1
    if done != len(CHANGES) + len(NEW_ROWS):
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
for new in NEW_ROWS:
    if after.get(new["Name"], {}).get("RawText") != new["RawText"]:
        raise RuntimeError(new["Name"] + " did not land; not saving")
unreal.log_warning("EV-3-T5 -> " + after["EV-3-T5"]["RawText"].split("\n")[1])
unreal.log_warning("EV-4-N7 -> " + after["EV-4-N7"]["RawText"].split("\n")[2])
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
