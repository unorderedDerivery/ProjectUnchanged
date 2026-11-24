# One-time migration: appends the floor 4 records (days 5 and 6) to DT_UnchangedEvidence and the seed json.
# Reads the asset itself, so edits made in the editor are kept, and refuses to run twice.
#
# Run (editor closed):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")


def row(name, found_at, floor, medium, author, text, day, note, time="unknown"):
    return {
        "Name": name, "FoundAt": found_at, "AppliesToFloor": floor, "Medium": medium,
        "ClaimedAuthor": author, "ClaimedTime": time, "RawText": text, "RecoveryDay": day, "DesignNote": note,
    }


NEW_ROWS = [
    row("EV-L-03", "1층 로비 게시판", "F1", "PostedNotice", "관리실",
        "[엘리베이터 점검 안내]\n엘리베이터 점검 중입니다. 계단을 이용하십시오.\n1. 한 계단으로 세 층 이상 오르지 마십시오. 중간 층에서 반대편 비상구로 옮겨 타십시오.\n2. 계단에서는 뒤를 돌아보지 마십시오.\n\n점검은 곧 끝납니다.",
        0, "관리실 공식 안내, 진짜. 5일차부터 1층 게시판. 계단 수칙 두 개(RST_THREE_FLOORS, RST_NO_LOOK_BACK). 1층에서 4층으로 가려면 중앙 계단으로 3층까지 오른 뒤 3층 복도를 지나 동쪽 비상구로 옮겨 타야 해서 3층 수칙을 다시 겪는다."),
    row("EV-4-01", "4층 엘리베이터 앞 게시판", "F4", "PostedNotice", "관리실",
        "[4층 배송 수칙]\n1. 화물은 문 앞에 두십시오. 두드리지 않아도 됩니다.\n2. 대피 안내도에 없는 문에는 다가가지 마십시오. 맞은편 벽을 따라 지나가십시오.\n3. 문 앞 신발이 복도 쪽을 향해 있으면 그 문에 화물을 두지 마십시오.\n\n수칙은 변경되지 않았습니다.",
        0, "관리실 공식 게시문, 진짜. 5일차. 두드리는 것은 4층에서 아무 일도 일으키지 않는다(2층·3층 습관이 어느 쪽이든 괜찮다)."),
    row("EV-4-02", "4층 엘리베이터 앞 게시판", "F4", "PostedNotice", "관리실",
        "[4층 배송 수칙]\n1. 화물은 문 앞에 두십시오. 두드리지 않아도 됩니다.\n\n3. 문 앞 신발이 복도 쪽을 향해 있으면 그 문에 화물을 두지 마십시오.\n\n수칙은 변경되지 않았습니다.",
        0, "EV-4-01에서 2번이 흔적 없이 지워진 것. 3층은 아무 데나 긁었지만 4층은 한 줄만 깨끗이 지운다. 6일차에 안내도에 없는 문이 404호 문패를 다는 날과 겹친다. 번호가 1, 3으로 건너뛰는 것과 어제 사진이 반증이다."),
    row("EV-4-MAP", "4층 엘리베이터 앞 벽", "F4", "FloorMap", "관리실",
        "[4층 대피 안내도]\n화재 시 엘리베이터를 이용하지 마십시오.\n가까운 계단으로 대피하십시오.",
        0, "다른 층과 같은 평면도. 진짜. 가운데 복도의 문은 그려져 있지 않다. 이 그림이 4층 수칙 2번의 기준이다."),
    row("EV-4-N1", "4층 게시판 옆 벽에 붙은 메모", "F4", "HandNote", "탐사 06조",
        "탐사 06조 / 22:10\n가운데 복도에 문이 하나 있다. 안내도에는 없다.\n문패는 올 때마다 다르다. 오늘은 410이었다.\n그 앞을 지난 대원의 소매에 손가락 자국이 남았다.",
        5, "탐사자 메모, 진짜. 안내도에 없는 문(R4_NOT_ON_MAP)이 왜 위험한지와, 문패가 바뀐다는 것을 미리 알린다.", "22:10"),
    row("EV-4-N2", "4층 서쪽 복도 403호 옆 벽에 붙은 메모", "F4", "HandNote", "탐사 06조",
        "탐사 06조\n신발 코가 복도 쪽으로 돌아가 있으면 그 집 앞에 아무것도 두지 마라. 나오려는 참이다.\n보고 있는 동안에는 돌아가지 않는다. 눈을 떼면 돌아가 있다.\n4층에 신발을 신고 들어간 사람은 없다.",
        5, "탐사자 메모, 진짜. 신발 수칙(R4_SHOES_OUT)의 이유와, 보는 동안에는 돌지 않는다는 공략. 아무도 살지 않는 건물이라는 전제를 다시 짚는다."),
    row("EV-4-N3", "4층 가운데 복도 남쪽 벽에 붙은 메모", "F4", "HandNote", "탐사 08조",
        "탐사 08조 / 20:15\n문패가 같은 문이 둘이었다.\n안내도와 06조 기록을 맞춰 보고 나서야 어느 쪽인지 알았다.\n게시판 수칙이 하나 모자란다. 지운 자국은 없다.",
        6, "탐사자 메모, 진짜. 6일차. 가짜 404호와 지워진 2번을 알아챌 실마리. 답을 직접 말하지 않고 대조할 대상을 가리킨다.", "20:15"),
    row("EV-4-T1", "4층 동쪽 비상구 앞 바닥", "F4", "TornPage", "불명",
        "탐사 07조 / 23:40\n계단에서 발소리가 하나 더 들렸다.\n우리 걸음보다 한 박자 늦게.",
        5, "위쪽. EV-4-T2와 이어진다. 계단 뒤돌아보기 수칙의 이유. 동쪽 계단으로 4층에 들어서자마자 보이는 자리."),
    row("EV-4-T2", "4층 중앙 계단 앞 바닥", "F4", "TornPage", "불명",
        "돌아본 대원은 계단참에 남았다.\n지금도 거기서 올려다보고 있다.",
        5, "아래쪽. EV-4-T1과 이어진다."),
    row("EV-4-T3", "4층 엘리베이터 앞 바닥", "F4", "TornPage", "불명",
        "엘리베이터 점검표\n4월  이상 없음\n5월  이상 없음\n6월  이상 없음\n7월",
        5, "이어지는 곳이 없는 종이. 점검이 끝나지 않는다는 느낌만 준다. 4층의 괴이도 아직 마구잡이로 찢는다."),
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


table = unreal.load_asset(ASSET)
before = export_rows(table)
if {r["Name"] for r in before} & {r["Name"] for r in NEW_ROWS}:
    raise RuntimeError("floor 4 rows already exist; not touching the table")

wanted = before + NEW_ROWS
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")

after = {r["Name"]: r for r in export_rows(table)}
for r in wanted:
    got = after.get(r["Name"])
    if not got or got["RawText"] != r["RawText"] or got["Medium"] != r["Medium"] or int(got["RecoveryDay"]) != int(r["RecoveryDay"]):
        raise RuntimeError(f"row {r['Name']} did not land as written; not saving")

unreal.EditorAssetLibrary.save_loaded_asset(table, False)

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(seed + NEW_ROWS, f, ensure_ascii=False, indent=2)
    f.write("\n")

print("floor 4 rows added:", len(after))
