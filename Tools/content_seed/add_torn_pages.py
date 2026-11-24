# One-time edit: rewrites EV-3-N1 and adds the torn pages of floor 3 to DT_UnchangedEvidence.
# Text comes from the seed file. Reads the asset itself, so edits made in the editor are kept, and stops if any other value would change.
#
# Run (editor closed, after building: the TornPage medium has to exist):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NEW_ROWS = tuple(f"EV-3-T{i}" for i in range(1, 7))
REWRITTEN_ROWS = ("EV-3-N1",)

library = unreal.DataTableFunctionLibrary


def export_rows(table):
    path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
    if not library.export_data_table_to_json_file(table, path):
        raise RuntimeError("export failed")
    with open(path, encoding="utf-8") as f:
        rows = json.load(f)
    os.remove(path)
    return rows


def by_name(rows):
    return {row["Name"]: row for row in rows}


with open(SEED, encoding="utf-8-sig") as f:
    seed = by_name(json.load(f))

table = unreal.load_asset(ASSET)
before = export_rows(table)

if set(NEW_ROWS) & set(by_name(before)):
    raise RuntimeError("rows already there")

template = before[0]
rows = [dict(row) for row in before]
for row in rows:
    if row["Name"] in REWRITTEN_ROWS:
        row.update({key: seed[row["Name"]][key] for key in template if key in seed[row["Name"]]})
for name in NEW_ROWS:
    rows.append({key: seed[name].get(key, "") for key in template})

if not library.fill_data_table_from_json_string(table, json.dumps(rows, ensure_ascii=False)):
    raise RuntimeError("fill failed")

expected = by_name(rows)
after = by_name(export_rows(table))
if len(after) != len(expected) or any(after[name] != row for name, row in expected.items()):
    raise RuntimeError("table changed in an unexpected way; not saving")

unreal.EditorAssetLibrary.save_loaded_asset(table, False)
print("added", {name: after[name]["Medium"] for name in NEW_ROWS})
