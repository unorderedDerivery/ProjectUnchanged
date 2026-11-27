# Floor 10: the board's lines 4 (a box already at the door) and 5 (the shutter behind you) come out, being tricks the
# floors below already used, and so do the company sheet's 8 (a line in the notebook you did not write) and 9 (a message
# on the tablet you did not send), which nobody could tell. What is left is numbered again from 1. Line 3 now says how
# the doors are counted: from the elevator, odd on the left and even on the right. The floor plan beside the board
# (EV-10-MAP) comes out. The checklist's ticked line about the shutter goes with its rule.
# Runs after add_floor10_rules.py, add_floor10_tricks.py and fix_floor10_rule3_n5.py.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
GONE = ("EV-10-MAP",)

BOARD = ["[10층 배송 안내]",
         "1. 화물은 문 앞에 두십시오.",
         "2. 이 층의 호수는 1009호까지입니다.",
         "3. 호수는 엘리베이터에서부터 문을 세어 찾으십시오. 왼쪽은 홀수, 오른쪽은 짝수입니다.",
         "4. 복도 안쪽에 불빛이 하나 더 보이면 그쪽으로 걷지 마십시오.",
         "5. 엘리베이터 문이 닫혀 있는 동안에는 화물을 두지 마십시오.",
         "",
         "안내는 변경되지 않았습니다."]
BOARD_NOTE = ("관리실 게시판, 진짜. 다섯 줄 전부 참, 16·17일차 같다. 그것이 덧붙이는 줄은 없다. 건물의 것(문, 호수, 복도, "
              "엘리베이터)만. 3번은 문을 세는 법: 엘리베이터에서부터, 왼쪽(서쪽 벽) 홀수, 오른쪽 짝수.")

PAPER_HEAD = ["현장 수칙 정리본 · 10층",
              "취합 대상: 탐사 01조 ~ 13조 · 취합 완료: 탐사 14조 배정 전",
              ""]
PAPER_TOP = ["1. 화물은 문 앞에 둔다.",
             "2. 이 층의 호수는 1009호까지다.",
             "3. 호수는 엘리베이터에서부터 문을 세어 찾는다. 왼쪽이 홀수, 오른쪽이 짝수다.",
             "4. 복도 안쪽에 불빛이 하나 더 보이면 그쪽으로 걷지 않는다.",
             "5. 엘리베이터 문이 닫혀 있는 동안에는 화물을 두지 않는다."]
PAPER_REST = ["6. 벽에 그림자가 둘이면 그 문에는 두지 않는다. 다른 집을 다녀온 뒤에 둔다.",
              "7. 문 안에서 걷는 소리가 나면 화물을 두고 바로 물러난다.",
              "8. 송장의 받는 곳이 손으로 고쳐져 있으면 인쇄된 호수에 둔다.",
              "9. 송장이 없는 화물은 두지 않는다. 관리실에 맡긴다.",
              "10. 문 앞에서 걸음에 소리가 나지 않으면 그 문에는 두지 않는다."]
PAPER16 = NL.join(PAPER_HEAD + PAPER_TOP + ["", "(아래가 찢겨 나갔다. 번호 자국이 10까지 남아 있다.)"])
PAPER17 = NL.join(PAPER_HEAD + PAPER_TOP + PAPER_REST
                  + ["", "확인 순서: 1003 → 1001 → 1006 → 1005 → 1008 → 1010"])
PAPER16_NOTE = ("회사 서식, 진짜. 16일차. 1~5는 게시판과 같다. 6~10은 찢겨 있고 13조 보고로 얻는다. "
                "작성일이 내가 배정되기 전이다. 찢긴 종이에서만 아는 줄은 지금 없다(새 수칙을 정할 때 다시 봄).")

CHECK_OLD = "등 뒤의 셔터 소리에 돌아보지 않았다 (O)"
CHECK_NEW = "복도 안쪽의 불빛 쪽으로 걷지 않았다 (O)"


def apply(rows):
    out = [dict(r) for r in rows if r["Name"] not in GONE]
    by = {r["Name"]: r for r in out}
    by["EV-10-01"]["RawText"] = NL.join(BOARD)
    by["EV-10-01"]["DesignNote"] = BOARD_NOTE
    by["EV-10-02"]["RawText"] = PAPER16
    by["EV-10-02"]["DesignNote"] = PAPER16_NOTE
    by["EV-10-03"]["RawText"] = PAPER17
    check = by["EV-10-K1"]["RawText"]
    if CHECK_NEW not in check:
        if CHECK_OLD not in check:
            raise RuntimeError("EV-10-K1: shutter line not found")
        by["EV-10-K1"]["RawText"] = check.replace(CHECK_OLD, CHECK_NEW)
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
    print("seed updated: floor 10 board trimmed, plan removed. Now run this file in the editor.")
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
    if any(g in after for g in GONE) or after["EV-10-01"]["RawText"] != NL.join(BOARD) or after["EV-10-03"]["RawText"] != PAPER17:
        raise RuntimeError("did not land; not saving")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
