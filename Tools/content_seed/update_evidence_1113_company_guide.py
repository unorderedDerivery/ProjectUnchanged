# 2026-11-13: the tablet started with two of the office's notices (elevator, stairs) nobody had photographed.
# The company's guide now carries those two rules in its own words, as something copied from the office's notices,
# and the notices themselves are only in the tablet once the player photographs them (UnchangedDemoContent.cpp).
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

GUIDE = "EV-L-01"
MARK = "[이동 시 유의 사항]"
ADDED = (
    "\n\n" + MARK + "\n"
    "엘리베이터: 도착음이 두 번 울리면 내리지 마십시오. 문이 닫혔다가 다시 열리며 도착음이 한 번 울리면 내리십시오.\n"
    "계단: 한 계단으로 세 층 이상 오르지 마십시오. 중간 층에서 반대편 비상구로 옮겨 타십시오. 계단에서는 뒤를 돌아보지 마십시오.\n"
    "위 사항은 건물 관리실 게시문을 옮겨 적은 것입니다. 현장의 게시문은 직접 촬영하여 보관하십시오."
)
NOTES = {
    "EV-L-01": "회사 업무 안내. 근무 시작 시 태블릿에 지급되는 유일한 기록. 엘리베이터·계단 수칙을 관리실 게시문에서 옮겨 적은 것으로 담는다(2026-11-13). 찍지 않은 게시문이 태블릿에 있던 것을 없애려고 옮겼다.",
    "EV-L-04": "관리실 게시문, 진짜. 모든 엘리베이터 칸 뒷벽에 1일차부터 있다. 찍어야 태블릿에 들어온다. 같은 내용이 회사 안내(EV-L-01)에 있다. 도착음 두 번 수칙(REV_DOUBLE_CHIME)은 3일차부터 일어난다.",
    "EV-L-06": "관리실 게시문, 진짜. 1층 계단 입구 옆에 1일차부터 있다. 찍어야 태블릿에 들어온다. 같은 내용이 회사 안내(EV-L-01)에 있다. 계단 수칙(RST_THREE_FLOORS, RST_NO_LOOK_BACK)은 5일차부터 일어난다.",
}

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
    out = []
    hit = False
    for r in rows:
        r = dict(r)
        if r["Name"] == GUIDE:
            if MARK in r["RawText"]:
                raise RuntimeError("already applied")
            r["RawText"] = r["RawText"].rstrip() + ADDED
            hit = True
        if r["Name"] in NOTES:
            r["DesignNote"] = NOTES[r["Name"]]
        out.append(r)
    if not hit:
        raise RuntimeError("EV-L-01 is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
if MARK not in after.get(GUIDE, {}).get("RawText", ""):
    raise RuntimeError("the change did not land; not saving")
unreal.log_warning(GUIDE + " -> " + after[GUIDE]["RawText"].replace("\n", " / "))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
