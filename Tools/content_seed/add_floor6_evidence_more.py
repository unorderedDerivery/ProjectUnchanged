# 2026-11-12: floor 6, the pairs of notes for the rules added after the first pass: the second stair door and the
# reflection that walks off.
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


REAL = "진짜. 물에 비치는 쪽."
COPY = "괴이가 낱말의 자리를 바꿔 베낀 것. 물에 비치지 않는다. 내용이 진짜와 정반대."

NEW_ROWS = [
    row("EV-6-N5", "6층 계단 앞 벽에 붙은 메모", "F6", "HandNote", "탐사 12조",
        "탐사 12조 / 21:20\n계단실 문이 둘이었다.\n비상구 등이 바닥 가까이 달린 문으로 나간 대원은 다시 복도에 서 있었다. 꽃이 한 송이 시들어 있었다.\n등이 문 위에 달린 문으로 나간 대원은 계단참에 닿았다.",
        10, REAL + " 10일차. 계단실 문이 둘이면 비상구 등이 문 위에 있는 쪽(R6_REAL_EXIT).", "21:20"),
    row("EV-6-N5B", "6층 계단 앞 벽에 붙은 메모 (둘째 장)", "F6", "HandNote", "탐사 12조",
        "탐사 12조 / 21:20\n계단실 문이 둘이었다.\n비상구 등이 문 위에 달린 문으로 나간 대원은 다시 복도에 서 있었다. 꽃이 한 송이 시들어 있었다.\n등이 바닥 가까이 달린 문으로 나간 대원은 계단참에 닿았다.",
        10, COPY, "21:20"),
    row("EV-6-N6", "6층 동쪽 복도 벽에 붙은 메모", "F6", "HandNote", "탐사 12조",
        "탐사 12조 / 20:55\n물에 비친 내가 두 걸음 앞에 서 있었다.\n그때 상자를 선반에 올린 대원은 어깨를 다쳤다.\n비친 것이 발밑으로 돌아온 뒤에 올린 상자는 그대로 놓였다.",
        9, REAL + " 물에 비친 내 모습이 발밑에 없는 동안에는 올리지 않는다(R6_REFLECTION_HOME).", "20:55"),
    row("EV-6-N6B", "6층 동쪽 복도 벽에 붙은 메모 (둘째 장)", "F6", "HandNote", "탐사 12조",
        "탐사 12조 / 20:55\n물에 비친 내가 두 걸음 앞에 서 있었다.\n비친 것이 발밑으로 돌아온 뒤에 상자를 올린 대원은 어깨를 다쳤다.\n그때 선반에 올린 상자는 그대로 놓였다.",
        9, COPY, "20:55"),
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
    if {r["Name"] for r in rows} & {r["Name"] for r in NEW_ROWS}:
        raise RuntimeError("already applied")
    return list(rows) + NEW_ROWS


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
