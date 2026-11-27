# Floor 10: the board's sixth line. Every work lamp is plugged into a cable reel on the floor and hums; one that is lit
# with its cable lying loose, and makes no sound, is not to be touched. The company sheet repeats the board, so its
# own lines move down one. Line 5 now says dark doors are lit with a work lamp first, so the finished part's doors
# (lit by their ceiling panels) are not caught by it. Runs after add_floor10_own_box.py.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

BOARD = ["[10층 배송 안내]",
         "작업등은 엘리베이터 쪽으로 세워 두었습니다. 필요하면 돌려 쓰십시오.",
         "",
         "1. 화물은 문 앞에 두십시오.",
         "2. 이 층의 호수는 1009호까지입니다.",
         "3. 호수는 엘리베이터에서부터 문을 세어 찾으십시오. 왼쪽은 홀수, 오른쪽은 짝수입니다.",
         "4. 엘리베이터 문이 닫혀 있는 동안에는 화물을 두지 마십시오.",
         "5. 어두운 문 앞에는 작업등으로 비춘 뒤에 화물을 두십시오.",
         "6. 전선이 꽂혀 있지 않은데 켜져 있는 작업등에는 손대지 마십시오.",
         "",
         "안내는 변경되지 않았습니다."]
BOARD_NOTE = ("관리실 게시판, 진짜. 여섯 줄 전부 참, 16·17일차 같다. 그것이 덧붙이는 줄은 없다. 제목 아래 번호 없는 줄은 "
              "작업등의 처음 모습(엘리베이터 쪽)과 돌려 쓰는 조작을 알린다. 3번은 문을 세는 법. 5번: 마감이 끊긴 쪽 문은 작업등으로만 "
              "밝아진다. 마감된 쪽은 천장등으로 밝아 작업등이 필요 없다. 6번: 작업등은 전선 릴에 꽂혀 웅웅거린다. 전선이 풀린 채 켜져 있고 소리가 없는 등은 그것의 것이다.")
PAPER_HEAD = ["현장 수칙 정리본 · 10층",
              "취합 대상: 탐사 01조 ~ 13조 · 취합 완료: 탐사 14조 배정 전",
              ""]
PAPER_TOP = ["1. 화물은 문 앞에 둔다.",
             "2. 이 층의 호수는 1009호까지다.",
             "3. 호수는 엘리베이터에서부터 문을 세어 찾는다. 왼쪽이 홀수, 오른쪽이 짝수다.",
             "4. 엘리베이터 문이 닫혀 있는 동안에는 화물을 두지 않는다.",
             "5. 어두운 문 앞에는 작업등으로 비춘 뒤에 화물을 둔다.",
             "6. 전선이 꽂혀 있지 않은데 켜져 있는 작업등에는 손대지 않는다."]
PAPER_MID = ["7. 벽에 그림자가 둘이면 그 등으로 비춘 채 두지 않는다. 다른 등으로 비추고 둔다.",
             "8. 송장의 받는 곳이 손으로 고쳐져 있으면 인쇄된 호수에 둔다."]
OWN = "9. 내 것 같은 화물은 어느 문에도, 카운터에도 두지 않는다. 들고 현관으로 나간다."
PAPER16 = NL.join(PAPER_HEAD + PAPER_TOP + ["", "(가운데가 찢겨 나갔다. 7·8번 자리에 번호 자국만 남아 있다.)", "", OWN])
PAPER17 = NL.join(PAPER_HEAD + PAPER_TOP + PAPER_MID + [OWN]
                  + ["", "확인 순서: 1003 → 1001 → 1006 → 1005 → 1008 → 1010"])
PAPER16_NOTE = ("회사 서식, 진짜. 16일차. 1~6은 게시판과 같다. 7·8은 찢겨 있고 13조 보고로 얻는다. 9번(내 것 같은 화물은 "
                "들고 현관으로)은 여기서만 안다. 무엇이 내 것인지는 적지 않는다. 그런 상자는 17일차에 온다.")


def apply(rows):
    out = [dict(r) for r in rows]
    by = {r["Name"]: r for r in out}
    by["EV-10-01"]["RawText"] = NL.join(BOARD)
    by["EV-10-01"]["DesignNote"] = BOARD_NOTE
    by["EV-10-02"]["RawText"] = PAPER16
    by["EV-10-02"]["DesignNote"] = PAPER16_NOTE
    by["EV-10-03"]["RawText"] = PAPER17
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
    print("seed updated: floor 10 unplugged lamp. Now run this file in the editor.")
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
    if after["EV-10-01"]["RawText"] != NL.join(BOARD) or after["EV-10-03"]["RawText"] != PAPER17:
        raise RuntimeError("did not land; not saving")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
