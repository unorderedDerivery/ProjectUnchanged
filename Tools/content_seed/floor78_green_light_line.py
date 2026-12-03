# Floors 7-8 common board (EV-78-01) line 3: the floors have coloured wall lights (red, blue, sodium orange), so
# "only white lamps" was untrue. The line now says there is no green light, and how to make one go away.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

OLD = "3. 이 두 층의 등은 흰 것뿐입니다. 초록 불은 끄고 지나가십시오. 8층에서는 빈손일 때 꺼지지 않습니다."
NEW = ("3. 이 두 층에는 초록 불이 없습니다. 초록 불이 보인다면 지나가기 전에 가만히 바라보십시오. 곧 사라질 것입니다. "
       "단순한 환상이니 걱정하지 마십시오. 8층에서는 빈손일 때 사라지지 않습니다.")


def apply(rows):
    out = []
    seen = False
    for r in rows:
        r = dict(r)
        if r["Name"] == "EV-78-01":
            if r["RawText"].count(OLD) != 1 and r["RawText"].count(NEW) != 1:
                raise RuntimeError("EV-78-01: line 3 not found")
            r["RawText"] = r["RawText"].replace(OLD, NEW)
            seen = True
        out.append(r)
    if not seen:
        raise RuntimeError("EV-78-01 missing")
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
