# Floors 7 and 8 take two days, not three (12-03, the developer: the alleys walked again and again were too much). The
# old twelfth day's cargo goes, its two door notes with it (EV-8-D2 803, EV-8-D3 806); what came on the thirteenth comes
# on the twelfth (EV-8-M1 and the last three door notes), and every record from floor 9 up comes a day sooner. The plan
# of floor 7 has no part reached only by way of floor 8 any more: 13조's sketch loses its 'up'.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
GONE = ("EV-8-D2", "EV-8-D3")
MAP_TEXT = NL.join(["13조가 골목을 걸으며 그린 약도.", "귀퉁이에 손바닥 그림과 '왼' 한 자."])
MAP_NOTE = "진짜. 7층 골목이 실제 평면 그대로다. 지름길은 지도에 없다(7층 수칙 11). 손바닥과 '왼'은 왼손 퍼즐의 실마리. 그림은 Tools/map/make_13jo_map.py."


def apply(rows):
    if not any(r["Name"] in GONE for r in rows):
        raise RuntimeError("already applied")
    out = []
    for r in rows:
        if r["Name"] in GONE:
            continue
        r = dict(r)
        day = int(r.get("RecoveryDay", 0))
        if day >= 13:
            r["RecoveryDay"] = day - 1
        if r["Name"] == "EV-7-MAP":
            r["RawText"] = MAP_TEXT
            r["DesignNote"] = MAP_NOTE
        if r["Name"] == "EV-8-M1":
            r["RawText"] = r["RawText"].replace("· 12일차", "· 11일차").replace("(13일차 아침에", "(12일차 아침에")
        if r["Name"] == "EV-10-K1":
            r["RawText"] = r["RawText"].replace("· 17일차", "· 16일차")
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
    left = [str(n) for n in unreal.DataTableFunctionLibrary.get_data_table_row_names(table) if str(n) in GONE]
    if left:
        raise RuntimeError("rows still there; not saving")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
