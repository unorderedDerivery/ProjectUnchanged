# 2026-11-13: floor 4's shoe rule comes off the board. It is known from 06조's note beside 403 (EV-4-N2) only.
# The board keeps three rules (cargo at the door, the door the plan doesn't have, the lamps); the lamps move up to number 3,
# so the board with its second rule wiped still jumps from 1 to 3.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

BOARDS = ("EV-4-01", "EV-4-02")
SHOES = "3. 문 앞 신발이 복도 쪽을 향해 있으면 그 문에 화물을 두지 마십시오.\n"
LAMPS_OLD = "4. 이 층의 복도 등은"
LAMPS_NEW = "3. 이 층의 복도 등은"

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
    hits = 0
    for r in rows:
        r = dict(r)
        if r["Name"] in BOARDS:
            if SHOES not in r["RawText"] or LAMPS_OLD not in r["RawText"]:
                raise RuntimeError("already applied")
            r["RawText"] = r["RawText"].replace(SHOES, "").replace(LAMPS_OLD, LAMPS_NEW)
            hits += 1
        out.append(r)
    if hits != len(BOARDS):
        raise RuntimeError("a floor 4 board is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for board in BOARDS:
    text = after.get(board, {}).get("RawText", "")
    if "신발" in text or LAMPS_NEW not in text:
        raise RuntimeError("the change did not land; not saving")
    unreal.log_warning(board + " -> " + text.replace("\n", " / "))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
