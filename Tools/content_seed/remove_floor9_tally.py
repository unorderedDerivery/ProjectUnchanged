# Floor 9's box the list does not have is gone, and with it 13조's tally (EV-9-N3) that pointed at it.
# The seed JSON is already without it; this run takes it out of the asset. In the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"

table = unreal.load_asset(ASSET)
path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
unreal.DataTableFunctionLibrary.export_data_table_to_json_file(table, path)
with open(path, encoding="utf-8") as f:
    rows = json.load(f)
os.remove(path)
kept = [r for r in rows if r["Name"] != "EV-9-N3"]
if len(kept) == len(rows):
    raise RuntimeError("already applied")
if not unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(kept, ensure_ascii=False)):
    raise RuntimeError("fill failed")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")
