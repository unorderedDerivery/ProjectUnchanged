# Floor 10: the work lamps' rules, and the records that teach the company sheet's lines.
# Board 7: a box set down in a lamp's light keeps that light. Board 8: no lamp is turned onto a door whose number the
# floor does not have. Sheet 10: no door is lit by two lamps (two lights give two shadows, and 9's second shadow can no
# longer be told). 13조's 10-2 is a lamp check whose inserted lines, the ones that do not begin with a door, say so;
# its face recommends two lamps. 10-3 now carries the invoice copy it is about, its number corrected in pen; the line
# its writer meant to strike on coming back is not struck. The letter on day 17 is signed by the third of them (every
# third word). Day 17's 10-6 is headed 탐사 14조. Runs after add_floor10_unplugged_lamp.py.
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
         "7. 작업등으로 비추고 둔 화물에서는 그 빛을 거두지 마십시오.",
         "8. 이 층에 없는 호수의 문은 작업등으로 비추지 마십시오.",
         "",
         "안내는 변경되지 않았습니다."]
BOARD_NOTE = ("관리실 게시판, 진짜. 여덟 줄 전부 참, 16·17일차 같다. 그것이 덧붙이는 줄은 없다. 제목 아래 번호 없는 줄은 "
              "작업등의 처음 모습(엘리베이터 쪽)과 돌려 쓰는 조작을 알린다. 3번은 문을 세는 법. 5번: 마감이 끊긴 쪽 문은 작업등으로만 "
              "밝아진다. 마감된 쪽은 천장등으로 밝아 작업등이 필요 없다. 6번: 작업등은 전선 릴에 꽂혀 웅웅거린다. 전선이 풀린 채 켜져 "
              "있고 소리가 없는 등은 그것의 것이다. 7번: 둔 상자를 비추던 등은 그 자리에 묶인다(등을 아껴 쓰게 됨). 8번: 열째 문.")
PAPER_HEAD = ["현장 수칙 정리본 · 10층",
              "취합 대상: 탐사 01조 ~ 13조 · 취합 완료: 탐사 14조 배정 전",
              ""]
PAPER_TOP = ["1. 화물은 문 앞에 둔다.",
             "2. 이 층의 호수는 1009호까지다.",
             "3. 호수는 엘리베이터에서부터 문을 세어 찾는다. 왼쪽이 홀수, 오른쪽이 짝수다.",
             "4. 엘리베이터 문이 닫혀 있는 동안에는 화물을 두지 않는다.",
             "5. 어두운 문 앞에는 작업등으로 비춘 뒤에 화물을 둔다.",
             "6. 전선이 꽂혀 있지 않은데 켜져 있는 작업등에는 손대지 않는다.",
             "7. 작업등으로 비추고 둔 화물에서는 그 빛을 거두지 않는다.",
             "8. 이 층에 없는 호수의 문은 작업등으로 비추지 않는다."]
PAPER_MID = ["9. 벽에 그림자가 둘이면 그 등으로 비춘 채 두지 않는다. 다른 등으로 비추고 둔다.",
             "10. 한 문 앞을 작업등 두 대로 비춘 채 화물을 두지 않는다.",
             "11. 송장의 받는 곳이 손으로 고쳐져 있으면 인쇄된 호수에 둔다."]
OWN = "12. 내 것 같은 화물은 어느 문에도, 카운터에도 두지 않는다. 들고 현관으로 나간다."
PAPER16 = NL.join(PAPER_HEAD + PAPER_TOP + ["", "(가운데가 찢겨 나갔다. 9·10·11번 자리에 번호 자국만 남아 있다.)", "", OWN])
PAPER17 = NL.join(PAPER_HEAD + PAPER_TOP + PAPER_MID + [OWN]
                  + ["", "확인 순서: 1003 → 1001 → 1006 → 1005 → 1008 → 1010"])
PAPER16_NOTE = ("회사 서식, 진짜. 16일차. 1~8은 게시판과 같다. 9~11은 찢겨 있고 13조 보고(10-1, 10-2, 10-3)로 얻는다. 12번(내 것 "
                "같은 화물은 들고 현관으로)은 여기서만 안다. 무엇이 내 것인지는 적지 않는다. 그런 상자는 17일차에 온다.")

