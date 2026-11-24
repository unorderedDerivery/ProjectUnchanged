# One-time update after the 2026-11-09 playtest: rewrites five records and adds four.
# Reads the asset itself, so edits made in the editor to other rows are kept, and refuses to run twice.
# Also writes the same rows into the seed json.
#
# Run in the editor's Python console, or with the editor closed:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

# full replacement text for existing rows; other fields stay as they are
CHANGED = {
    "EV-L-01": {
        "RawText": "[업무 안내]\n근무 전 1층 관리실의 세대 대장을 확인하고 촬영하십시오.\n화물은 1층 카운터에서 수령합니다.\n각 층의 배송 수칙은 해당 층 게시판을 확인하십시오.\n배송 전 해당 층의 게시판과 대피 안내도를 촬영하십시오. 촬영 기록이 없는 배송은 접수되지 않습니다.\n엘리베이터에서는 배정된 층의 버튼만 누르십시오. 1층 버튼은 그날 업무를 마친 뒤에 누르십시오.\n도착음이 두 번 울리면 내리지 말고 같은 층 버튼을 다시 누르십시오.\n탐사 기록은 촬영하여 태블릿으로 공유하고, 원본은 퇴근할 때 회수합니다.\n배송을 모두 마친 뒤, 1층의 회수품을 지참하여 귀환하십시오.",
        "DesignNote": "회사 업무 안내. 근무 시작 시 태블릿에 지급. 관리실 대장과 게시판 촬영을 절차로 요구해 플레이어가 수칙을 보지 않고 지나치지 않게 한다(2026-11-09 플레이 소감).",
    },
    "EV-2-N1": {
        "RawText": "탐사 02조 / 21:14\n204호는 두 번 두드리면 안에서 똑같이 두 번 돌려준다.\n대답이 그칠 때까지 기다린 뒤에 내려놓을 것.\n조장은 대답이 나는 중에 내려놓았다. 그 뒤로 조장의 노크는 늘 두 번 더 들린다.",
        "DesignNote": "탐사자 메모, 진짜. 관리실 수칙에 없는 '대답이 그칠 때까지 기다리기' 힌트. 2회차 회수 대상. 수칙 설명처럼 읽히던 문장을 빼고 202호 메모 길이로 줄였다(2026-11-09).",
    },
    "EV-2-N3": {
        "RawText": "탐사 04조 / 19:02\n208호는 이쪽이 두드리기 전에 안에서 먼저 두드릴 때가 있다.\n나와도 되느냐고 묻는 것이다.\n그때 두드리면 열어 주겠다는 대답이 된다. 멈출 때까지 기다릴 것.",
        "DesignNote": "탐사자 메모, 진짜. 게시판에 없는 수칙. 안에서 먼저 두드리는 것은 질문이고 노크는 허락이 된다. 입주 세대가 없다는 내용은 1층 세대 대장(EV-L-02)으로 옮겼다.",
    },
    "EV-3-01": {
        "RawText": "[3층 배송 수칙]\n1. 문을 두드리지 마십시오.\n2. 화물은 문 앞에 두십시오.\n3. 복도 불이 꺼지면 다시 켜질 때까지 움직이지 마십시오.\n\n수칙은 변경되지 않았습니다.",
        "DesignNote": "관리실 공식 게시문. 진짜. 2층과 정반대라 습관을 시험한다. 3번은 정전 수칙(R3_STILL_IN_DARK).",
    },
    "EV-3-02": {
        "RawText": "[3층 배송 수칙]\n1. 문을 두드리░░ ░십시오.\n2. 화물░ 문 ░에 두░시오.\n3. 복도 불이 꺼░면 다시 켜질 ░까지 움직이░ ░십시오.\n\n수칙은 변경░░ 않았습니다.",
        "DesignNote": "EV-3-01을 괴이가 긁어낸 것. 괴이는 글을 쓰지 않았다. 여러 군데가 긁혀 우연처럼 보이지만 1번과 3번은 반대로 읽힌다. 실제 수칙은 그대로다. 어제 찍은 EV-3-01과 EV-3-N4가 반증이다.",
    },
}

