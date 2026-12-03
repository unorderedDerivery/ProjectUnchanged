# The design notes after floors 7 and 8 went to two days and the elevator to floor 2 only (12-03): the stairs and their
# notice from day 3, the double chime from floor 7 on day 11, and every day named in a note from floor 8's last record up
# one sooner. Only DesignNote changes.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import re
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

FIXED = {
    "EV-L-03": [("5일차부터 1층 게시판", "3일차부터 1층 게시판")],
    "EV-L-04": [("도착음 두 번 수칙(REV_DOUBLE_CHIME)은 3일차부터 일어난다.",
                 "도착음 두 번 수칙(REV_DOUBLE_CHIME)은 엘리베이터가 다시 서는 11일차(7층)부터 일어난다.")],
    "EV-L-05": [("(5일차에 엘리베이터 점검 안내로 바뀜)", "(3일차에 엘리베이터 점검 안내로 바뀜)")],
    "EV-L-06": [("5일차부터 일어난다.", "3일차부터 일어난다.")],
    "EV-8-M1": [("어제(12일차)", "어제(11일차)")],
}
SOONER = ("EV-8-N8", "EV-9-", "EV-10-")


def apply(rows):
    if any("3일차부터 1층 게시판" in r.get("DesignNote", "") for r in rows if r["Name"] == "EV-L-03"):
        raise RuntimeError("already applied")
    out = []
    for r in rows:
        r = dict(r)
        note = r.get("DesignNote", "")
        for old, new in FIXED.get(r["Name"], []):
            if old not in note:
                raise RuntimeError(r["Name"] + ": " + old)
            note = note.replace(old, new)
        if r["Name"].startswith(SOONER):
            note = re.sub(r"(1[3-7])(일차)", lambda m: str(int(m.group(1)) - 1) + m.group(2), note)
            note = re.sub(r"(1[3-7])·(1[3-7])(일차)", lambda m: "%d·%d%s" % (int(m.group(1)) - 1, int(m.group(2)) - 1, m.group(3)), note)
        r["DesignNote"] = note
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
