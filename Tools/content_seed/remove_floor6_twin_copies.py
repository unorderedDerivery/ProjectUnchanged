# Floor 6: three of the five twin copies come out (EV-6-N3B, N4B, N6B; 12-02, the developer: too many notes over ten
# floors, and a twin hides nothing: once the water tells the real one, the rest only repeat). 603's and 604's pairs stay.
# Their placements, after-read lines and hint references went out of the code with them.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
GONE = ("EV-6-N3B", "EV-6-N4B", "EV-6-N6B")


def apply(rows):
    out = [r for r in rows if r["Name"] not in GONE]
    if len(out) == len(rows):
        raise RuntimeError("already removed")
    return out


try:
    import unreal
except ImportError:
    unreal = None

if unreal is None:
    with open(SEED_JSON, encoding="utf-8") as f:
        seed = json.load(f)
    updated = apply(seed)  # before the file is opened for writing: a failed check must not empty it
    with open(SEED_JSON, "w", encoding="utf-8", newline=NL) as f:
        json.dump(updated, f, ensure_ascii=False, indent=2)
        f.write(NL)
    print("seed updated: floor 6 twins removed. Now run this file in the editor.")
else:
    table = unreal.load_asset(ASSET)
    left = lambda: [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(table) if str(n) in GONE]
    if not left():
        raise RuntimeError("already removed")
    path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
    if left():
        # no row remover in this build: refill the table without the row
        unreal.DataTableFunctionLibrary.export_data_table_to_json_file(table, path)
        with open(path, encoding="utf-8") as f:
            rows = json.load(f)
        os.remove(path)
        if not unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(apply(rows), ensure_ascii=False)):
            raise RuntimeError("fill failed")
    if left():
        raise RuntimeError("row still there; not saving")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
