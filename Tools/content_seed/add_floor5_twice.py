# Floor 5, day 7: a second hidden report by 09조, the team that hides on this floor. Its face says a box seen on the
# reflected stand is only a shadow in the water; the words written twice in a row say the board's fourth line
# (R5_MIRRORED_BOX): 비친 받침 상자가 있으면 돌려줄. Its last line is the way to read it.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

ROW = {"like": "EV-5-N1", "Name": "EV-5-N11", "FoundAt": "5층 가운데 복도 남쪽 벽에 붙은 메모", "RecoveryDay": 7,
       "RawText": NL.join(["현장 보고 · 탐사 09조 · 22:10",
                           "위치: 5층 가운데 복도",
                           "",
                           "받침 위가 비어 있으면 적재해도 됨.",
                           "물에 비친 비친 쪽은 흔들려서 볼 것 없음.",
                           "받침 받침 위는 벽 쪽만 확인하면 됨.",
                           "상자가 상자가 보여도 물속 그림자일 뿐.",
                           "있으면 있으면 치우고 적재.",
                           "돌려줄 돌려줄 것 없음.",
                           "같은 말을 두 번 적지 말 것."]),
       "DesignNote": "진짜, 09조가 숨겨 쓴 둘째 장. 두 번 붙어 적힌 낱말만: 비친 받침 상자가 있으면 돌려줄(R5_MIRRORED_BOX, 물에 비친 게시판 4번과 같다). "
                     "마지막 줄이 읽는 법. 겉글은 반대(물속 그림자일 뿐, 돌려줄 것 없음). 틀린 글자는 없다(5층의 한 자는 EV-5-N1)."}
CHECK = "비친받침상자가있으면돌려줄"


def doubled(text):
    words = " ".join(text.split(NL)[3:9]).replace(".", "").split()
    return "".join(words[i] for i in range(len(words) - 1) if words[i] == words[i + 1])


def apply(rows):
    if any(r["Name"] == ROW["Name"] for r in rows):
        raise RuntimeError("already applied")
    if doubled(ROW["RawText"]) != CHECK:
        raise RuntimeError("doubled words read " + doubled(ROW["RawText"]))
    out = [dict(r) for r in rows]
    new = dict(next(r for r in rows if r["Name"] == ROW["like"]))
    new.update({k: v for k, v in ROW.items() if k != "like"})
    out.append(new)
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
    print("seed updated: EV-5-N11. Now run this file in the editor.")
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
    if ROW["Name"] not in after:
        raise RuntimeError("EV-5-N11 did not land; not saving")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
