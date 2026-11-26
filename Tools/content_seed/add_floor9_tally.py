# 2026-11-26: floor 9 gets 13조's tally of who went up and down (Docs/기획/9층_세지_않는_배달부.html). Only the counts: the
# people come out even and there is one box more at the doors than was carried up. Read in a hurry it is a warning about
# the extra box (and floors 5 and 6 taught that a box that looks wrong goes back to the counter); read to the end it says
# that on the day a seventh box was set down every one of them came back down. Floor 9's rule 8 (the box the list does
# not have goes to its waybill's door) is what it bears on; nothing on it says so.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

ROWS = [
    {"like": "EV-9-N1", "Name": "EV-9-N3", "FoundAt": "9층 북쪽 날개 벽",
     "RawText": NL.join(["통행 확인 · 탐사 13조 · 접수 09-3",
                         "",
                         "올라간 사람 3. 내려간 사람 3. 그 밖에 지나간 사람 없음.",
                         "들고 올라간 화물 6. 문 앞에 놓인 화물 7."]),
     "DesignNote": "진짜. 9층 수칙 8(목록에 없는 상자도 송장의 집에 둔다)의 근거, 「세지 않는 배달부」. 겉으로는 남는 상자를 "
                   "경계하라는 말로 읽혀 되돌리고 싶게 하지만, 일곱째가 놓인 날 13조는 셋 다 내려왔다. 15일차의 수(목록 6, 받은 것 7)와 같다."},
]


def apply(rows):
    if any(r["Name"] == ROWS[0]["Name"] for r in rows):
        raise RuntimeError("already applied")
    out = [dict(r) for r in rows]
    for row in ROWS:
        new = dict(next(r for r in rows if r["Name"] == row["like"]))
        new.update({k: v for k, v in row.items() if k != "like"})
        out.append(new)
    return out


try:
    import unreal
except ImportError:
    unreal = None

if unreal is None:
    with open(SEED_JSON, encoding="utf-8") as f:
        seed = json.load(f)
    with open(SEED_JSON, "w", encoding="utf-8", newline=NL) as f:
        json.dump(apply(seed), f, ensure_ascii=False, indent=2)
        f.write(NL)
    print("seed updated: EV-9-N3. Now run this file in the editor.")
else:
    library = unreal.DataTableFunctionLibrary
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
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=%s rows=%s" % (saved, [r["Name"] for r in ROWS]))
    if not saved:
        raise RuntimeError("save failed")
