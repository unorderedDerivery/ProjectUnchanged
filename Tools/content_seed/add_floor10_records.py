# 2026-11-21: floor 10 joins the run (days 16 and 17, -UnchangedLastDay=17). Its rules are not written yet
# (Docs/기획/10층_층_디자인.html decides the space first), so the office's board carries only the line every floor's board
# starts with and the line every board ends with. The evacuation plan is the building's usual sheet: it still speaks of
# stairs, as floor 9's does, though the one stair door here never opens.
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
    {"like": "EV-9-01", "Name": "EV-10-01", "FoundAt": "10층 엘리베이터 앞 게시판", "AppliesToFloor": "F10",
     "RawText": NL.join(["[10층 배송 안내]",
                         "1. 화물은 문 앞에 두십시오.",
                         "",
                         "안내는 변경되지 않았습니다."]),
     "DesignNote": "관리실 게시판, 진짜. 2026-11-21 임시: 10층 수칙이 정해지기 전이라 첫 줄과 끝줄만 있다. "
                   "수칙을 다시 낼 때 채운다(틀린 글자 '가'의 자리도 그때)."},
    {"like": "EV-9-MAP", "Name": "EV-10-MAP", "FoundAt": "10층 엘리베이터 앞 벽", "AppliesToFloor": "F10",
     "RawText": NL.join(["[10층 대피 안내도]", "화재 시 엘리베이터를 이용하지 마십시오.", "가까운 계단으로 대피하십시오.", "비상계단 문은 닫아 두십시오."]),
     "DesignNote": "층 구조를 알려 주는 평면도. 진짜. 복도 하나, 엘리베이터 한 대, 문 아홉. 계단은 그려져 있지 않은데 글은 "
                   "다른 층과 같이 계단으로 대피하라고 한다. 끝 벽의 비상계단 문은 잠겨 있다."},
]

library = unreal.DataTableFunctionLibrary


def apply(rows):
    if any(r["Name"] == ROWS[0]["Name"] for r in rows):
        raise RuntimeError("already applied")
    out = [dict(r) for r in rows]
    for row in ROWS:
        # the same kind of record as floor 9's, with its own words
        new = dict(next(r for r in rows if r["Name"] == row["like"]))
        new.update({k: v for k, v in row.items() if k != "like"})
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
library.export_data_table_to_json_file(table, path)
with open(path, encoding="utf-8") as f:
    after = {r["Name"]: r for r in json.load(f)}
os.remove(path)
for row in ROWS:
    if after.get(row["Name"], {}).get("RawText") != row["RawText"]:
        raise RuntimeError(row["Name"] + " did not land; not saving")
unreal.log_warning("EV-10-01 -> " + after["EV-10-01"]["RawText"].split(NL)[0] + " / " + after["EV-10-01"]["Medium"])
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline=NL) as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write(NL)
