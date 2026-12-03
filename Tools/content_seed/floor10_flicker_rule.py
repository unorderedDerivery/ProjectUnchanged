# Floor 10's company sheet 11 becomes the flickering lamp: the sheet's line (EV-10-03), 13조's folded report (EV-10-N1)
# and the false 14조 report (EV-10-M1).
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
GAP = "          "

SHEET_OLD = "11. 벽에 그림자가 둘이면 그 등으로 비춘 채 두지 않는다. 다른 등으로 비추고 둔다."
SHEET_NEW = "11. 작업등 빛이 깜빡이면 그 등으로 비춘 채 두지 않는다. 다른 등으로 비추고 둔다."

N1_TEXT = NL.join([
    "현장 보고 · 탐사 13조 · 접수 10-1",
    "",
    "작업등 빛이" + GAP + "깜빡이는 것은 전선이 헐거운 탓이다.",
    "깜빡이면 그 등 말고" + GAP + "다른 걸 의심할 필요 없으니",
    "다른 등으로" + GAP + "바꿀 것 없이 그 등으로",
    "비추고 둔다." + GAP + "등을 돌리느라 시간을 쓰지 말 것.",
    "",
    "(종이 한가운데에 세로로 접힌 자국이 있다.)",
])
N1_NOTE = "수칙 11. 접힌 왼쪽 반만: 작업등 빛이 깜빡이면 그 등 말고 다른 등으로 비추고 둔다. 겉글은 반대(전선 탓이니 그 등 그대로 두라)."

M1_OLD = "그림자가 둘이어도 그 등으로 두면 된다."
M1_NEW = "빛이 깜빡여도 그 등으로 두면 된다."


def apply(rows):
    out = []
    seen = set()
    for r in rows:
        r = dict(r)
        name = r["Name"]
        if name == "EV-10-03":
            if r["RawText"].count(SHEET_OLD) != 1:
                raise RuntimeError("EV-10-03: line 11 not found")
            r["RawText"] = r["RawText"].replace(SHEET_OLD, SHEET_NEW)
            seen.add(name)
        elif name == "EV-10-N1":
            r["RawText"] = N1_TEXT
            r["DesignNote"] = N1_NOTE
            seen.add(name)
        elif name == "EV-10-M1":
            if r["RawText"].count(M1_OLD) != 2:
                raise RuntimeError("EV-10-M1: lines not found")
            r["RawText"] = r["RawText"].replace(M1_OLD, M1_NEW)
            r["DesignNote"] = r.get("DesignNote", "").replace("수칙 10의 반대", "수칙 11의 반대")
            seen.add(name)
        out.append(r)
    if seen != {"EV-10-03", "EV-10-N1", "EV-10-M1"}:
        raise RuntimeError("rows missing: " + str(seen))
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