N2 = NL.join(["현장 보고 · 탐사 13조 · 접수 10-2 · 작업등 점검", "",
              "1006호 앞. 등 한 대. 전선 릴 정상.",
              "1007호 앞. 등 두 대로 비춤. 그림자가 옅어져 일하기 편하다.",
              "한 문에 등은 하나만.",
              "1008호 앞. 등 한 대. 전선 릴 정상.",
              "둘로 비추면 그림자도 둘.",
              "1009호 앞. 등 두 대로 비춤. 대원 2 손등.",
              "어느 쪽이 내 것인지 모른다.",
              "",
              "오늘 점검 끝. 어두운 집은 두 대로 비추는 쪽이 낫다."])
N2_NOTE = ("수칙 10. 호수로 시작하지 않는 줄(끼워 넣은 줄)만: 한 문에 등은 하나만 / 둘로 비추면 그림자도 둘 / 어느 쪽이 내 것인지 "
           "모른다. 두 대로 비춘 1009호는 다쳤다. 둘째 줄의 요령과 마지막 줄은 미끼(두 대로 비추라).")
N3 = NL.join(["현장 보고 · 탐사 13조 · 접수 10-3", "",
              "(송장 사본이 붙어 있다. 받는 곳에 인쇄된 1005호 위로 볼펜으로 1007호.)",
              "카운터에서 받을 때부터 볼펜으로 고쳐져 있었음.",
              "카운터에서 바로잡아 준 것으로 보고 1007호에 두러 감.",
              "돌아와서 이 줄에 줄을 긋겠음.",
              "",
              "대원 3. 다음 날 같은 송장의 상자를 인쇄된 1005호에 둠. 이상 없음."])
N3_NOTE = ("수칙 11. 보고에 붙은 송장 사본 자체가 징후(손글씨로 고친 받는 곳). 고친 쪽으로 간 대원의 줄은 그어지지 않았다"
           "(돌아오지 못함). 인쇄된 쪽에 둔 대원 3은 이상 없음.")
L1 = NL.join(["다음 조에게 · 탐사 13조 · 셋째가 씀", "",
              "우리 넷은 이번엔 흩어지지 않고 미리 정한 대로 안쪽으로 한 줄로 다녀라 하고 올라왔다."])
M1_OLD = "현장 보고 · 접수 10-6"
M1_NEW = "현장 보고 · 탐사 14조 · 접수 10-6"


def apply(rows):
    out = [dict(r) for r in rows]
    by = {r["Name"]: r for r in out}
    by["EV-10-01"]["RawText"] = NL.join(BOARD)
    by["EV-10-01"]["DesignNote"] = BOARD_NOTE
    by["EV-10-02"]["RawText"] = PAPER16
    by["EV-10-02"]["DesignNote"] = PAPER16_NOTE
    by["EV-10-03"]["RawText"] = PAPER17
    if "EV-10-N2" not in by:
        new = dict(by["EV-10-N1"])
        new.update({"Name": "EV-10-N2", "FoundAt": "10층 1007호 옆"})
        out.append(new)
        by["EV-10-N2"] = new
    by["EV-10-N2"]["RawText"] = N2
    by["EV-10-N2"]["DesignNote"] = N2_NOTE
    by["EV-10-N3"]["RawText"] = N3
    by["EV-10-N3"]["DesignNote"] = N3_NOTE
    by["EV-10-L1"]["RawText"] = L1
    m1 = by["EV-10-M1"]["RawText"]
    if not m1.startswith(M1_NEW):
        if not m1.startswith(M1_OLD):
            raise RuntimeError("EV-10-M1: header not as expected")
        by["EV-10-M1"]["RawText"] = M1_NEW + m1[len(M1_OLD):]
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
    print("seed updated: floor 10 lamp rules and records. Now run this file in the editor.")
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
    if (after["EV-10-01"]["RawText"] != NL.join(BOARD) or after["EV-10-03"]["RawText"] != PAPER17
            or after.get("EV-10-N2", {}).get("RawText") != N2 or after["EV-10-N3"]["RawText"] != N3
            or not after["EV-10-M1"]["RawText"].startswith(M1_NEW)):
        raise RuntimeError("did not land; not saving")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
