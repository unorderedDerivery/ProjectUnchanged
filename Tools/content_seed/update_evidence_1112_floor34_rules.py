# 2026-11-12: floors 3 and 4 after the design in Docs/기획/수칙과_퍼즐_풀이.html.
# Floor 3 gets one more note (no photos while the lights are out). Floor 4's board has its second line gone from the first
# visit, 06조's note says what the missing line was about, and four hidden rules get their records: a memo, a torn pair,
# and two more memos. One syllable per floor is misspelt on purpose (쟝, 보): the letters are collected much later.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")


def row(name, found_at, floor, medium, author, text, day, note, time="unknown"):
    return {
        "Name": name, "FoundAt": found_at, "AppliesToFloor": floor, "Medium": medium,
        "ClaimedAuthor": author, "ClaimedTime": time, "RawText": text, "RecoveryDay": day, "DesignNote": note,
    }


NEW_ROWS = [
    row("EV-3-N5", "3층 서쪽 복도 벽에 붙은 메모", "F3", "HandNote", "탐사 05조",
        "탐사 05조\n불이 나갔을 때 한 쟝 찍어 둔다.\n찍고 나서 이 아래에 붙인다.",
        4, "표시가 없는 쪽지. 아래에 붙인 사진이 없다: 정전 중에 찍은 사람은 돌아와 붙이지 못했다(R3_NO_PHOTO_IN_DARK). 읽고 나면 게임이 '붙은 사진이 없다'고 짚어 준다. '쟝'은 일부러 틀린 글자(고치면 '장')."),
    row("EV-4-N4", "4층 가운데 복도 남쪽 벽에 붙은 메모", "F4", "HandNote", "탐사 08조",
        "탐사 08조 / 19:40\n문 위의 등이 나간 405호에 상자를 둔 대원은 손등에 멍이 들었다.\n같은 날 등이 켜진 402호에 둔 상자는 그대로 놓였다.\n계단실에 다녀오니 405호 위의 등이 다시 켜져 있었다.",
        5, "탐사자 메모, 진짜. 문 위의 등이 꺼진 문에는 두지 않는다(R4_DOOR_LAMP_OUT). 계단실에 다녀오면 다시 켜진다는 것까지.", "19:40"),
    row("EV-4-T4", "4층 가운데 복도 바닥", "F4", "TornPage", "불명",
        "탐사 08조 / 20:40\n등이 하나 꺼질 때마다 남은 등이 다 같이 깜빡인다.\n그때 상자를 내려놓던 대원은",
        5, "찢긴 메모의 위쪽. 아래쪽은 EV-4-T5. 깜빡이는 동안에는 내려놓지 않는다(R4_NOT_WHILE_BLINKING)."),
    row("EV-4-T5", "4층 서쪽 복도 끝 바닥", "F4", "TornPage", "불명",
        "손을 떼지 못했다. 깜빡임이 멎고서야 놓였다.\n다음보터는 멎을 때까지 들고 서 있었다.",
        5, "찢긴 메모의 아래쪽. 위쪽은 EV-4-T4. '보'는 일부러 틀린 글자(고치면 '부')."),
    row("EV-4-N5", "4층 서쪽 복도 벽에 붙은 메모", "F4", "HandNote", "탐사 10조",
        "탐사 10조 / 19:30\n송장에서 호수만 지워진 상자가 하나 나왔다.\n짐작한 호수에 두고 온 대원은 손목을 다쳤다.\n다음 날 같은 상자가 또 나왔다. 들고 내려가 카운터에 되돌려 놓았다. 아무 일 없었다.",
        6, "탐사자 메모, 진짜. 6일차. 호수가 지워진 화물은 어느 문에도 두지 않고 1층 카운터에 되돌린다(R4_ERASED_LABEL).", "19:30"),
    row("EV-4-N6", "4층 동쪽 복도 벽에 붙은 메모", "F4", "HandNote", "탐사 07조",
        "탐사 07조 / 21:05\n동쪽 복도에 문패가 비어 있는 문이 있었다.\n문패가 없다고 그 화물을 도로 들고 내려간 대원은 다음 날 같은 화물을 또 받았다.\n안내도에서 문을 세어 그 문에 둔 상자는 그대로 놓였다.",
        5, "탐사자 메모, 진짜. 문패가 지워진 문(406호)은 안내도에서 자리를 찾아 둔다. 안내도에 없는 문과 짝: 이 층에서 믿을 것은 문패가 아니라 안내도.", "21:05"),
]

EDITS = {
    "EV-4-N1": (
        "그 앞을 지난 대원의 소매에 손가락 자국이 남았다.",
        "문패를 들여다보던 대원의 소매에 손가락 자국이 남았다.\n그 앞을 지나가기만 한 대원은 아무 일 없었다.",
    ),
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
    if {r["Name"] for r in rows} & {r["Name"] for r in NEW_ROWS}:
        raise RuntimeError("already applied")
    out = []
    hit = set()
    for r in rows:
        r = dict(r)
        if r["Name"] in EDITS:
            old, new = EDITS[r["Name"]]
            if old not in r["RawText"]:
                raise RuntimeError(r["Name"] + ": text to replace is missing")
            r["RawText"] = r["RawText"].replace(old, new)
            hit.add(r["Name"])
        out.append(r)
    if hit != set(EDITS):
        raise RuntimeError("a row to edit is missing")
    return out + NEW_ROWS


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for r in NEW_ROWS:
    if after.get(r["Name"], {}).get("RawText") != r["RawText"]:
        raise RuntimeError(r["Name"] + " did not land; not saving")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
