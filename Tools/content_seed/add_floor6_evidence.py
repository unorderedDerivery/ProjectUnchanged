# 2026-11-12: floor 6 (days 9 and 10), first pass, after Docs/기획/수칙과_퍼즐_풀이.html.
# Two boards side by side; a sheet between them whose six lines are out of order (sorted by their times, the first
# letters read 비친쪽이진짜); notes that hang in pairs saying opposite things. The misspelt syllable of this floor is 쥴 (줄),
# on both sheets of a pair: what copies here copies the mistake too.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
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


REAL = "진짜. 물에 비치는 쪽."
COPY = "괴이가 낱말의 자리를 바꿔 베낀 것. 물에 비치지 않는다. 내용이 진짜와 정반대."

NEW_ROWS = [
    row("EV-6-MAP", "6층 엘리베이터 앞 벽", "F6", "FloorMap", "관리실",
        "[6층 대피 안내도]\n화재 시 엘리베이터를 이용하지 마십시오.\n가까운 계단으로 대피하십시오.",
        0, "다른 층과 같은 평면도. 진짜. 가운데 복도의 열 번째 문은 그려져 있지 않다."),
    row("EV-6-01", "6층 엘리베이터 앞 게시판 (왼쪽)", "F6", "PostedNotice", "관리실",
        "[6층 배송 수칙]\n1. 화물은 문 옆 선반 위에 두십시오.\n2. 화물을 물에 담그지 마십시오.\n3. 물이 벽의 빨간 줄을 넘으면 계단참으로 올라가십시오. 다시 내려오면 물은 낮아져 있습니다.\n\n수칙은 변경되지 않았습니다.",
        0, "관리실 게시판, 진짜. 두 게시판 가운데 물에 비치는 쪽. 수칙 3은 R6_LEAVE_AT_LINE."),
    row("EV-6-02", "6층 엘리베이터 앞 게시판 (오른쪽)", "F6", "PostedNotice", "관리실",
        "[6층 배송 수칙]\n1. 화물은 물에 두십시오.\n2. 화물을 문 옆 선반 위에 담그지 마십시오.\n3. 물이 계단참을 넘으면 벽의 빨간 줄로 올라가십시오. 다시 내려오면 물은 낮아져 있습니다.\n\n수칙은 변경되지 않았습니다.",
        0, "괴이의 사본. 같은 낱말을 엉뚱한 자리에 끼워 넣었다. 끝줄까지 베껴서 5층의 기준(끝줄)이 통하지 않는다. 물에 비치지 않는다."),
    row("EV-6-N1", "6층 두 게시판 사이에 붙은 종이", "F6", "HandNote", "탐사 12조",
        "탐사 12조\n\n이 층에는 게시판이 둘이고 적힌 말이 다르다. (20:40)\n짜 맞춰 읽는다. 차례는 적은 시각이다. (21:03)\n비가 새듯 천장에서 물이 떨어진다. (20:05)\n진흙 묻은 손으로 오른쪽 것을 짚은 대원은 손을 다쳤다. (20:52)\n친 줄보다 물이 올라와 계단참에 다녀왔다. (20:12)\n쪽지를 붙일 마른 벽이 여기뿐이다. (20:31)",
        9, "줄의 자리가 뒤섞여 있다. 줄 끝의 시각 순으로 다시 놓고 첫 글자를 읽으면 비친쪽이진짜. 이 층의 세로 읽기는 이것 하나."),
    row("EV-6-N2", "6층 서쪽 복도 603호 옆 벽에 붙은 메모", "F6", "HandNote", "탐사 12조",
        "탐사 12조 / 20:20\n603호 앞에 선반이 둘이었다.\n낮은 선반에 둔 대원은 팔을 다쳤다.\n높은 선반에 둔 상자는 그대로 놓였다.\n선반 둘이 문 양옆에 한 쥴로 달려 있었다.",
        9, REAL + " 낮은 선반에 두지 않는다(R6_REAL_SHELF). '쥴'은 일부러 틀린 글자(고치면 '줄').", "20:20"),
    row("EV-6-N2B", "6층 서쪽 복도 603호 옆 벽에 붙은 메모 (둘째 장)", "F6", "HandNote", "탐사 12조",
        "탐사 12조 / 20:20\n603호 앞에 선반이 둘이었다.\n높은 선반에 둔 대원은 팔을 다쳤다.\n낮은 선반에 둔 상자는 그대로 놓였다.\n선반 둘이 문 양옆에 한 쥴로 달려 있었다.",
        9, COPY, "20:20"),
    row("EV-6-N3", "6층 가운데 복도 북쪽 벽에 붙은 메모", "F6", "HandNote", "탐사 12조",
        "탐사 12조 / 20:45\n605호가 둘이었다.\n문패가 문 옆 벽에 붙은 쪽에 둔 대원은 손목을 다쳤다.\n문패가 문 위쪽 가운데에 붙은 쪽에 둔 상자는 그대로 놓였다.",
        9, REAL + " 같은 호수의 문이 둘이면 문패가 제자리에 붙은 쪽(R4_NOT_ON_MAP을 6층에서 다시 씀).", "20:45"),
    row("EV-6-N3B", "6층 가운데 복도 북쪽 벽에 붙은 메모 (둘째 장)", "F6", "HandNote", "탐사 12조",
        "탐사 12조 / 20:45\n605호가 둘이었다.\n문패가 문 위쪽 가운데에 붙은 쪽에 둔 대원은 손목을 다쳤다.\n문패가 문 옆 벽에 붙은 쪽에 둔 상자는 그대로 놓였다.",
        9, COPY, "20:45"),
    row("EV-6-N4", "6층 엘리베이터 앞 벽에 붙은 메모", "F6", "HandNote", "탐사 12조",
        "탐사 12조 / 19:10\n송장이 옆면에 붙은 상자가 하나 섞여 있었다.\n그것을 선반에 올린 대원은 손을 다쳤다.\n들고 내려가 카운터에 되돌려 놓은 대원은 아무 일 없었다.",
        10, REAL + " 10일차. 송장이 엉뚱한 면에 붙은 화물은 두지 않고 카운터에 되돌린다(R4_ERASED_LABEL을 다시 씀).", "19:10"),
    row("EV-6-N4B", "6층 엘리베이터 앞 벽에 붙은 메모 (둘째 장)", "F6", "HandNote", "탐사 12조",
        "탐사 12조 / 19:10\n송장이 옆면에 붙은 상자가 하나 섞여 있었다.\n들고 내려가 카운터에 되돌려 놓은 대원은 손을 다쳤다.\n그것을 선반에 올린 대원은 아무 일 없었다.",
        10, COPY, "19:10"),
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
    if {r["Name"] for r in rows} & {r["Name"] for r in NEW_ROWS}:
        raise RuntimeError("already applied")
    return list(rows) + NEW_ROWS


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for r in NEW_ROWS:
    if after.get(r["Name"], {}).get("RawText") != r["RawText"]:
        raise RuntimeError(r["Name"] + " did not land; not saving")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
