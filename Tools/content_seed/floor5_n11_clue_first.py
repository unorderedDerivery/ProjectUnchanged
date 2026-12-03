# Floor 5: 09조's second hidden sheet (EV-5-N11) gave its way of reading ("같은 말을 두 번 적지 말 것") on its last line,
# so the sheet was read to the end once for nothing and then again (12-02, the developer: time lost just reading).
# The line moves up under the header, with why it was written, and the doubled words are read on the first pass.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
ROW = "EV-5-N11"
HEAD = "위치: 5층 가운데 복도" + NL
TAIL = NL + "같은 말을 두 번 적지 말 것."
CLUE = "같은 말을 두 번 적지 말 것. 다시 쓸 시간 없음." + NL


def apply(rows):
    hit = [r for r in rows if r["Name"] == ROW]
    if not hit:
        raise RuntimeError("row missing")
    t = hit[0]["RawText"].rstrip(NL)
    if not t.endswith(TAIL) or t.count(HEAD) != 1:
        raise RuntimeError("already moved")
    hit[0]["RawText"] = t[: -len(TAIL)].replace(HEAD, HEAD + CLUE)
    hit[0]["DesignNote"] = hit[0].get("DesignNote", "").replace("마지막 줄이 읽는 법.", "머리 바로 아래 줄이 읽는 법.")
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
    print("seed updated: EV-5-N11 clue first. Now run this file in the editor.")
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
