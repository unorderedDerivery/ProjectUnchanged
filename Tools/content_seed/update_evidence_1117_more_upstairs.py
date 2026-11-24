# 2026-11-17: the floors have more rules the higher they are and had the same number of records (eleven each). Floors 5
# and 6 get more: 13 and 14.
#   EV-5-N10  11조, day 7: a report signed by 03조 hangs on floor 5, and 03조 was never sent above floor 3. Seen the day
#             before the made-up reports themselves turn up
#   EV-5-C4   day 8: another report the thing put together, of floor 4's lines about shoes
#   EV-6-C1   day 9: 09조's report on ripples from floor 5, copied onto floor 6's wall. Nothing ripples on floor 6: the
#             thing copies and does not know where a thing belongs
#   EV-6-N7   12조, day 9: what following that sheet cost (the water passed the red line while they waited)
#   EV-6-C2   day 10: a sheet with no twin beside it that says the opposite of the office's board about the red line.
#             The water does not show it, and the board on the left says otherwise
# None of floor 6's three is a pair hung side by side, which the floor already has five of.
# The lines of C4 and C1 are taken letter for letter from other records; change those and these must follow.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

RIPPLES = ("현장 보고 · 탐사 09조\n위치: 5층 502호\n확인: 문 아래에서 물결이 번져 나옴.\n"
           "사례 1. 물결이 나오는 중 받침에 적재 → 대원 발목을 잡힘.\n사례 2. 물결이 멎은 뒤 적재 → 이상 없음.")


def row(name, floor, found_at, author, text, day, note, time="unknown"):
    return {
        "Name": name, "FoundAt": found_at, "AppliesToFloor": floor, "Medium": "HandNote",
        "ClaimedAuthor": author, "ClaimedTime": time, "RawText": text, "RecoveryDay": day, "DesignNote": note,
    }


# after which record each new one goes
NEW_ROWS = {
    "EV-5-C3": [
        row("EV-5-N10", "F5", "5층 동쪽 복도 벽에 붙은 메모", "탐사 11조",
            "현장 보고 · 탐사 11조 · 22:05\n"
            "위치: 5층 가운데 복도\n"
            "확인: 03조 이름으로 된 보고가 벽에 붙어 있음. 03조의 배정은 3층까지임.\n"
            "확인: 적힌 문장은 3층에서 회수한 기록에 있는 것과 같음.\n"
            "조치: 떼지 않고 둠.",
            7, "탐사자 메모, 진짜. 괴이가 짠 보고(EV-5-C2, EV-5-C4)를 하루 앞서 알린다. 가리는 법 둘을 본 것만으로 적는다: "
               "그 조가 이 층에 온 적이 있는가, 그 문장을 다른 데서 본 적이 있는가. 누가 붙였는지는 적지 않는다.", "22:05"),
        row("EV-5-C4", "F5", "5층 서쪽 복도 벽에 붙은 보고", "탐사 06조",
            "현장 보고 · 탐사 06조\n"
            "위치: 4층 401호\n"
            "확인: 문 앞 신발은 보는 동안에는 돌지 않음. 눈을 떼면 돌아가 있음.\n"
            "사례 1. 한 짝인 채로 적재 → 대원 발목을 잡힘.\n"
            "사례 2. 신발 코가 문 쪽일 때 적재 → 이상 없음.",
            8, "괴이가 짠 것. 줄마다 4층 기록에서 통째로 왔다: 머리줄·확인·사례 2는 EV-4-N2, 위치·사례 1은 EV-4-N4. "
               "물에 잠긴 층에 신발 이야기가 붙어 있고 06조는 5층에 온 적이 없다. 틀린 글자가 하나도 없다. 해는 없다."),
    ],
    "EV-6-N6B": [
        row("EV-6-C1", "F6", "6층 서쪽 복도 벽에 붙은 메모", "탐사 09조", RIPPLES,
            9, "괴이가 베낀 것. 5층 09조 보고(EV-5-N2)와 한 글자도 다르지 않다. 6층에는 문 아래 물결이 없다: 베끼되 제자리를 "
               "모른다. 물에 비치지 않는다. 믿고 물결을 기다리면 그사이 물이 빨간 줄을 넘는다(EV-6-N7)."),
        row("EV-6-N7", "F6", "6층 동쪽 복도 벽에 붙은 메모", "탐사 12조",
            "작업 일지 · 탐사 12조 · 6층\n"
            "위치: 서쪽 복도\n\n"
            "21:40 · 5층에서 회수한 보고와 같은 종이가 이 벽에 붙어 있음. 조에서 붙이지 않음.\n"
            "21:44 · 그 종이대로 문 앞에서 물결이 멎기를 기다린 대원, 그사이 수위가 빨간 줄을 넘음.\n"
            "21:46 · 계단참으로 올려 보냄. 이상 없음.",
            9, "진짜. 물에 비치는 쪽. 아래층의 보고가 이 층 벽에 붙어 있다는 것과, 그대로 따르면 무엇을 잃는지(시간)를 "
               "본 것만으로 적는다. 쌍둥이가 아니다.", "21:40"),
        row("EV-6-C2", "F6", "6층 가운데 복도 남쪽 벽에 붙은 메모", "탐사 12조",
            "작업 일지 · 탐사 12조 · 6층\n"
            "위치: 가운데 복도\n\n"
            "20:12 · 수위가 벽의 빨간 줄을 넘음.\n"
            "20:14 · 계단참으로 올라간 대원, 다리 부상.\n"
            "20:18 · 복도에 남아 적재를 마친 대원, 이상 없음.",
            10, "괴이가 뒤집어 쓴 것. 옆에 진짜 장이 없다. 왼쪽 게시판 3번과 정반대이고 물에 비치지 않는다. "
                "믿고 복도에 남으면 빨간 줄 수칙(R6_LEAVE_AT_LINE)에 걸린다. 12조의 진짜 일지(EV-6-N1)에는 "
                "'20:12 · 친 줄보다 수위가 올라와 계단참에 다녀옴'이 있다.", "20:12"),
    ],
}

# the lines the made-up sheets took, and where from
SOURCES = {
    "EV-4-N2": ["현장 보고 · 탐사 06조", "확인: 문 앞 신발은 보는 동안에는 돌지 않음. 눈을 떼면 돌아가 있음.",
                "사례 2. 신발 코가 문 쪽일 때 적재 → 이상 없음."],
    "EV-4-N4": ["위치: 4층 401호", "사례 1. 한 짝인 채로 적재 → 대원 발목을 잡힘."],
}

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
    by_name = {r["Name"]: r for r in rows}
    if "EV-5-N10" in by_name:
        raise RuntimeError("already applied")
    for name, lines in SOURCES.items():
        have = by_name[name]["RawText"].split("\n")
        for line in lines:
            if line not in have:
                raise RuntimeError(name + " no longer has the line: " + line)
    if by_name["EV-5-N2"]["RawText"] != RIPPLES:
        raise RuntimeError("EV-5-N2 no longer reads as the copy of it does")

    out = []
    placed = 0
    for r in rows:
        out.append(dict(r))
        for new in NEW_ROWS.get(r["Name"], []):
            out.append(dict(new))
            placed += 1
    if placed != sum(len(v) for v in NEW_ROWS.values()):
        raise RuntimeError("a record to hang the new ones after is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for news in NEW_ROWS.values():
    for new in news:
        if after.get(new["Name"], {}).get("RawText") != new["RawText"]:
            raise RuntimeError(new["Name"] + " did not land; not saving")
unreal.log_warning("more records upstairs, rows: " + str(len(after)))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
