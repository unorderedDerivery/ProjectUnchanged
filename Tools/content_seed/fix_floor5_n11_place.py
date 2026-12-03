# Floor 5: 09조's second hidden sheet (EV-5-N11) hangs on the north wall of the middle corridor, east of the stair
# lobby's opening and before the company's case sheet (UnchangedVilla.cpp, y 98), but its place read "south wall",
# the same words as EV-5-N3's, so the two stood in the records as one place twice (12-02).
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
ROW = "EV-5-N11"
OLD = "5층 가운데 복도 남쪽 벽에 붙은 메모"
NEW = "5층 가운데 복도 북쪽 벽, 계단실 입구 옆에 붙은 메모"


def apply(rows):
    hit = [r for r in rows if r["Name"] == ROW]
    if not hit or hit[0]["FoundAt"] != OLD:
        raise RuntimeError("already fixed or row missing")
    hit[0]["FoundAt"] = NEW
    return rows


try:
    import unreal
except ImportError:
    unreal = None

if unreal is None:
    with open(SEED_JSON, encoding="utf-8") as f:
        seed = json.load(f)
    updated = apply(seed)
    with open(SEED_JSON, "w", encoding="utf-8", newline=NL) as f:
        json.dump(updated, f, ensure_ascii=False, indent=2)
        f.write(NL)
    print("seed updated: EV-5-N11 place. Now run this file in the editor.")
else:
    table = unreal.load_asset(ASSET)
    path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
    unreal.DataTableFunctionLibrary.export_data_table_to_json_file(table, path)
    with open(path, encoding="utf-8") as f:
        rows = json.load(f)
    os.remove(path)
    if not unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(apply(rows), ensure_ascii=False)):
        raise RuntimeError("fill failed")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