NEW_ROWS = [
    {
        "Name": "EV-L-02",
        "FoundAt": "1층 관리실 책상",
        "AppliesToFloor": "None",
        "Medium": "Ledger",
        "ClaimedAuthor": "관리실",
        "ClaimedTime": "unknown",
        "RawText": "[세대 대장]\n관리실 보관용\n\n2층  201 ~ 209    입주 없음\n3층  301 ~ 309    입주 없음\n4층  401 ~ 409    입주 없음\n5층  501 ~ 509    입주 없음\n6층  601 ~ 609    입주 없음\n7층  701 ~ 709    입주 없음\n8층  801 ~ 809    입주 없음\n\n준공 이후 입주 세대 없음.\n배송 접수: 계속.",
        "RecoveryDay": 0,
        "DesignNote": "관리실 대장. 진짜. 첫 화물 수령 전에 촬영해야 한다. 아무도 살지 않는 건물에 배송을 계속한다는 전제를 시작부터 보여 준다.",
    },
    {
        "Name": "EV-3-N2",
        "FoundAt": "3층 301호 옆 벽에 붙은 메모",
        "AppliesToFloor": "F3",
        "Medium": "HandNote",
        "ClaimedAuthor": "탐사 03조",
        "ClaimedTime": "unknown",
        "RawText": "탐사 03조\n젖은 매트는 밟지 마라.\n비가 오지 않은 날 젖어 있는 건 물이 아니다. 무언가 거기 서 있던 자리다.\n화물은 매트 옆에 둬라. 아직 서 있을지도 모른다.",
        "RecoveryDay": 3,
        "DesignNote": "탐사자 메모, 진짜. 젖은 매트 수칙(R3_NO_WET_MAT) 힌트. 3일차 301호가 젖어 있고 4일차에 304호와 309호가 더 젖는다.",
    },
    {
        "Name": "EV-3-N3",
        "FoundAt": "3층 304호 옆 벽에 붙은 메모",
        "AppliesToFloor": "F3",
        "Medium": "HandNote",
        "ClaimedAuthor": "탐사 05조",
        "ClaimedTime": "unknown",
        "RawText": "탐사 05조 / 20:40\n문 안에서 종이 넘기는 소리가 나면 그 문 앞에는 아무것도 두지 말 것.\n안에서 읽고 있다. 이 층 것은 글을 배우는 중이다.\n읽는 동안 송장 붙은 상자를 내밀면 손가락째 받아 간다.",
        "RecoveryDay": 4,
        "DesignNote": "탐사자 메모, 진짜. 종이 넘기는 소리 수칙(R3_NOT_WHILE_READING). 4일차부터 302호와 304호. 3층 괴이가 글을 배운다는 설정과 이어진다.",
    },
    {
        "Name": "EV-3-N4",
        "FoundAt": "3층 엘리베이터 앞 복도 벽에 붙은 메모",
        "AppliesToFloor": "F3",
        "Medium": "HandNote",
        "ClaimedAuthor": "탐사 05조",
        "ClaimedTime": "unknown",
        "RawText": "탐사 05조 / 21:05\n불이 나가면 그 자리에 설 것.\n어두운 동안 그것은 발소리로 찾아온다.\n막내는 엘리베이터 쪽으로 뛰었다. 불이 들어왔을 때는 반대쪽 끝에 서 있었다.",
        "RecoveryDay": 4,
        "DesignNote": "탐사자 메모, 진짜. 정전 수칙(R3_STILL_IN_DARK). 4일차 게시판은 3번이 반대로 읽히게 긁혀 있어서 이 메모가 반증이 된다.",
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
    names = {row["Name"] for row in rows}
    if names & {row["Name"] for row in NEW_ROWS}:
        raise RuntimeError("new rows already exist; this update has run before")
    missing = set(CHANGED) - names
    if missing:
        raise RuntimeError(f"rows to change are missing: {sorted(missing)}")
    out = []
    for row in rows:
        row = dict(row)
        row.update(CHANGED.get(row["Name"], {}))
        out.append(row)
    return out + NEW_ROWS


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")

after = {row["Name"]: row for row in export_rows(table)}
for row in wanted:
    got = after.get(row["Name"])
    if not got or got["RawText"] != row["RawText"] or got["Medium"] != row["Medium"]:
        raise RuntimeError(f"row {row['Name']} did not land as written; not saving")

unreal.EditorAssetLibrary.save_loaded_asset(table, False)

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")

print("updated", len(after), "rows")
