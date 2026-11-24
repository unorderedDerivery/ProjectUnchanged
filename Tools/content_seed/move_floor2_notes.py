# One-time edit: floor 2 notes moved next to the doors they describe, so FoundAt has to say so.
# Reads the asset itself, so edits made in the editor are kept, and stops if any other value would change.
#
# Run (editor closed):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
FOUND_AT = {
    "EV-2-N1": "2층 204호 옆 벽에 붙은 메모",
    "EV-2-N2": "2층 202호 옆 벽에 붙은 메모",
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


table = unreal.load_asset(ASSET)
before = export_rows(table)

missing = set(FOUND_AT) - {row["Name"] for row in before}
if missing:
    raise RuntimeError(f"rows not found: {missing}")

for row in before:
    row["FoundAt"] = FOUND_AT.get(row["Name"], row["FoundAt"])

if not library.fill_data_table_from_json_string(table, json.dumps(before, ensure_ascii=False)):
    raise RuntimeError("fill failed")

after = export_rows(table)
if before != after:
    raise RuntimeError("table changed in an unexpected way; not saving")

unreal.EditorAssetLibrary.save_loaded_asset(table, False)
print("updated", {row["Name"]: row["FoundAt"] for row in after if row["Name"] in FOUND_AT})
