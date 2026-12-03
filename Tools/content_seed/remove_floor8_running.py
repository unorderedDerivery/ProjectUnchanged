# Floor 8's running rule is gone: its record (EV-8-N11, 12조's accident table) goes, and the company's list of reports
# (EV-78-L1) no longer has 08-11.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
LIST_OLD = "08-7 11조 · 08-8 11조 · 08-11 12조"
LIST_NEW = "08-7 11조 · 08-8 11조"


def apply(rows):
    if not any(r["Name"] == "EV-8-N11" for r in rows):
        raise RuntimeError("already applied")
    out = []
    for r in rows:
        if r["Name"] == "EV-8-N11":
            continue
        r = dict(r)
        if r["Name"] == "EV-78-L1":
            if LIST_OLD not in r["RawText"]:
                raise RuntimeError("EV-78-L1: " + LIST_OLD)
            r["RawText"] = r["RawText"].replace(LIST_OLD, LIST_NEW)
        out.append(r)
    return out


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
    print("seed updated. Now run this file in the editor.")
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
