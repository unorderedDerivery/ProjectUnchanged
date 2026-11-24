# 2026-11-10: the stairs' own notice beside the lobby's stair door, from day 1. The stairs wake up on day 5,
# but the rules were always there. Editor closed; check SAVED=True:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

ROW = {
    "Name": "EV-L-06",
    "FoundAt": "1층 계단 입구 게시판",
    "AppliesToFloor": "F1",
    "Medium": "PostedNotice",
    "ClaimedAuthor": "관리실",
    "ClaimedTime": "unknown",
    "RawText": "[계단 이용 안내]\n1. 한 계단으로 세 층 이상 오르지 마십시오. 중간 층에서 반대편 비상구로 옮겨 타십시오.\n2. 계단에서는 뒤를 돌아보지 마십시오.\n\n수칙은 변경되지 않았습니다.",
    "RecoveryDay": 0,
    "DesignNote": "관리실 게시문, 진짜. 1층 계단 입구 옆에 1일차부터 있고 시작할 때 태블릿에도 있다. 계단 수칙(RST_THREE_FLOORS, RST_NO_LOOK_BACK)은 5일차부터 일어난다. 계단을 오르기 전에 볼 수 있어야 한다는 플레이 소감(2026-11-10)으로 넣었다."
}

lib = unreal.DataTableFunctionLibrary


def export_rows(table):
    path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
    if not lib.export_data_table_to_json_file(table, path):
        raise RuntimeError("export failed")
    with open(path, encoding="utf-8") as f:
        rows = json.load(f)
    os.remove(path)
    return rows


table = unreal.load_asset(ASSET)
rows = export_rows(table)
if any(r["Name"] == ROW["Name"] for r in rows):
    raise RuntimeError("already applied")
if not lib.fill_data_table_from_json_string(table, json.dumps(rows + [ROW], ensure_ascii=False)):
    raise RuntimeError("fill failed")
if not any(r["Name"] == ROW["Name"] and r["RawText"] == ROW["RawText"] for r in export_rows(table)):
    raise RuntimeError("row did not land; not saving")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("the table could not be saved; is the editor open?")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(seed + [ROW], f, ensure_ascii=False, indent=2)
    f.write("\n")
