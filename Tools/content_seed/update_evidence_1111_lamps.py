# 2026-11-11: floor 4's board gets a fourth rule. The corridor lamps go out one by one and the floor has to be left
# before the last one does. Both postings carry it: the day 5 board and the day 6 one with rule 2 wiped.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

RULE = "4. 이 층의 복도 등은 하나씩 꺼집니다. 마지막 등이 꺼지기 전에 계단실로 나가십시오. 계단실 문을 지나 다시 들어오면 등은 다시 켜집니다."
ANCHOR = "3. 문 앞 신발이 복도 쪽을 향해 있으면 그 문에 화물을 두지 마십시오."
BOARDS = ["EV-4-01", "EV-4-02"]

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
    missing = set(BOARDS) - names
    if missing:
        raise RuntimeError(f"missing rows: {sorted(missing)}")
    out = []
    for r in rows:
        r = dict(r)
        if r["Name"] in BOARDS:
            if RULE in r["RawText"]:
                raise RuntimeError("already applied")
            if ANCHOR not in r["RawText"]:
                raise RuntimeError(f"{r['Name']} has no rule 3 to put rule 4 under")
            r["RawText"] = r["RawText"].replace(ANCHOR, ANCHOR + "\n" + RULE)
        out.append(r)
    return out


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
