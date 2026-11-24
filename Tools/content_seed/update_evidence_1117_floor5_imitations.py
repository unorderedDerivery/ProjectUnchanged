# 2026-11-17: floor 5's thing imitates, and until now nothing on the floor looked like an imitation. Three records it
# hung itself, in the shape of our reports (Docs/기획/5층_흉내_낸_기록_설계.html). It moves whole lines and does not know
# which belong together:
#   EV-5-C1  a dozen sheets with the first line of 09조's report and nothing else (one record, twelve sheets on the wall)
#   EV-5-C2  a report made of floor 3's lines, the lunch order among them
#   EV-5-C3  the first line of the company's case sheet five times: read quickly, "the wall plate is always right"
# The copy of 09조's record with its lines broken elsewhere (EV-5-N4) goes: re-breaking lines is not what a copier of
# shapes does, and it read as if the hidden message had been found and spoilt. 09조's slip (EV-5-N9) warns of the new
# sheets a day ahead instead.
# Every line of C2 and C3 is taken letter for letter from another record; change those records and these must follow.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

GONE = "EV-5-N4"
SLIP = "EV-5-N9"
OLD_LINE = "확인: 같은 기록이 한 장 더 붙어 있음. 조에서 붙인 것은 한 장임."
NEW_LINE = "확인: 조에서 붙이지 않은 종이가 벽에 늘어 있음. 서식은 조의 것과 같음."
OLD_SLIP_NOTE = "사본(EV-5-N4)은 8일차에 나타나므로 경고가 하루 앞선다."
NEW_SLIP_NOTE = "괴이가 붙인 종이(EV-5-C1~C3)를 알리는 줄. 7일차 것은 같은 날 보이고, 속이는 한 장(C3)은 8일차라 경고가 하루 앞선다."

CASE_LINE = "05-1 · 탐사 03조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀"


def row(name, found_at, medium, author, text, day, note, time="unknown"):
    return {
        "Name": name, "FoundAt": found_at, "AppliesToFloor": "F5", "Medium": medium,
        "ClaimedAuthor": author, "ClaimedTime": time, "RawText": text, "RecoveryDay": day, "DesignNote": note,
    }


NEW_ROWS = [
    row("EV-5-C1", "5층 서쪽 복도 벽에 줄지어 붙은 종이", "HandNote", "탐사 09조",
        "현장 보고 · 탐사 09조 · 21:30",
        7, "괴이가 붙인 것. 09조 보고(EV-5-N1)의 첫 줄만 옮겼다. 벽에 열두 장이 붙어 있고 전부 이 한 줄이다. 해는 없다. "
           "종이를 붙인다는 것까지만 알고 그다음을 모른다는 것을 보여 준다.", "21:30"),
    row("EV-5-C2", "5층 가운데 복도 남쪽 벽에 붙은 보고", "HandNote", "탐사 03조",
        "현장 보고 · 탐사 03조 · 19:10\n"
        "위치: 3층 301호\n"
        "확인: 문 안쪽에서 종이 넘기는 소리가 남.\n"
        "사례 1. 꺼진 동안 이동 → 대원 부상.\n"
        "사례 2. 불빛이 꺼진 직후 적재하고 물러남 → 이상 없음.\n"
        "김밥 2개, 나머지 2개는 차량에 보관",
        7, "괴이가 짠 것. 줄마다 3층 기록에서 통째로 왔다: 머리줄 EV-3-T1, 위치 EV-3-N2, 확인 EV-3-N3, 사례 1 EV-3-N4, "
           "사례 2 EV-3-T4, 끝줄 EV-3-T3(도시락 신청서). 5층에 붙어 있는데 3층 이야기이고 03조는 5층에 온 적이 없다. "
           "틀린 글자가 하나도 없다. 해는 없다.", "19:10"),
    row("EV-5-C3", "5층 가운데 복도 북쪽 벽, 배송 기록 옆에 붙은 종이", "HandNote", "회사",
        "5층 배송 기록 · 회사 보관용\n\n" + "\n".join([CASE_LINE] * 5),
        8, "괴이가 짠 것. 회사 사례집(EV-5-N7)의 첫 줄만 다섯 번 옮겼다. 훑어보면 '벽의 문패대로 두면 전부 복귀'로 읽혀 "
           "8일차의 진짜 위험(505·507호, R5_MIRROR_PLATE)과 반대쪽으로 민다. 번호도 조도 호수도 전부 같은 한 줄이다: "
           "사례집은 여러 조가 한 번씩 한 일이라 같은 조가 다섯 번 나올 수 없다."),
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
    names = [r["Name"] for r in rows]
    if any(n["Name"] in names for n in NEW_ROWS):
        raise RuntimeError("already applied")
    by_name = {r["Name"]: r for r in rows}
    # the lines are only an imitation if they are still somewhere else, letter for letter
    sources = {
        "EV-3-T1": "현장 보고 · 탐사 03조 · 19:10", "EV-3-N2": "위치: 3층 301호",
        "EV-3-N3": "확인: 문 안쪽에서 종이 넘기는 소리가 남.","EV-3-N4": "사례 1. 꺼진 동안 이동 → 대원 부상.",
        "EV-3-T4": "사례 2. 불빛이 꺼진 직후 적재하고 물러남 → 이상 없음.", "EV-3-T3": "김밥 2개, 나머지 2개는 차량에 보관",
        "EV-5-N7": CASE_LINE, "EV-5-N1": "현장 보고 · 탐사 09조 · 21:30",
    }
    for name, line in sources.items():
        if name not in by_name or line not in by_name[name]["RawText"].split("\n"):
            raise RuntimeError(name + " no longer has the line: " + line)

    out = []
    done = False
    for r in rows:
        if r["Name"] == GONE:
            continue
        r = dict(r)
        if r["Name"] == SLIP:
            if OLD_LINE not in r["RawText"]:
                raise RuntimeError(SLIP + " no longer reads as expected")
            r["RawText"] = r["RawText"].replace(OLD_LINE, NEW_LINE)
            r["DesignNote"] = r["DesignNote"].replace(OLD_SLIP_NOTE, NEW_SLIP_NOTE)
            out.append(r)
            out.extend(dict(n) for n in NEW_ROWS)
            done = True
            continue
        out.append(r)
    if not done:
        raise RuntimeError(SLIP + " is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for r in NEW_ROWS:
    if after.get(r["Name"], {}).get("RawText") != r["RawText"]:
        raise RuntimeError(r["Name"] + " did not land; not saving")
if GONE in after or NEW_LINE not in after[SLIP]["RawText"]:
    raise RuntimeError("the old copy is still there, or the slip did not change; not saving")
unreal.log_warning("floor 5 imitations in, rows: " + str(len(after)))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
