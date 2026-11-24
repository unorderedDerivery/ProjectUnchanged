# 2026-11-11: floor 2's board no longer changes. It used to gain its third rule on day 2 as an official re-posting, under a
# footer that says the rules have not changed; the first floor then taught that a board changes for honest reasons, which is
# the one thing every later floor needs to be false. EV-2-01 carries all three rules from day 1 and EV-2-02 is removed.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

BOARD = "EV-2-01"
REMOVED = "EV-2-02"
TEXT = "[2층 배송 수칙]\n1. 화물을 두기 전에 문을 두 번 두드리십시오.\n2. 화물은 문 앞에 두십시오. 문을 열지 마십시오.\n3. 문 아래로 불빛이 새는 동안에는 화물을 두지 마십시오.\n\n수칙은 변경되지 않았습니다."
NOTE = "관리실 공식 게시문, 진짜. 1일차부터 2일차까지 그대로다. 3번의 불빛은 2일차에 처음 생기지만 수칙은 처음부터 적혀 있다. 2층 게시판은 바뀌지 않는다: 게시판이 달라지는 것은 3층부터이고 전부 괴이가 한 일이다."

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
    if BOARD not in names:
        raise RuntimeError("EV-2-01 is missing")
    if REMOVED not in names:
        raise RuntimeError("already applied")
    out = []
    for r in rows:
        if r["Name"] == REMOVED:
            continue
        r = dict(r)
        if r["Name"] == BOARD:
            r["RawText"] = TEXT
            r["DesignNote"] = NOTE
        out.append(r)
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
if REMOVED in after or after.get(BOARD, {}).get("RawText") != TEXT:
    raise RuntimeError("the change did not land; not saving")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("the table could not be saved; is the editor open?")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
