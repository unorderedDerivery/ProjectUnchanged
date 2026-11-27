# Floor 10: the board's line about one light too many down the corridor comes out. With work lamps all along the floor,
# "one more" says nothing, and on a floor whose idea is light it would keep the player from doing anything with it.
# So does the company sheet's "step back at once when something walks inside", since nothing says how soon or how far
# is at once; with it goes 13조's report 10-2 that taught it (its hidden answer and hint went out of the code).
# And "a box with no invoice goes to the 관리실" is floor 9's and floor 4's errand to the lobby counter over again
# (and the counter is not the 관리실); it comes out with 13조's report 10-4 that taught it.
# "No sound under your step at the door" is floor 4's sign over again, and 10-5 that taught it wrote down the
# writer's own footsteps, which no note does; both come out.
# What is left is numbered again. The checklist's ticked line for the light goes too.
# Runs after fix_floor10_board_trim.py.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
GONE = ("EV-10-N2", "EV-10-N4", "EV-10-N5")

BOARD = ["[10층 배송 안내]",
         "1. 화물은 문 앞에 두십시오.",
         "2. 이 층의 호수는 1009호까지입니다.",
         "3. 호수는 엘리베이터에서부터 문을 세어 찾으십시오. 왼쪽은 홀수, 오른쪽은 짝수입니다.",
         "4. 엘리베이터 문이 닫혀 있는 동안에는 화물을 두지 마십시오.",
         "",
         "안내는 변경되지 않았습니다."]
BOARD_NOTE = ("관리실 게시판, 진짜. 네 줄 전부 참, 16·17일차 같다. 그것이 덧붙이는 줄은 없다. 건물의 것(문, 호수, "
              "엘리베이터)만. 3번은 문을 세는 법: 엘리베이터에서부터, 왼쪽(서쪽 벽) 홀수, 오른쪽 짝수.")
PAPER_HEAD = ["현장 수칙 정리본 · 10층",
              "취합 대상: 탐사 01조 ~ 13조 · 취합 완료: 탐사 14조 배정 전",
              ""]
PAPER_TOP = ["1. 화물은 문 앞에 둔다.",
             "2. 이 층의 호수는 1009호까지다.",
             "3. 호수는 엘리베이터에서부터 문을 세어 찾는다. 왼쪽이 홀수, 오른쪽이 짝수다.",
             "4. 엘리베이터 문이 닫혀 있는 동안에는 화물을 두지 않는다."]
PAPER_REST = ["5. 벽에 그림자가 둘이면 그 문에는 두지 않는다. 다른 집을 다녀온 뒤에 둔다.",
              "6. 송장의 받는 곳이 손으로 고쳐져 있으면 인쇄된 호수에 둔다."]
PAPER16 = NL.join(PAPER_HEAD + PAPER_TOP + ["", "(아래가 찢겨 나갔다. 번호 자국이 6까지 남아 있다.)"])
PAPER17 = NL.join(PAPER_HEAD + PAPER_TOP + PAPER_REST
                  + ["", "확인 순서: 1003 → 1001 → 1006 → 1005 → 1008 → 1010"])
PAPER16_NOTE = ("회사 서식, 진짜. 16일차. 1~4는 게시판과 같다. 5~6은 찢겨 있고 13조 보고로 얻는다. "
                "작성일이 내가 배정되기 전이다. 찢긴 종이에서만 아는 줄은 지금 없다(새 수칙을 정할 때 다시 봄).")
CHECK_GONE = "복도 안쪽의 불빛 쪽으로 걷지 않았다 (O)" + NL


def apply(rows):
    out = [dict(r) for r in rows if r["Name"] not in GONE]
    by = {r["Name"]: r for r in out}
    by["EV-10-01"]["RawText"] = NL.join(BOARD)
    by["EV-10-01"]["DesignNote"] = BOARD_NOTE
    by["EV-10-02"]["RawText"] = PAPER16
    by["EV-10-02"]["DesignNote"] = PAPER16_NOTE
    by["EV-10-03"]["RawText"] = PAPER17
    check = by["EV-10-K1"]["RawText"]
    if CHECK_GONE in check:
        by["EV-10-K1"]["RawText"] = check.replace(CHECK_GONE, "")
    elif "불빛" in check:
        raise RuntimeError("EV-10-K1: light line not as expected")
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
    print("seed updated: floor 10 light line removed. Now run this file in the editor.")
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
    if any(g in after for g in GONE) or after["EV-10-01"]["RawText"] != NL.join(BOARD) or after["EV-10-03"]["RawText"] != PAPER17 or "불빛" in after["EV-10-K1"]["RawText"]:
        raise RuntimeError("did not land; not saving")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
