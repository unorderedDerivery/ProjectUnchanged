# 2026-11-10: explorer notes keep only what was done and what happened; the explorers don't know what the things are.
# Notices are the other side: they know more than we do and say what to do. Adds the elevator notice inside the cars.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

CHANGED = {
    "EV-2-N3": "탐사 04조 / 19:02\n208호는 이쪽이 두드리기 전에 안에서 먼저 두드릴 때가 있다.\n그때 같이 두드린 대원은 손목을 다쳤다.\n소리가 멈춘 뒤에 두드렸을 때는 아무 일도 없었다.",
    "EV-3-N1": "탐사 03조\n붙여 둔 기록이 찢겨 있었다.\n수칙을 적은 쪽도, 도시락 신청을 적은 쪽도 똑같이 찢겼다.\n찢긴 쪽은 문 앞에서도 나오고 복도 끝에서도 나왔다.",
    "EV-3-N2": "탐사 03조\n젖은 매트를 밟은 대원은 발등을 다쳤다. 비는 오지 않았다.\n매트 옆에 둔 화물은 아무 일 없이 놓였다.",
    "EV-3-N3": "탐사 05조 / 20:40\n문 안에서 종이 넘기는 소리가 날 때 상자를 내민 대원은 손가락을 다쳤다.\n소리가 그친 뒤에 둔 상자는 아무 일 없이 놓였다.",
    "EV-3-N4": "탐사 05조 / 21:05\n불이 나갔을 때 걸음을 옮긴 대원만 다쳤다. 그 자리에 서 있던 대원은 무사했다.\n막내는 엘리베이터 쪽으로 뛰었다. 불이 들어왔을 때는 반대쪽 끝에 서 있었다.",
    "EV-4-N2": "탐사 06조\n신발 코가 복도 쪽을 향한 집 앞에 화물을 둔 대원은 발등을 밟혔다.\n보고 있는 동안에는 신발이 돌아가지 않았다. 눈을 떼면 돌아가 있었다.\n4층에 신발을 신고 들어간 사람은 없다.",
}

NEW_ROWS = [{
    "Name": "EV-L-04",
    "FoundAt": "엘리베이터 안 게시문",
    "AppliesToFloor": "F1",
    "Medium": "PostedNotice",
    "ClaimedAuthor": "관리실",
    "ClaimedTime": "unknown",
    "RawText": "[엘리베이터 이용 안내]\n1. 도착음이 두 번 울리면 내리지 마십시오.\n2. 문이 닫혔다가 다시 열리며 도착음이 한 번 울리면 내리십시오.\n\n수칙은 변경되지 않았습니다.",
    "RecoveryDay": 0,
    "DesignNote": "관리실 게시문, 진짜. 모든 엘리베이터 칸 뒷벽에 1일차부터 있다. 도착음 두 번 수칙(REV_DOUBLE_CHIME)은 3일차부터 일어난다.",
}]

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
    names = {r["Name"] for r in rows}
    if "EV-L-04" in names:
        raise RuntimeError("already applied")
    missing = set(CHANGED) - names
    if missing:
        raise RuntimeError(f"missing rows: {sorted(missing)}")
    out = []
    for r in rows:
        r = dict(r)
        if r["Name"] in CHANGED:
            r["RawText"] = CHANGED[r["Name"]]
        out.append(r)
    return out + NEW_ROWS


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for r in wanted:
    if after.get(r["Name"], {}).get("RawText") != r["RawText"]:
        raise RuntimeError(f"row {r['Name']} did not land; not saving")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("the table could not be saved; is the editor open?")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
