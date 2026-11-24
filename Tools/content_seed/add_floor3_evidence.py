# One-time migration: appends the floor 3 records to the existing DT_UnchangedEvidence asset and the seed json.
# Reads the asset itself, so edits made in the editor are kept, and stops if an existing row would change.
#
# Run (editor closed):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NEW_ROWS = [
    {
        "Name": "EV-3-01",
        "FoundAt": "3층 엘리베이터 앞 게시판",
        "AppliesToFloor": "F3",
        "Medium": "PostedNotice",
        "ClaimedAuthor": "관리실",
        "ClaimedTime": "unknown",
        "RawText": "[3층 배송 수칙]\n1. 문을 두드리지 마십시오.\n2. 화물은 문 앞에 두십시오.\n\n수칙은 변경되지 않았습니다.",
        "RecoveryDay": 0,
        "DesignNote": "관리실 공식 게시문. 진짜. 2층과 정반대라 습관을 시험한다.",
    },
    {
        "Name": "EV-3-02",
        "FoundAt": "3층 엘리베이터 앞 게시판 (긁힌 자국)",
        "AppliesToFloor": "F3",
        "Medium": "PostedNotice",
        "ClaimedAuthor": "관리실",
        "ClaimedTime": "unknown",
        "RawText": "[3층 배송 수칙]\n1. 문을 두드리░░ ░십시오.\n2. 화물░ 문 ░에 두░시오.\n\n수칙은 변경░░ 않았습니다.",
        "RecoveryDay": 0,
        "DesignNote": "EV-3-01을 괴이가 긁어낸 것. 괴이는 글을 쓰지 않았다. 여러 군데가 긁혀 우연처럼 보이지만 1번은 반대로 읽힌다. 실제 수칙은 그대로다.",
    },
    {
        "Name": "EV-3-N1",
        "FoundAt": "3층 복도 끝 벽에 붙은 메모",
        "AppliesToFloor": "F3",
        "Medium": "HandNote",
        "ClaimedAuthor": "탐사 03조",
        "ClaimedTime": "날짜 불명",
        "RawText": "탐사 03조\n게시판이 바뀌면 먼저 찍어 둔 사진과 비교할 것.",
        "RecoveryDay": 4,
        "DesignNote": "탐사자 메모, 진짜. 긁힌 게시판을 의심하게 만든다. 4일차 회수 대상.",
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


table = unreal.load_asset(ASSET)
before = export_rows(table)
if {row["Name"] for row in before} & {row["Name"] for row in NEW_ROWS}:
    raise RuntimeError("floor 3 rows already exist; not touching the table")

wanted = before + NEW_ROWS
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")

after = export_rows(table)
if {row["Name"]: row for row in after} != {row["Name"]: row for row in wanted}:
    raise RuntimeError("table changed in an unexpected way; not saving")

unreal.EditorAssetLibrary.save_loaded_asset(table, False)

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(seed + NEW_ROWS, f, ensure_ascii=False, indent=2)
    f.write("\n")

print("migrated", len(after), "rows:", [row["Name"] for row in after])
