# One-time migration: appends the floor 5 records (days 7 and 8) to DT_UnchangedEvidence and the seed json.
# Reads the asset itself, so edits made in the editor are kept, and refuses to run twice.
#
# Run (editor closed) and check that SAVED=True is logged:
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
    row("EV-5-01", "5층 엘리베이터 앞 게시판", "F5", "PostedNotice", "관리실",
        "[5층 배송 수칙]\n1. 화물은 문 앞 문턱 위에 두십시오. 두드리지 않아도 됩니다.\n2. 문 아래에서 물결이 번져 나오는 동안에는 그 문에 화물을 두지 마십시오. 물결이 멎은 뒤에 두십시오.\n3. 문턱이 물에 잠겨 있으면 그 문에 화물을 두지 마십시오. 화물이 물에 닿아서는 안 됩니다.\n4. 물에 떠 있는 상자는 건지지 마십시오. 이 층에 배정된 화물은 귀하가 들고 온 것이 전부입니다.\n\n수칙은 변경되지 않았습니다.",
        0, "관리실 공식 게시문, 진짜. 7일차와 8일차 모두 같다. 5층은 걷는 것으로는 피해를 주지 않는다. 문 앞에서 물을 보고 판단하는 층이다(R5_NOT_WHILE_RIPPLING, R5_DRY_SILL, R5_NO_FLOATING_BOX). 물이 왜 있는지는 말하지 않는다."),
    row("EV-5-MAP", "5층 엘리베이터 앞 벽", "F5", "FloorMap", "관리실",
        "[5층 대피 안내도]\n화재 시 엘리베이터를 이용하지 마십시오.\n가까운 계단으로 대피하십시오.",
        0, "다른 층과 같은 평면도. 진짜. 물은 그려져 있지 않다."),
    row("EV-5-N1", "5층 게시판 옆 벽에 붙은 메모", "F5", "HandNote", "탐사 09조",
        "탐사 09조 / 21:30\n5층 복도에 물이 차 있다. 발목까지 온다.\n계단에는 한 방울도 흘러내리지 않았다. 천장은 말라 있다.\n물은 가만히 두어도 높아졌다가 낮아진다.",
        7, "탐사자 메모, 진짜. 본 것만 적는다. 물이 들어올 곳이 없다는 것과, 수위가 저절로 오르내린다는 것(문턱 수칙의 실마리).", "21:30"),
    row("EV-5-N2", "5층 북서쪽 복도 502호 옆 벽에 붙은 메모", "F5", "HandNote", "탐사 09조",
        "탐사 09조\n502호 문 아래에서 물결이 나올 때 상자를 올린 대원은 발목을 잡혔다.\n물결이 멎은 뒤에 올린 상자는 그대로 있었다.\n문턱이 잠긴 집에 둔 상자는 물에 닿자마자 손에서 당겨졌다.",
        7, "탐사자 메모, 진짜. 물결 수칙과 문턱 수칙을 한 일과 결과로만 적는다. 문 안에 무엇이 있는지는 적지 않는다."),
    row("EV-5-N3", "5층 가운데 복도 남쪽 벽에 붙은 메모", "F5", "HandNote", "탐사 10조",
        "탐사 10조 / 19:50\n가운데 복도에 상자가 떠 있었다. 우리가 받아 온 것과 같은 상자였다.\n건진 대원은 손목에 손자국이 남았다. 상자는 다시 가라앉았다.\n다음 날 같은 자리에 또 떠 있었다.",
        8, "탐사자 메모, 진짜. 8일차. 떠 있는 상자 수칙의 결과와, 건져도 다음 날 다시 있다는 것.", "19:50"),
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
    raise RuntimeError("floor 5 rows already exist; not touching the table")

wanted = before + NEW_ROWS
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")

after = {r["Name"]: r for r in export_rows(table)}
for r in wanted:
    got = after.get(r["Name"])
    if not got or got["RawText"] != r["RawText"] or got["Medium"] != r["Medium"] or int(got["RecoveryDay"]) != int(r["RecoveryDay"]):
        raise RuntimeError(f"row {r['Name']} did not land as written; not saving")

saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("the table could not be saved; is the editor open?")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(seed + NEW_ROWS, f, ensure_ascii=False, indent=2)
    f.write("\n")
