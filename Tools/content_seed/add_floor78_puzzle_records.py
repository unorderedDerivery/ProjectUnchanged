# 2026-11-20: floors 7 and 8, the records that come with the puzzles (Docs/기획/7-8층_기획서.html).
#  - EV-8-N7 / EV-8-N7G: 11조's letter under the fixed green lamp on the way to 807. Read under white light it says the
#    fourth line is not to be followed; under the green only its red letters are left: 여덟층넷째는참. The building swaps
#    which of the two the paper is while that lamp is green (AUnchangedVilla::TickMazeGreen).
#  - EV-8-T1: the right half of 11조's torn note, on floor 8 from day 12. Read beside the left half (EV-7-T1).
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

HEAD = "다음 조에게 · 탐사 11조 · 접수 08-7\n\n"


def row(name, floor, found, medium, author, text, day, note):
    return {"Name": name, "FoundAt": found, "AppliesToFloor": floor, "Medium": medium, "ClaimedAuthor": author,
            "ClaimedTime": "unknown", "RawText": text, "RecoveryDay": day, "DesignNote": note}


NEW = [
    row("EV-8-N7", "F8", "8층 807호 가는 길, 초록 등 바로 아래 벽", "HandNote", "탐사 11조",
        HEAD + "여기 게시판도 손을 탔다. 문 여덟을 지나며 확인했다. 아래층과 같다. 넷째 줄은 우리가 올 때 없었다. "
        "둘째 날에 생긴 줄이다. 우리는 따르지 않았다. 참고할 것.", 11,
        "진짜. 흰 등 아래에서 읽은 글. 겉글은 넷째 줄을 따르지 말라고 한다. 붉은 글자(여 덟 층 넷 째 는 참)는 초록 빛 아래에서만 남는다(EV-8-N7G). 참고작 '이동 시기능 검사지'."),
    row("EV-8-N7G", "F8", "8층 807호 가는 길, 초록 등 바로 아래 벽 (초록 빛 아래)", "HandNote", "탐사 11조",
        HEAD + "여　　　　덟　　　　층　　　　　　　넷　　　　　　째　　　　　는　　　　참", 11,
        "같은 종이를 초록 등이 켜진 동안 읽은 것. 붉은 글자만 남는다: 여덟층넷째는참. 그것은 자기 불빛 아래에서 무엇이 보이는지 모른다."),
    row("EV-8-T1", "F8", "8층 안쪽 계단 앞 바닥의 찢긴 종이 (오른쪽 반)", "TornPage", "탐사 11조",
        "1조\n떼지 않고 한 바퀴 돌았다고 했다.\n이 아니라 끝에서부터 읽으라고 했다.\n처음 준 업무 안내로 읽는다. 꺾쇠 제목, 문장, 글자.", 12,
        "세로로 찢긴 11조 메모의 오른쪽 반. 12일차부터. 왼쪽 반(EV-7-T1)과 줄마다 이어 읽는다: 탐사 11조 / 13조는 벽에서 손을 떼지 않고 한 바퀴 돌았다고 했다 / 읽을 때는 처음이 아니라 끝에서부터 / 벽에 박힌 상자의 번호는 회사가 처음 준 업무 안내로 읽는다."),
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
    clash = sorted({r["Name"] for r in rows} & {r["Name"] for r in NEW})
    if clash:
        raise RuntimeError("already applied: %s" % clash)
    template = next(r for r in rows if r["Name"] == "EV-6-N7")
    out = [dict(r) for r in rows]
    for new in NEW:
        r = dict(template)
        r.update(new)
        out.append(r)
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for new in NEW:
    for field, value in new.items():
        if after.get(new["Name"], {}).get(field) != value:
            raise RuntimeError("the change did not land for %s.%s; not saving" % (new["Name"], field))
unreal.log_warning("ADDED=%d" % len(NEW))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
