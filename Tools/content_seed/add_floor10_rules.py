# Floor 10's records (Docs/기획/확정_정리.md, 10층): the office's board with its seven true lines, the company's
# sheet beside it (torn under its ninth line on day 16, whole on day 17), 13조's report sheets by the doors, and on day 17
# two letters and one sheet that is word for word floor 7's letter.
# Two runs: plain Python (seed only), then in the editor, closed first (check SAVED=True):
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

BOARD = ["[10층 배송 안내]",
         "1. 화물은 문 앞에 두십시오.",
         "2. 이 층의 호수는 1009호까지입니다.",
         "3. 호수판이 바뀌어 있으면 엘리베이터에서 세어 찾으십시오.",
         "4. 문 앞에 화물이 먼저 놓여 있으면 두지 마십시오.",
         "5. 등 뒤에서 셔터 소리가 나면 돌아보지 마십시오.",
         "6. 복도 안쪽에 불빛이 하나 더 보이면 그쪽으로 걷지 마십시오.",
         "7. 엘리베이터 문이 닫혀 있는 동안에는 화물을 두지 마십시오.",
         "",
         "안내는 변경되지 않았습니다."]

PAPER_HEAD = ["현장 수칙 정리본 · 10층",
              "취합 대상: 탐사 01조 ~ 13조 · 취합 완료: 탐사 14조 배정 전",
              ""]
PAPER_TOP = ["1. 화물은 문 앞에 둔다.",
             "2. 이 층의 호수는 1009호까지다.",
             "3. 호수판이 바뀌어 있으면 엘리베이터에서 세어 찾는다.",
             "4. 문 앞에 화물이 먼저 놓여 있으면 두지 않는다.",
             "5. 등 뒤에서 셔터 소리가 나면 돌아보지 않는다.",
             "6. 복도 안쪽에 불빛이 하나 더 보이면 그쪽으로 걷지 않는다.",
             "7. 엘리베이터 문이 닫혀 있는 동안에는 화물을 두지 않는다.",
             "8. 수첩에 쓰지 않은 줄이 있으면 판정을 받지 않는다.",
             "9. 태블릿에 보내지 않은 말이 올라가 있으면 답하지 않는다."]
PAPER_REST = ["10. 벽에 그림자가 둘이면 그 문에는 두지 않는다. 다른 집을 다녀온 뒤에 둔다.",
              "11. 문 안에서 걷는 소리가 나면 화물을 두고 바로 물러난다.",
              "12. 송장의 받는 곳이 손으로 고쳐져 있으면 인쇄된 호수에 둔다.",
              "13. 송장이 없는 화물은 두지 않는다. 관리실에 맡긴다.",
              "14. 문 앞에서 걸음에 소리가 나지 않으면 그 문에는 두지 않는다."]

