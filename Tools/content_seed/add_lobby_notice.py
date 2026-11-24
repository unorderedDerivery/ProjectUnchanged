# 2026-11-10: the lobby board belongs to the building, not the company. Adds the management office's notice to residents.
# The company's work guide (EV-L-01) stays in the tablet only. Editor closed; check SAVED=True:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

ROW = {
    "Name": "EV-L-05",
    "FoundAt": "1층 로비 게시판",
    "AppliesToFloor": "F1",
    "Medium": "PostedNotice",
    "ClaimedAuthor": "관리실",
    "ClaimedTime": "unknown",
    "RawText": "[빌라 관리실 알림]\n1. 택배는 관리실 카운터에 보관합니다. 배송 기사님은 카운터에서 수령해 가십시오.\n2. 엘리베이터를 이용하실 때는 칸 안 안내문을 따르십시오.\n3. 복도 수칙은 층마다 다릅니다. 그 층 게시판을 따르십시오.\n4. 재활용품은 목요일 밤에 내놓아 주십시오.\n\n입주를 환영합니다.",
    "RecoveryDay": 0,
    "DesignNote": "관리실이 입주민에게 붙인 알림, 진짜. 1일차부터 1층 게시판(5일차에 엘리베이터 점검 안내로 바뀜). 입주 세대가 없는 건물에 입주민 안내와 환영 인사가 붙어 있다. 회사 업무 안내 EV-L-01은 태블릿에만 있다.",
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
