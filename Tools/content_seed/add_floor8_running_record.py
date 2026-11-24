# 2026-11-20: floor 8's twelfth rule, "8층에서는 골목을 뛰지 않는다", and the record it is learned from (EV-8-N11).
# 「당골레 퇴직 기록」's way: a fixed-form log of accidents, the rule nowhere in it. Place, cargo in hand and the hour vary;
# only the gait goes with the harm. The company's list (EV-78-L1) gets its number, 08-11 12조.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

TEXT = NL.join([
    "8층 사고 기록 · 탐사 12조 · 접수 08-11",
    "",
    "시각 · 자리 · 소지 화물 · 걸음 · 결과",
    "19:40 · 801호 가는 길 · 2 · 걸음 · 이상 없음",
    "19:47 · 다리 앞 · 1 · 뜀 · 무릎 부상",
    "19:52 · 806호 앞 · 1 · 걸음 · 이상 없음",
    "20:01 · 서쪽 골목 · 0 · 뜀 · 발목 부상",
    "20:06 · 북동쪽 계단 위 · 0 · 걸음 · 이상 없음",
    "20:15 · 803호 가는 길 · 3 · 뜀 · 어깨 부상",
])
ROW = {"Name": "EV-8-N11", "FoundAt": "8층 남서쪽 안쪽 계단 꼭대기, 게시판 옆 벽", "AppliesToFloor": "F8", "Medium": "HandNote",
       "ClaimedAuthor": "탐사 12조", "ClaimedTime": "unknown", "RecoveryDay": 11, "RawText": TEXT,
       "DesignNote": "진짜. 8층 수칙 12(골목을 뛰지 않는다). 수칙은 어디에도 적혀 있지 않다. 자리, 화물 수, 시각은 제각각이고 다친 줄은 모두 '뜀'이다. 「당골레 퇴직 기록」의 짜임."}
OLD_LIST = "08-7 11조 · 08-8 11조"
NEW_LIST = "08-7 11조 · 08-8 11조 · 08-11 12조"

library = unreal.DataTableFunctionLibrary


def apply(rows):
    if any(r["Name"] == ROW["Name"] for r in rows):
        raise RuntimeError("already applied")
    out = []
    template = None
    for r in rows:
        r = dict(r)
        if r["Name"] == "EV-78-L1":
            if OLD_LIST not in r["RawText"]:
                raise RuntimeError("EV-78-L1 no longer reads as expected")
            r["RawText"] = r["RawText"].replace(OLD_LIST, NEW_LIST)
        if r["Name"] == "EV-6-N7":
            template = r
        out.append(r)
    new = dict(template)
    new.update(ROW)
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
