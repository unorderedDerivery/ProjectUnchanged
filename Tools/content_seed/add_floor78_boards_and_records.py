# 2026-11-20: floors 7 and 8, the boards and the records on the alley walls (Docs/기획/7-8층_기획서.html, 다섯째 판).
# Only what is read as plain text. The chalk letters, the writing that shows under the green lamp, the torn note's right
# half, the door notes and the note about yesterday come with the puzzles.
# The teams' own hand writes "돌아오지 않음" for one of them who did not come back; "미복귀" is the company's word.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")


def row(name, floor, found, medium, author, text, day, note, time="unknown"):
    return {"Name": name, "FoundAt": found, "AppliesToFloor": floor, "Medium": medium, "ClaimedAuthor": author,
            "ClaimedTime": time, "RawText": text, "RecoveryDay": day, "DesignNote": note}


def report(team, number, lines):
    return "현장 보고 · 탐사 %s조 · 접수 %s\n\n%s" % (team, number, "\n".join(lines))


COMMON = ("[7·8층 공통 수칙]\n"
          "1. 화물은 문 앞에 두십시오.\n"
          "2. 발소리가 따라오면 멈춰서 돌아보십시오. 층 안의 계단에서도 같습니다.\n"
          "3. 이 두 층의 등은 흰 것뿐입니다. 초록 불은 끄고 지나가십시오.\n"
          "4. 못으로 박힌 종이는 촬영하지 마십시오.\n"
          "5. 발자국이 찍힌 길로 되돌아가지 마십시오.\n"
          "수칙은 변경되지 않았습니다.")
F8_LINES = ("[8층 배송 수칙]\n"
            "1. 빈손일 때는 초록 불이 꺼지지 않습니다. 돌아가십시오.\n"
            "2. 다리는 화물을 든 채로만 건너십시오.\n"
            "3. 보내는 이가 같은 화물은 이어서 두지 마십시오.\n")