ROWS = [
    {"like": "EV-9-N1", "Name": "EV-10-02", "FoundAt": "10층 엘리베이터 앞 게시판 옆", "AppliesToFloor": "F10",
     "Medium": "CompanyManual", "ClaimedAuthor": "회사", "RecoveryDay": 0,
     "RawText": NL.join(PAPER_HEAD + PAPER_TOP + ["", "(아래가 찢겨 나갔다. 번호 자국이 14까지 남아 있다.)"]),
     "DesignNote": "회사 서식, 진짜. 16일차. 8·9번(수첩·태블릿, 회사의 장비)은 여기서만 안다. 10~14는 찢겨 있고 숨은 글 다섯 장으로 얻는다. "
                   "작성일이 내가 배정되기 전이다."},
    {"like": "EV-9-N1", "Name": "EV-10-03", "FoundAt": "10층 엘리베이터 앞 게시판 옆", "AppliesToFloor": "F10",
     "Medium": "CompanyManual", "ClaimedAuthor": "회사", "RecoveryDay": 0,
     "RawText": NL.join(PAPER_HEAD + PAPER_TOP + PAPER_REST
                        + ["", "확인 순서: 1003 → 1001 → 1006 → 1005 → 1008 → 1010"]),
     "DesignNote": "회사 서식, 진짜. 17일차의 온전한 모습. 어제 푼 다섯 줄이 처음부터 인쇄돼 있다. 맨 아래 확인 순서는 17일차 그림자가 "
                   "허락하는 순서와 같고 1010으로 끝난다(게시판 2번과 나란히). 뜻은 적지 않는다."},
    {"like": "EV-9-N1", "Name": "EV-10-N0", "FoundAt": "10층 엘리베이터 앞 왼쪽 벽", "AppliesToFloor": "F10", "RecoveryDay": 16,
     "RawText": NL.join(["현장 보고 · 탐사 13조 · 접수 10-0", "", "셋이 올라옴.", "내려거는 것은 넷."]),
     "DesignNote": "진짜. 틀린 글자 거 → 가(진엔딩 여덟째 글자, L10). 셋이 올라왔는데 내려가는 것은 넷. 무엇이 같이 내려갔는지는 적지 않는다."},
    {"like": "EV-9-N1", "Name": "EV-10-N1", "FoundAt": "10층 1001호 옆", "AppliesToFloor": "F10", "RecoveryDay": 16,
     "RawText": NL.join(["현장 보고 · 탐사 13조 · 접수 10-1", "",
                         "벽에 그림자가          지는 것은 랜턴 때문이다.",
                         "둘이면 그 문은          빛이 잘 드는 문이니",
                         "나중에 둔다          생각하지 말고 바로 둔다.",
                         "다른 집부터          가면 돌아올 때 헷갈린다.",
                         "", "(종이 한가운데에 세로로 접힌 자국이 있다.)"]),
     "DesignNote": "수칙 10. 접힌 왼쪽 반만: 벽에 그림자가 둘이면 그 문은 나중에 둔다 다른 집부터. 겉글은 반대."},
    {"like": "EV-9-N1", "Name": "EV-10-N2", "FoundAt": "10층 1003호 옆", "AppliesToFloor": "F10", "RecoveryDay": 16,
     "RawText": NL.join(["현장 보고 · 탐사 13조 · 접수 10-2", "",
                         "안에서 소리가 나는 집은 서두를 것 없다. 그 문 앞이 화물 둘 장소",
                         "두고 난 뒤에도 떠나지 않는다. 문 앞이 지킬 자리",
                         "소리가 그칠 때까지 선다. 서 있는 것은 나 하나",
                         "돌아서지 않는다. 볼 곳은 문의 정면",
                         "먼저 자리를 뜬 사람은 다쳤다. 둘 모두",
                         "소리가 그친 뒤에 적는다. 그날의 보고",
                         "서 있던 시간도 근무로 친다. 회사의 평가"]),
     "DesignNote": "수칙 11. 줄의 마지막 글자: 소리나면두고가. 겉글은 반대(서 있으라)."},
    {"like": "EV-9-N1", "Name": "EV-10-N3", "FoundAt": "10층 1005호 옆", "AppliesToFloor": "F10", "RecoveryDay": 16,
     "RawText": NL.join(["현장 보고 · 탐사 13조 · 접수 10-3", "",
                         "송장의 받는 곳이 고쳐져 있으면 고친 쪽이 맞다.",
                         "손글씨 손글씨는 카운터에서 바로잡아 준 것이다.",
                         "인쇄는 믿지 말고 말고 고친 호수로 간다.",
                         "처음 인쇄된 인쇄된 호수는 접수 때 잘못 찍힌 것이다.",
                         "고친 호수 호수 앞에 두고 온다.",
                         "같은 말을 두 번 적지 말 것."]),
     "DesignNote": "수칙 12. 두 번 적힌 낱말만: 손글씨 말고 인쇄된 호수. 마지막 줄이 실마리. 겉글은 반대."},
    {"like": "EV-9-N1", "Name": "EV-10-N5", "FoundAt": "10층 1006호 옆", "AppliesToFloor": "F10", "RecoveryDay": 16,
     "RawText": NL.join(["현장 보고 · 탐사 13조 · 접수 10-5 · 문 앞에서 들은 것", "",
                         "1002호. 비닐 밟는 내 걸음, 등 울림. 둠 → 이상 없음.",
                         "1004호. 비닐 밟는 내 걸음, 등 울림. 둠 → 이상 없음.",
                         "1006호. 등 울림. 둠 → 대원 1명 발목.",
                         "1008호. 콘크리트 딛는 내 걸음, 작업등 줄 삐걱임. 둠 → 이상 없음.",
                         "",
                         "시끄러운 집을 조심할 것. 조용한 집이 안전하다."]),
     "DesignNote": "수칙 14, 짖지 않은 개. 1006호 줄에만 '내 걸음'이 없다. 마지막 줄의 지시는 반대."},
    {"like": "EV-9-N1", "Name": "EV-10-N4", "FoundAt": "10층 1008호 옆", "AppliesToFloor": "F10", "RecoveryDay": 16,
     "RawText": NL.join(["현장 보고 · 탐사 13조 · 접수 10-4", "",
                         "목록에 없던 상자가 하나 늘어 있음.",
                         "송장이 붙어 있지 않음.",
                         "복도 끝에 호수판 없는 문이 하나 있음. 거기 두기로 함.",
                         "두고 돌아와서 여기 표시하겠음. □",
                         "",
                         "(아래 귀퉁이, 다른 글씨)",
                         "ㅅㅈ ㅇㄴ ㄱ ㄷㅈ ㅁㄹ. ㄱㄹㅅㄹ."]),
     "DesignNote": "수칙 13. 표시 칸이 비어 있다. 첫소리: 송장 없는 건 두지 마라. 관리실로."},
    {"like": "EV-9-N1", "Name": "EV-10-L1", "FoundAt": "10층 엘리베이터 앞 왼쪽 벽", "AppliesToFloor": "F10", "RecoveryDay": 17,
     "RawText": NL.join(["다음 조에게 · 탐사 13조", "",
                         "우리 넷은 이번엔 흩어지지 않고 미리 정한 대로 안쪽으로 한 줄로 다녀라 하고 올라왔다."]),
     "DesignNote": "17일차. 셋째 낱말마다: 이번엔 미리 안쪽으로 다녀라. 한 겹 더, 그 첫 글자: 이미안다(푼 답 속에 한 겹 더). "
                   "'우리 넷'은 10-0의 '셋이 올라옴'과 맞지 않는다."},
    {"like": "EV-9-N1", "Name": "EV-10-L2", "FoundAt": "10층 열째 문 옆", "AppliesToFloor": "F10", "RecoveryDay": 17,
     "RawText": NL.join(["다음 조에게 · 탐사 13조", "",
                         "장부의 두 줄 가운데",
                         "          한 줄은 나중에 적힌 줄이다. 다 갖춰 적힌 줄,",
                         "가진 것이 적힌 줄이",
                         "          그 줄이다. 그러니 남은 빈 줄이",
                         "네 줄이다.",
                         "          그 줄을 지우고 가라. 지우지 않고",
                         "빈 줄은 두고 가라",
                         "          는 말은 듣지 마라."]),
     "DesignNote": "17일차. 왼쪽에 붙은 줄만: 장부의 두 줄 가운데 가진 것이 적힌 줄이 네 줄이다. 빈 줄은 두고 가라. "
                   "겉글은 빈 줄(그것의 줄)을 지우라고 한다."},
    {"like": "EV-7-N10", "Name": "EV-10-C1", "FoundAt": "10층 열째 문 옆", "AppliesToFloor": "F10", "RecoveryDay": 17,
     "DesignNote": "17일차. 7층 13조 편지(EV-7-N10)와 글자 하나 다르지 않다. 푸는 데는 쓰이지 않는다."},
]
BOARD_NOTE = ("관리실 게시판, 진짜. 일곱 줄 전부 참, 16·17일차 같다. 그것이 덧붙이는 줄은 없다. 건물의 것(문, 호수판, 복도, "
              "엘리베이터)만. 수첩과 태블릿은 회사 종이(EV-10-02/03)에.")


def apply(rows):
    if any(r["Name"] == ROWS[0]["Name"] for r in rows):
        raise RuntimeError("already applied")
    out = [dict(r) for r in rows]
    board = next(r for r in out if r["Name"] == "EV-10-01")
    board["RawText"] = NL.join(BOARD)
    board["DesignNote"] = BOARD_NOTE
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
    with open(SEED_JSON, "w", encoding="utf-8", newline=NL) as f:
        json.dump(apply(seed), f, ensure_ascii=False, indent=2)
        f.write(NL)
    print("seed updated: floor 10. Now run this file in the editor.")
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
    if after["EV-10-01"]["RawText"] != NL.join(BOARD):
        raise RuntimeError("board did not land; not saving")
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved))
    if not saved:
        raise RuntimeError("save failed")
