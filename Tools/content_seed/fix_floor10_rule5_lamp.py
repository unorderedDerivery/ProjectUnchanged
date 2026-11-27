# Floor 10, rule 5: two shadows on the wall no longer mean "come back to that door later" (the round trips floors 7 and
# 8 already had). The second shadow stands in that work lamp's light; the box goes down in the light of another lamp,
# turned to the door. 10-1's folded left half says so, its face says to keep the lamp you have; day 17's 10-6 says the
# face again; the line at 1001 after 10-1 is taken answers the new reading. Runs after fix_floor10_drop_light.py.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

OLD5 = "5. 벽에 그림자가 둘이면 그 문에는 두지 않는다. 다른 집을 다녀온 뒤에 둔다."
NEW5 = "5. 벽에 그림자가 둘이면 그 등으로 비춘 채 두지 않는다. 다른 등으로 비추고 둔다."
N1 = NL.join(["현장 보고 · 탐사 13조 · 접수 10-1", "",
              "벽에 그림자가          지는 것은 작업등 때문이다.",
              "둘이면 그 등 말고          다른 데서 빛이 새는 것이니",
              "다른 등으로          옮겨 비출 것 없이 그 등으로",
              "비추고 둔다.          등을 돌리느라 시간을 쓰지 말 것.",
              "", "(종이 한가운데에 세로로 접힌 자국이 있다.)"])
N1_NOTE = ("수칙 5. 접힌 왼쪽 반만: 벽에 그림자가 둘이면 그 등 말고 다른 등으로 비추고 둔다. "
           "겉글은 반대(그 등 그대로 두라).")
M1 = NL.join(["현장 보고 · 접수 10-6", "",
              "작업등은 아홉 개다. 어제도 아홉 개였다.",
              "그림자가 둘이어도 그 등으로 두면 된다. 어제도 그랬다.",
              "꽃은 다섯 송이다. 어제도 다섯 송이.",
              "그림자가 둘이어도 그 등으로 두면 된다. 어제도 두면 된다.",
              "작업등은 아홉 개다. 어제도 열 개였다."])
R1 = "어느 등으로 할 건데?"
R1_NOTE = ("17일차. 10-1을 찍어 벽에서 사라진 자리에만 붙는다. 10-1 접힌 반쪽(다른 등으로)에 하는 대꾸라 푼 사람만 알아본다. "
           "그것이 내가 푼 것을 안다.")
P3_NOTE = ("회사 서식, 진짜. 17일차의 온전한 모습. 16일차에 찢겨 있던 줄이 처음부터 인쇄돼 있다. 맨 아래 확인 순서는 "
           "이 층의 문을 따라가다 1010으로 끝난다(게시판 2번과 나란히). 뜻은 적지 않는다.")
L3_NOTE = ("17일차. 회사 종이(EV-10-03)의 확인 순서는 1010으로 끝난다. 근거는 게시판 2번(1009호까지). "
           "그것은 13조도 흉내 내니, 이 쪽지가 진짜인지는 정하지 않는다.")


def apply(rows):
    out = [dict(r) for r in rows]
    by = {r["Name"]: r for r in out}
    paper = by["EV-10-03"]["RawText"]
    if NEW5 not in paper:
        if OLD5 not in paper:
            raise RuntimeError("EV-10-03: rule 5 not found")
        by["EV-10-03"]["RawText"] = paper.replace(OLD5, NEW5)
    by["EV-10-03"]["DesignNote"] = P3_NOTE
    by["EV-10-N1"]["RawText"] = N1
    by["EV-10-N1"]["DesignNote"] = N1_NOTE
    by["EV-10-M1"]["RawText"] = M1
    by["EV-10-R1"]["RawText"] = R1
    by["EV-10-R1"]["DesignNote"] = R1_NOTE
    by["EV-10-L3"]["DesignNote"] = L3_NOTE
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
    print("seed updated: floor 10 rule 5. Now run this file in the editor.")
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
    if NEW5 not in after["EV-10-03"]["RawText"] or after["EV-10-N1"]["RawText"] != N1 or after["EV-10-R1"]["RawText"] != R1:
        raise RuntimeError("did not land; not saving")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