NEW = [
    row("EV-78-01", "F7", "7·8층 계단 문 안쪽 게시판 (공통)", "PostedNotice", "관리실", COMMON, 0,
        "관리실의 공통 게시문, 진짜. 7층과 8층에 같은 글이 하나씩 붙는다. 더해지는 줄이 없다."),
    row("EV-7-01", "F7", "7층 계단 문 안쪽 게시판", "PostedNotice", "관리실",
        "[7층 배송 수칙]\n"
        "1. 화물을 내려놓기 전에 뒤를 한 번 돌아보십시오.\n"
        "2. 돌아봤을 때 발자국이 두 줄이면 한 번 더 돌아보십시오.\n"
        "3. 발자국이 올라간 계단으로 오르지 마십시오.\n"
        "4. 화물을 든 채로는 돌아보지 마십시오.\n"
        "수칙은 변경되지 않았습니다.", 0,
        "1~3은 관리실의 줄이고 참. 4는 그것이 끝줄 위에 더한 거짓 줄이고 첫날부터 있다. 1과 정면으로 부딪친다. 07-1과 13조의 숨은 글(넷째줄은거짓말)이 가른다."),
    row("EV-8-01", "F8", "8층 계단 문 안쪽 게시판", "PostedNotice", "관리실",
        F8_LINES + "수칙은 변경되지 않았습니다.", 0, "11일차의 8층 게시판. 셋 다 관리실의 줄이고 참."),
    row("EV-8-02", "F8", "8층 계단 문 안쪽 게시판", "PostedNotice", "관리실",
        F8_LINES + "4. 누르지 않았는데 벨이 울린 집은 그날 맨 나중에 두십시오.\n수칙은 변경되지 않았습니다.", 0,
        "12일차부터. 넷째 줄이 더해져 있고 참이다. 7층에서 '넷째 줄은 거짓'을 배운 사람이 걸린다. 11조의 초록 불빛 아래 글(여덟층넷째는참)이 가른다."),

    row("EV-7-N1", "F7", "7층 게시판 옆 벽", "HandNote", "탐사 13조",
        report("13", "07-1", ["화물을 든 채 발소리에 돌아봄 → 이상 없음.",
                              "내려놓기 전에 돌아봄 → 이상 없음. 돌아보지 않고 내려놓은 대원 → 부상."]), 11,
        "진짜. 게시판 1번이 참이고 4번이 거짓이라는 것."),
    row("EV-7-N2", "F7", "7층 게시판 옆 벽", "HandNote", "탐사 11조",
        report("11", "07-2", ["돌아본 뒤 온 길로 되돌아감. 발자국을 밟음 → 부상.", "옆 골목으로 돌아감 → 이상 없음."]), 11,
        "진짜. 공통 5번(발자국이 찍힌 길)의 사례."),
    row("EV-7-C1", "F7", "7층 게시판 맞은편 벽", "HandNote", "탐사 13조",
        report("13", "07-3", ["화물을 든 채 발소리에 돌아보지 않고 걸음 → 이상 없음. (대원 4)"]), 11,
        "그것이 쓴 것. 서식도 조 번호도 맞다. 회사 목록에서 07-3은 삭제된 번호이고 13조는 셋이다."),
    row("EV-7-N4", "F7", "7층 서쪽 긴 길 벽", "HandNote", "탐사 12조",
        report("12", "07-4", ["돌아봄. 발자국이 두 줄. 그대로 걸음 → 부상.", "다시 돌아봄 → 이상 없음."]), 11,
        "진짜. 7층 수칙 7(발자국 두 줄)."),
    row("EV-7-N5", "F7", "7층 안쪽 계단으로 가는 길목 벽", "HandNote", "탐사 12조",
        report("12", "07-5", ["첫 단에 발자국이 찍힌 계단으로 오른 대원 1명, 돌아오지 않음.", "다른 계단으로 오름 → 이상 없음."]), 11,
        "진짜. 7층 수칙 8(발자국이 올라간 계단)."),
    row("EV-7-N6", "F7", "7층 서쪽 묶음 벽", "HandNote", "탐사 13조",
        report("13", "07-6", ["문 앞에 발자국이 있는 집에 적재 → 부상.", "다른 집부터 돌고 옴. 발자국 없음. 적재 → 이상 없음."]), 11,
        "진짜. 7층 수칙 9(문 앞의 발자국)."),
    row("EV-7-N7", "F7", "7층 서쪽 골목 벽", "HandNote", "탐사 11조",
        report("11", "07-7", ["등이 꺼진 칸에서 발소리에 돌아봄 → 부상.", "불이 켜진 칸까지 가서 돌아봄 → 이상 없음."]), 11,
        "진짜. 7층 수칙 10(등이 꺼진 칸)."),
    row("EV-7-C2", "F7", "7층 서쪽 묶음 바깥벽", "HandNote", "탐사 09조",
        report("09", "07-9", ["발자국을 따라 온 길로 되돌아감 → 이상 없음.", "못으로 박힌 보고를 촬영해 회수함 → 이상 없음."]), 11,
        "그것이 쓴 것. 07-2와 정반대. 09조는 7층 이상 투입 목록에 없고 07-9라는 번호도 없다."),
    row("EV-7-N8", "F7", "7층 홀 벽", "HandNote", "탐사 13조",
        "다음 조에게 · 탐사 13조 · 접수 07-8\n\n"
        "말해 둔다. 게시판에 적힌 대로만 하면 된다. 우리는 그렇게 했다.\n"
        "짓다 만 벽이 많아도 길은 하나로 이어진다. 서두를 것 없다.\n"
        "거추장스러워도 화물은 내려놓지 말고 들고 다녀라.\n"
        "은근히 뒤가 신경 쓰여도 화물을 든 손부터 챙겨라.\n"
        "줄곧 앞만 보고 걸으면 된다. 뒤에서 나는 발소리는 우리 것이 울리는 것이다.\n"
        "째려보듯 뒤를 살피던 대원은 바닥의 먼쥐에 미끄러져 손목을 다쳤다.\n"
        "넷이 올라와 넷이 내려간다. 돌아보지 않은 덕이다.", 11,
        "진짜. 겉글은 시키는 말이고 숨은 글은 반대다. 문단 첫 글자를 끝에서부터: 넷째줄은거짓말. 틀린 글자: 먼쥐 → 지. '넷이'가 사람 수 트릭(13조는 셋)."),
    row("EV-7-N10", "F7", "7층 서쪽 골목 벽", "HandNote", "탐사 13조",
        "다음 조에게 · 탐사 13조 · 3교대 · 접수 07-10\n\n"
        "벽에서는 먼저 못박힌 것부터 찍어라. 종이 한 장도 찍지 않고 지나치지 마라.", 11,
        "진짜. 셋째 낱말마다: 못박힌 종이 찍지 마라 (셜록 홈즈 '글로리아 스콧호'). 실마리는 '3교대'."),
    row("EV-7-W1", "F7", "7층 안쪽 계단 어귀 벽에 박힌 상자의 송장", "HandNote", "불명",
        "운송장\n받는 곳: (지워짐)\n운송장 번호: 2-1 / 4\n　　　　　　 2-5 / 1 · 2 · 3 · 4 · 5 · 8 · 9 · 10 · 13 · 14 · 15", 11,
        "열쇠는 태블릿의 회사 업무 안내(EV-L-01). 꺾쇠 제목, 문장, 글자 순서(띄어쓰기 안 셈): 이 계단에서는 돌아보십시오. 공통 2번의 '층 안의 계단에서도'."),
    row("EV-7-T1", "F7", "7층 안쪽 계단 앞 바닥의 찢긴 종이 (왼쪽 반)", "TornPage", "탐사 11조",
        "현장 보고 · 탐사 1\n13조와 계단에서 엇갈렸다. 13조는 벽에서 손을\n13조의 글은 문단마다 한 자씩이다. 읽을 때는 처음\n벽에 박힌 상자의 번호는 회사가", 11,
        "세로로 찢긴 11조 메모의 왼쪽 반. 오른쪽 반은 12일차에 8층에서 나온다(퍼즐 작업 때)."),

    row("EV-8-N1", "F8", "8층 게시판 옆 벽", "HandNote", "탐사 12조",
        report("12", "08-1", ["초록 불이 켜진 채 그 밑을 지나간 대원 1명, 돌아오지 않음. 화물은 골목 벽에서 발견."]), 11,
        "진짜. 공통 3번(초록 불)."),
    row("EV-8-N2", "F8", "8층 게시판 맞은편 벽", "HandNote", "탐사 13조",
        report("13", "08-2", ["초록 불을 보고 서 있음. 꺼짐. 지나감 → 이상 없음.", "초록 불을 등지고 기다림. 꺼지지 않음."]), 11,
        "진짜. 초록 불을 끄는 법(바라보면 꺼진다)은 게시판에 없고 여기에만 있다."),
    row("EV-8-N3", "F8", "8층 서쪽 골목 벽", "HandNote", "탐사 13조",
        report("13", "08-3", ["보내는 이가 같은 화물 둘을 이어서 적재 → 둘째에서 부상.", "사이에 아래층 화물을 두고 옴 → 이상 없음."]), 11,
        "진짜. 8층 게시판 3번(보내는 이)의 사례."),
    row("EV-8-N5", "F8", "8층 안쪽 계단 어귀 벽", "HandNote", "탐사 11조",
        report("11", "08-5", ["올라온 계단으로 내려감 → 부상.", "다른 계단으로 내려감 → 이상 없음."]), 11,
        "진짜. 8층 수칙 10(올라온 계단)."),
    row("EV-8-N6", "F8", "8층 다리 건너편 벽", "HandNote", "탐사 13조",
        report("13", "08-6", ["깜빡이는 초록 불을 보고 서 있음. 꺼지지 않고 환해짐 → 부상.", "돌아서 다른 길로 감 → 이상 없음."]), 11,
        "진짜. 8층 수칙 11(깜빡이는 초록 불). Claude가 채운 수칙이라 확인 전."),
    row("EV-8-N8", "F8", "8층 다리 앞 벽", "HandNote", "탐사 11조",
        report("11", "08-8", ["벽에 우리 조가 어제 한 일이 적혀 있었다. 들른 집과 순서가 맞았다. 1층 으편함에 넣은 보고서에는 적지 않은 것도 있었다.",
                              "끝에 한 줄이 더 있었다. 적힌 대로 한 대원 → 부상."]), 11,
        "진짜. 13일차 '어제의 나를 적은 메모'를 가리는 실마리. 틀린 글자: 으편함 → 우."),
    row("EV-8-C1", "F8", "8층 서쪽 벽", "HandNote", "탐사 05조",
        report("05", "08-9", ["초록 불을 끄지 않고 지나감 → 이상 없음.", "깜빡이는 초록 불을 보고 서 있음. 꺼짐 → 이상 없음.",
                              "올라온 계단으로 내려감 → 이상 없음."]), 11,
        "그것이 쓴 것. 05조는 5층 배송 기록에 미복귀로 적혀 있고, 7층 이상 투입 목록에 없다. 08-9라는 번호도 없다."),
]

library = unreal.DataTableFunctionLibrary


def export_rows(table):
    path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
    if not library.export_data_table_to_json_file(table, path):
        raise RuntimeError("export failed")
    with open(path, encoding="utf-8") as f:
        rows = json.load(f)
    os.remove(path)
    return rows


def apply(rows):
    names = {r["Name"] for r in rows}
    clash = sorted(names & {r["Name"] for r in NEW})
    if clash:
        raise RuntimeError("already applied: %s" % clash)
    template = next(r for r in rows if r["Name"] == "EV-6-N7")
    out = [dict(r) for r in rows]
    for new in NEW:
        r = dict(template)
        r.update(new)
        out.append(r)
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for new in NEW:
    for field, value in new.items():
        if after.get(new["Name"], {}).get(field) != value:
            raise RuntimeError("the change did not land for %s.%s; not saving" % (new["Name"], field))
unreal.log_warning("ADDED=%d" % len(NEW))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
