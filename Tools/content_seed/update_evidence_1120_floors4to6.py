# 2026-11-20 (Docs/기획/3-6층_설계서.html, 6층 "고친 판" and 남은 물음):
#  - EV-6-N4 / N4B: the pair by the plan is 10조's, not 12조's. Its box is the copy whose waybill has the room number in the
#    sender's box, read off the screen (no look at the box's sides). The one who carried it did not come back: the team's
#    own hand writes "돌아오지 않음", never the company's "미복귀", and only as far as "carried it to".
#  - EV-5-N5: 11조's three lines get their times, so the wait for the box on 505's sill is seen without being told, and
#    "미복귀" becomes "돌아오지 않음".
#  - EV-4-N4: no room number. The one shoe is at 401 on day 5 and at 402 on day 6; with a number the note read wrong on day 6.
#  - EV-6-N9 (new): 13조's short report at floor 6's stairs: how many of them went up, to be read against floor 7.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

N4_HEAD = "현장 보고 · 탐사 10조 · 6층\n위치: 엘리베이터 앞\n\n19:10 · 송장의 보내는 이 칸에 호수가 적힌 상자 1개가 섞여 있음.\n"

CHANGE = {
    "EV-6-N4": {
        "_was": "송장이 옆면에 붙은 상자",
        "ClaimedAuthor": "탐사 10조",
        "RawText": N4_HEAD
        + "19:30 · 그 상자를 들고 609호로 간 대원, 돌아오지 않음.\n"
        + "19:55 · 다음 상자를 1층 카운터에 반납한 대원, 이상 없음.",
        "DesignNote": "진짜. 물에 비치는 쪽. 10조가 남겼다. 송장의 칸이 뒤바뀐 화물(보내는 이 칸에 호수)은 두지 않고 카운터에 되돌린다(R4_ERASED_LABEL을 다시 씀). 떠난 대원이 한 일은 들고 간 데까지만 적는다. 대원 한 명은 남은 대원이 '돌아오지 않음'으로 적고, '미복귀'는 회사의 말이라 쓰지 않는다.",
    },
    "EV-6-N4B": {
        "_was": "송장이 옆면에 붙은 상자",
        "ClaimedAuthor": "탐사 10조",
        "RawText": N4_HEAD
        + "19:30 · 그 상자를 들고 1층 카운터로 간 대원, 돌아오지 않음.\n"
        + "19:55 · 다음 상자를 선반에 올린 대원, 이상 없음.",
        "DesignNote": "괴이가 낱말의 자리를 바꿔 베낀 것. 물에 비치지 않는다. 내용이 진짜와 정반대.",
    },
    "EV-5-N5": {
        "_was": "1. 대원 1 · 509호 받침에 적재",
        "RawText": "작업 일지 · 탐사 11조 · 5층\n\n"
        + "1. 19:01 · 대원 1 · 509호 받침에 적재 · 결과: 복귀\n"
        + "   복귀 보고 (19:02): 505호 받침에 상자 1개가 먼저 놓여 있음.\n"
        + "2. 19:02 · 대원 2 · 505호로 출발 · 결과: 돌아오지 않음\n"
        + "3. 19:04 · 대원 3 · 505호 받침에 적재 · 결과: 복귀\n"
        + "   복귀 보고: 받침에 먼저 놓여 있던 상자는 없었음.",
    },
    "EV-4-N4": {
        "_was": "위치: 4층 401호",
        "RawText": "현장 보고 · 탐사 08조 · 19:40\n위치: 4층\n"
        + "확인: 문 앞 신발이 한 짝뿐인 집이 있음. 나머지 한 짝은 가운데 복도 바닥에서 발견.\n"
        + "사례 1. 한 짝인 채로 적재 → 대원 발목 부상.\n"
        + "사례 2. 주운 한 짝을 그 문 앞에 맞춰 놓은 뒤 적재 → 이상 없음.",
    },
}

NEW_ROW = {
    "Name": "EV-6-N9",
    "FoundAt": "6층 계단 앞 벽에 붙은 메모",
    "AppliesToFloor": "F6",
    "Medium": "HandNote",
    "ClaimedAuthor": "탐사 13조",
    "ClaimedTime": "22:10",
    "RawText": "현장 보고 · 탐사 13조 · 6층\n위치: 계단 앞\n확인: 대원 3명, 6층 배송 마침. 계단으로 위층 이동.",
    "RecoveryDay": 9,
    "DesignNote": "진짜. 물에 비치는 쪽. 쌍둥이가 아니고 수칙도 알리지 않는다. 13조가 6층을 지나 위로 올라갔다는 것과 머릿수(3명)를 적는다. 7층 13조의 글 '넷이 올라와 넷이 내려간다'와 견줄 아래층의 수다.",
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
    out = []
    done = set()
    template = None
    for r in rows:
        r = dict(r)
        if r["Name"] == NEW_ROW["Name"]:
            raise RuntimeError("already applied: %s exists" % NEW_ROW["Name"])
        if r["Name"] in CHANGE:
            change = dict(CHANGE[r["Name"]])
            was = change.pop("_was")
            if was not in r["RawText"]:
                raise RuntimeError("already applied, or %s no longer reads as expected" % r["Name"])
            r.update(change)
            done.add(r["Name"])
        if r["Name"] == "EV-6-N7":
            template = r
        out.append(r)
    if done != set(CHANGE):
        raise RuntimeError("missing rows: %s" % sorted(set(CHANGE) - done))
    if template is None:
        raise RuntimeError("EV-6-N7 not found to copy the row layout from")
    row = dict(template)
    row.update(NEW_ROW)
    out.append(row)
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for name, change in list(CHANGE.items()) + [(NEW_ROW["Name"], NEW_ROW)]:
    for field, value in change.items():
        if field.startswith("_"):
            continue
        if after.get(name, {}).get(field) != value:
            raise RuntimeError("the change did not land for %s.%s; not saving" % (name, field))
    unreal.log_warning(name + " -> " + after[name]["RawText"].replace("\n", " / "))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
