# One-time seed: creates /Game/Unchanged/Data/DT_UnchangedEvidence from DT_UnchangedEvidence.json.
# After this the DataTable asset is the source of truth; edit it in the editor, not the JSON.
# Refuses to touch an existing table so editor edits are never overwritten.
#
# Run (editor closed):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import os
import unreal

PACKAGE_PATH = "/Game/Unchanged/Data"
ASSET_NAME = "DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

asset_path = f"{PACKAGE_PATH}/{ASSET_NAME}"
if unreal.EditorAssetLibrary.does_asset_exist(asset_path):
    unreal.log_error(f"{asset_path} already exists; not overwriting it")
else:
    row_struct = unreal.load_object(None, "/Script/ProjectUnchanged.UnchangedEvidenceRow")
    factory = unreal.DataTableFactory()
    factory.struct = row_struct
    table = unreal.AssetToolsHelpers.get_asset_tools().create_asset(ASSET_NAME, PACKAGE_PATH, unreal.DataTable, factory)

    if not unreal.DataTableFunctionLibrary.fill_data_table_from_json_file(table, SEED_JSON):
        unreal.log_error("filling the table from json failed")
    else:
        unreal.EditorAssetLibrary.save_loaded_asset(table, False)
        names = unreal.DataTableFunctionLibrary.get_data_table_row_names(table)
        unreal.log(f"created {asset_path} with {len(names)} rows: {[str(n) for n in names]}")
