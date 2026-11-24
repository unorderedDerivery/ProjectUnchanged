# 2026-11-20: floor 9 (Docs/기획/9-10층_기획서.html). The office's board (five lines), its evacuation plan, and the only two
# explorer reports on the floor: 13조's on photographing twice, 12조's on the stair door left open. Nothing on floor 9's
# walls is false: here the lies come in the tablet. The misspelt letter of the true ending is 닫거 (고).
# 2026-11-21: EV-9-N2 was rewritten by update_evidence_1121_floor9_camera_rule.py (floor 9 lost its stairs); the row
# below is what this script first added, not what the table holds now.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

ROWS = [
    {"Name": "EV-9-01", "FoundAt": "9층 엘리베이터 앞 게시판", "AppliesToFloor": "F9", "Medium": "PostedNotice",
     "ClaimedAuthor": "관리실", "ClaimedTime": "unknown", "RecoveryDay": 0,
     "RawText": NL.join(["[9층 배송 안내]",
                         "1. 화물은 문 앞에 두십시오.",
                         "2. 늦은 시간입니다. 문을 두드리지 마십시오.",
                         "3. 화물을 둔 뒤 배송 완료 사진을 찍으십시오.",
                         "4. 송장의 받는 곳을 확인하고 두십시오.",
                         "5. 송장에 요청 사항이 있으면 따르십시오.",
                         "",
                         "안내는 변경되지 않았습니다."]),
     "DesignNote": "관리실 공식 게시문, 진짜. 14·15일차 그대로다. 9층 수칙은 모두 택배 기사의 예절이다. 나머지는 [회사] 메시지와 벽의 보고 두 장으로 안다."},
    {"Name": "EV-9-MAP", "FoundAt": "9층 엘리베이터 앞 벽", "AppliesToFloor": "F9", "Medium": "FloorMap",
     "ClaimedAuthor": "관리실", "ClaimedTime": "unknown", "RecoveryDay": 0,
     "RawText": NL.join(["[9층 대피 안내도]", "화재 시 엘리베이터를 이용하지 마십시오.", "가까운 계단으로 대피하십시오.", "비상계단 문은 닫아 두십시오."]),
     "DesignNote": "층 구조를 알려 주는 평면도. 진짜. 2층과 같은 평면이다."},
    {"Name": "EV-9-N1", "FoundAt": "9층 남서쪽 날개 벽", "AppliesToFloor": "F9", "Medium": "HandNote",
     "ClaimedAuthor": "탐사 13조", "ClaimedTime": "unknown", "RecoveryDay": 0,
     "RawText": NL.join(["현장 보고 · 탐사 13조 · 접수 09-1", "", "같은 문 앞에서 두 번 찍음 → 부상.", "상자와 호수를 한 장에 넣어 찍음 → 이상 없음."]),
     "DesignNote": "진짜. 9층 수칙 4(호수가 나오게)와 5(셔터는 한 번). [회사]의 힌트와 같은 말을 해서, 플레이어가 [회사]를 믿게 되는 자리다."},
    {"Name": "EV-9-N2", "FoundAt": "9층 계단 앞 벽", "AppliesToFloor": "F9", "Medium": "HandNote",
     "ClaimedAuthor": "탐사 12조", "ClaimedTime": "unknown", "RecoveryDay": 0,
     "RawText": NL.join(["현장 보고 · 탐사 12조 · 접수 09-2", "", "비상계단 문을 열어 두고 901호에 적재 → 부상.", "문을 닫거 감 → 이상 없음."]),
     "DesignNote": "진짜. 9층 수칙 13(비상계단 문). [회사]가 말하지 않는 단 하나의 수칙이다. 틀린 글자: 닫거 → 고 (진엔딩 여덟 자의 일곱째)."},
]

library = unreal.DataTableFunctionLibrary


def apply(rows):
    if any(r["Name"] == ROWS[0]["Name"] for r in rows):
        raise RuntimeError("already applied")
    out = [dict(r) for r in rows]
    template = next(r for r in rows if r["Name"] == "EV-8-N2")
    for row in ROWS:
        new = dict(template)
        new.update(row)
        out.append(new)
    return out


path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
table = unreal.load_asset(ASSET)
library.export_data_table_to_json_file(table, path)
with open(path, encoding="utf-8") as f:
    rows = json.load(f)
os.remove(path)
if not library.fill_data_table_from_json_string(table, json.dumps(apply(rows), ensure_ascii=False)):
    raise RuntimeError("fill failed")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline=NL) as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write(NL)
