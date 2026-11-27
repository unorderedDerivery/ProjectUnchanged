# Floor 10: the board's third line and the company sheet's said "if the plates have been changed", which nobody can
# tell; now "if the plates are not in order". And 10-5 noted the reporter's own footsteps, which nobody writes down:
# it is now a check of the floor's finish at each door, where how the floor sounds underfoot is part of the job, and
# 1006's line has no sound under the foot. Runs after add_floor10_rules.py and add_floor10_tricks.py.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

SWAPS = {
    "EV-10-01": [("3. 호수판이 바뀌어 있으면 엘리베이터에서 세어 찾으십시오.", "3. 호수판의 차례가 맞지 않으면 엘리베이터에서부터 세어 찾으십시오.")],
    "EV-10-02": [("3. 호수판이 바뀌어 있으면 엘리베이터에서 세어 찾는다.", "3. 호수판의 차례가 맞지 않으면 엘리베이터에서부터 세어 찾는다.")],
    "EV-10-03": [("3. 호수판이 바뀌어 있으면 엘리베이터에서 세어 찾는다.", "3. 호수판의 차례가 맞지 않으면 엘리베이터에서부터 세어 찾는다.")],
}
N5 = NL.join(["현장 보고 · 탐사 13조 · 접수 10-5 · 문 앞 마감 확인", "",
              "1002호. 바닥 비닐, 밟으면 바스락. 둠 → 이상 없음.",
              "1004호. 바닥 비닐, 밟으면 바스락. 둠 → 이상 없음.",
              "1006호. 바닥 비닐. 둠 → 대원 1명 발목.",
              "1008호. 바닥 콘크리트, 밟으면 서걱. 둠 → 이상 없음.",
              "",
              "시끄러운 집을 조심할 것. 조용한 집이 안전하다."])
N5_NOTE = ("수칙 14, 짖지 않은 개. 문 앞 바닥 마감을 확인한 기록이라 밟을 때 나는 소리를 적는 게 일이다. "
           "1006호 줄에만 밟은 소리가 없다. 마지막 줄의 지시는 반대.")


def apply(rows):
    out = [dict(r) for r in rows]
    by = {r["Name"]: r for r in out}
    for name, pairs in SWAPS.items():
        for old, new in pairs:
            if new in by[name]["RawText"]:
                continue
            if old not in by[name]["RawText"]:
                raise RuntimeError(name + ": line 3 not found")
            by[name]["RawText"] = by[name]["RawText"].replace(old, new)
    by["EV-10-N5"]["RawText"] = N5
    by["EV-10-N5"]["DesignNote"] = N5_NOTE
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
    print("seed updated: floor 10 line 3 and 10-5. Now run this file in the editor.")
else:
    library = unreal.DataTableFunctionLibrary
    path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
    table = unreal.load_asset(ASSET)
    library.export_data_table_to_json_file(table, path)
    with open(path, encoding="utf-8") as f:
        rows = json.load(f)
    os.remove(path)
    if not library.fill_data_table_from_json_string(table, json.dumps(apply(rows), ensure_ascii=False)):
        raise RuntimeError("fill failed")
    library.export_data_table_to_json_file(table, path)
    with open(path, encoding="utf-8") as f:
        after = {r["Name"]: r for r in json.load(f)}
    os.remove(path)
    if after["EV-10-N5"]["RawText"] != N5 or SWAPS["EV-10-01"][0][1] not in after["EV-10-01"]["RawText"]:
        raise RuntimeError("did not land; not saving")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
