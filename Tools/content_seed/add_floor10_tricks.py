# Floor 10, day 17's sheets about the player and the company's sheet (Docs/기획/확정_정리.md, 10층), and a second hand on
# 10-3. Runs after add_floor10_rules.py.
#   K1  the work checklist by the elevator: day 17's work already ticked, the last two boxes empty
#   L3  13조 about the company's sheet: it was up before they came, nobody knew who put it there; not to its last stop
#   M1  a report numbered after 13조's that knows the five flowers: only the player has them, and the player writes no
#       sheets. It says the opposite of rule 10, repeats itself and slips (nine lamps, then ten: rule 6, the tenth door)
#   R1  at 1001, once 10-1 has been taken: an answer to what 10-1's folded half said
#   N3  someone went by its face and was to strike a line on coming back; the line is not struck
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

N3_TAIL = ["", "(아래, 다른 글씨)", "이 보고대로 고친 호수에 두러 감. 돌아와서 이 줄에 줄을 긋겠음."]

ROWS = [
    {"like": "EV-9-N1", "Name": "EV-10-K1", "FoundAt": "10층 엘리베이터 앞 왼쪽 벽", "AppliesToFloor": "F10", "RecoveryDay": 17,
     "ClaimedAuthor": "불명",
     "RawText": NL.join(["작업 전 안전 점검표 · 10층 · 17일차", "",
                         "게시판을 확인했다 (O)",
                         "13조 보고서를 모두 회수했다 (O)",
                         "화물을 문 앞에 두었다 (O)",
                         "등 뒤의 셔터 소리에 돌아보지 않았다 (O)",
                         "확인 순서대로 다녔다 ( )",
                         "열째 문 앞에 섰다 ( )",
                         "",
                         "점검자: 탐사 14조"]),
     "DesignNote": "17일차. 누가 썼는지 없다. 오늘 할 일에 아침부터 (O)가 찍혀 있다. 퍼즐 답은 없고 게시판에 있는 일만. "
                   "빈 두 칸이 회사 종이의 확인 순서와 그 끝 1010을 가리킨다."},
    {"like": "EV-9-N1", "Name": "EV-10-L3", "FoundAt": "10층 엘리베이터 앞 회사 종이 옆", "AppliesToFloor": "F10", "RecoveryDay": 17,
     "RawText": NL.join(["다음 조에게 · 탐사 13조", "",
                         "그 종이는 우리가 올라왔을 때 이미 게시판 옆에 붙어 있었다.",
                         "누가 붙였는지는 아무도 몰랐다.",
                         "맨 아래 순서는 끝까지 따라가지 마라."]),
     "DesignNote": "17일차. 회사 종이(EV-10-03)의 확인 순서는 그림자 순서와 끝까지 맞다가 1010으로 끝난다. 근거는 게시판 2번(1009호까지). "
                   "그것은 13조도 흉내 내니 이 쪽지가 진짜인지는 정하지 않는다."},
    {"like": "EV-9-N1", "Name": "EV-10-M1", "FoundAt": "10층 1003호 옆", "AppliesToFloor": "F10", "RecoveryDay": 17,
     "ClaimedAuthor": "불명",
     "RawText": NL.join(["현장 보고 · 접수 10-6", "",
                         "작업등은 아홉 개다. 어제도 아홉 개였다.",
                         "그림자가 둘인 문에는 바로 두면 된다. 어제도 그랬다.",
                         "꽃은 다섯 송이다. 어제도 다섯 송이.",
                         "그림자가 둘인 문에는 바로 두면 된다. 어제도 두면 된다.",
                         "작업등은 아홉 개다. 어제도 열 개였다."]),
     "DesignNote": "17일차, 가짜. 13조 번호를 이었지만 꽃을 안다: 꽃은 나만 가졌고 나는 쪽지를 쓸 수 없다. 수칙 10의 반대를 말한다. "
                   "하찮은 것을 적고 되풀이하다 어긋난다(두면 된다, 열 개). 작업등은 문마다 하나 아홉, 열 개는 게시판 6번과 열째 문."},
    {"like": "EV-9-N1", "Name": "EV-10-R1", "FoundAt": "10층 1001호 옆", "AppliesToFloor": "F10", "RecoveryDay": 17,
     "ClaimedAuthor": "불명",
     "RawText": "다른 집은 다녀왔어?",
     "DesignNote": "17일차. 10-1을 떼어 간 자리에만 붙는다. 10-1의 접힌 반쪽(다른 집부터)에 하는 대꾸. 푼 사람만 안다. "
                   "17일차 순서에서 1001은 둘째라 순서대로 왔으면 1003을 다녀온 뒤다."},
]


def apply(rows):
    if any(r["Name"] == ROWS[0]["Name"] for r in rows):
        raise RuntimeError("already applied")
    out = [dict(r) for r in rows]
    n3 = next(r for r in out if r["Name"] == "EV-10-N3")
    n3["RawText"] = n3["RawText"] + NL + NL.join(N3_TAIL)
    n3["DesignNote"] = n3["DesignNote"] + " 아래 다른 글씨: 겉글대로 하러 갔고 돌아와 줄을 긋겠다고 했는데 그어져 있지 않다."
    for row in ROWS:
        new = dict(next(r for r in rows if r["Name"] == row["like"]))
        new.update({k: v for k, v in row.items() if k != "like"})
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
    print("seed updated: floor 10 day 17 sheets. Now run this file in the editor.")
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
    for row in ROWS:
        if row["Name"] not in after:
            raise RuntimeError(row["Name"] + " did not land; not saving")
    if not after["EV-10-N3"]["RawText"].endswith(N3_TAIL[-1]):
        raise RuntimeError("10-3 did not land; not saving")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
