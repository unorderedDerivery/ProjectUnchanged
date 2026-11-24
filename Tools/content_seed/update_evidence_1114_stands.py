# 2026-11-14: floor 5's cargo no longer goes on a sill in front of the door but on a stand beside it, so every record
# that says "문턱" says "받침" (the board reads "문 옆 받침 위에"). One note is added: EV-5-N9, 09조's report that their
# records were not torn on this floor and that there is one sheet too many.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NEW_NOTE = {
    "Name": "EV-5-N9",
    "FoundAt": "5층 게시판 옆 벽에 붙은 메모",
    "AppliesToFloor": "F5",
    "Medium": "HandNote",
    "ClaimedAuthor": "탐사 09조",
    "ClaimedTime": "19:40",
    "RawText": "현장 보고 · 탐사 09조 · 19:40\n위치: 5층 게시판 옆\n확인: 부착해 둔 기록물이 찢기지 않음. 하루가 지나도 그대로 붙어 있음.\n확인: 같은 기록이 한 장 더 붙어 있음. 조에서 붙인 것은 한 장임.",
    "RecoveryDay": 7,
    "DesignNote": "탐사자 메모, 진짜. 3층 03조 메모(EV-3-N1 '부착해 둔 기록물이 찢겨 있음')와 같은 서식. 5층의 괴이는 글을 베껴 속이려 하므로 찢지 않는다는 것을 본 것만으로 알린다. 사본(EV-5-N4)은 8일차에 나타나므로 경고가 하루 앞선다.",
}
AFTER = "EV-5-N8"

library = unreal.DataTableFunctionLibrary


def export_rows(table):
    path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
    if not library.export_data_table_to_json_file(table, path):
        raise RuntimeError("export failed")
    with open(path, encoding="utf-8") as f:
        rows = json.load(f)
    os.remove(path)
    return rows


def reword(text):
    return text.replace("문 앞 문턱 위에", "문 옆 받침 위에").replace("문턱", "받침")


def apply(rows):
    if any(r["Name"] == NEW_NOTE["Name"] for r in rows):
        raise RuntimeError("already applied")
    out = []
    reworded = 0
    placed = False
    for r in rows:
        r = dict(r)
        if r.get("AppliesToFloor") == "F5":
            for field in ("RawText", "DesignNote", "FoundAt"):
                changed = reword(r[field])
                if changed != r[field]:
                    r[field] = changed
                    reworded += 1
        out.append(r)
        if r["Name"] == AFTER:
            # the table's own columns, in the table's own order
            out.append({key: NEW_NOTE[key] for key in r if key in NEW_NOTE})
            placed = True
    if not placed:
        raise RuntimeError(AFTER + " is missing")
    if reworded == 0:
        raise RuntimeError("nothing said 문턱")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
if NEW_NOTE["Name"] not in after or "받침" not in after["EV-5-01"]["RawText"] or "문턱" in after["EV-5-02"]["RawText"]:
    raise RuntimeError("the change did not land; not saving")
unreal.log_warning("EV-5-01 -> " + after["EV-5-01"]["RawText"].split("\n")[1])
unreal.log_warning("EV-5-N9 -> " + after["EV-5-N9"]["FoundAt"])
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
