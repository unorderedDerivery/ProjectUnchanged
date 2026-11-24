# 2026-11-23: four records were moved to where their floor is come onto (AUnchangedVilla::BuildMazeFloor), so where each
# says it was found is brought in line. Nothing of what they say changes.
#   EV-7-N7 (a look back in a dark cell): from the west alley to the wall inside floor 7's stair door, beside the common notice
#   EV-8-N5 (down the stair come up), EV-8-N6 (the lamp that blinks), EV-8-N11 (running): beside floor 8's board, which
#     hangs in five places; each of the three hangs beside it in all five
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

# name: (old place, new place)
CHANGES = {
    "EV-7-N7": ("7층 서쪽 골목 벽", "7층 계단 문 안쪽 벽, 공통 게시문 옆"),
    "EV-8-N5": ("8층 안쪽 계단 어귀 벽", "8층 게시판 옆 벽"),
    "EV-8-N6": ("8층 북서쪽 안쪽 계단 꼭대기, 게시판 옆 벽", "8층 게시판 옆 벽"),
    "EV-8-N11": ("8층 남서쪽 안쪽 계단 꼭대기, 게시판 옆 벽", "8층 게시판 옆 벽"),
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
    out, done = [], set()
    for r in rows:
        r = dict(r)
        if r["Name"] in CHANGES:
            old, new = CHANGES[r["Name"]]
            if r["FoundAt"] != old:
                raise RuntimeError("%s: already applied, or the record is no longer where it was expected" % r["Name"])
            r["FoundAt"] = new
            done.add(r["Name"])
        out.append(r)
    if done != set(CHANGES):
        raise RuntimeError("missing: %s" % sorted(set(CHANGES) - done))
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for name, (old, new) in CHANGES.items():
    if after[name]["FoundAt"] != new:
        raise RuntimeError("the change did not land for %s; not saving" % name)
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=%s rows=%s" % (saved, sorted(CHANGES)))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
