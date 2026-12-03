# Floor 9's board (EV-9-01) gets two more lines, judged by nothing: on a floor nobody lives on, to greet one another.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
OLD = "7. 9층에서는 계단으로 내려가지 마십시오." + NL
NEW = (OLD + "8. 서로 웃으면서 인사하십시오." + NL
       + "9. 서로 얼굴 붉힐 일을 만들지 마십시오." + NL)


def apply(rows):
    out = []
    done = False
    for r in rows:
        r = dict(r)
        if r["Name"] == "EV-9-01":
            if "8. 서로 웃으면서" in r["RawText"]:
                raise RuntimeError("already applied")
            if r["RawText"].count(OLD) != 1:
                raise RuntimeError("EV-9-01: line 7 not found")
            r["RawText"] = r["RawText"].replace(OLD, NEW)
            done = True
        out.append(r)
    if not done:
        raise RuntimeError("EV-9-01 not found")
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
