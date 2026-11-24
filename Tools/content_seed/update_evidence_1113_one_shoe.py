# 2026-11-13: floor 4's rule about the lamp over a door is gone (it was a time limit nobody was told about).
# In its place: a door with one shoe of a pair takes no cargo until the other shoe, lying on the bar, is set down beside it.
# 08조's note (EV-4-N4) told the lamp rule; it now tells this one, as what was done and what came of it.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NOTE = "EV-4-N4"
OLD_MARK = "문 위의 등이 나간 405호"
TEXT = (
    "탐사 08조 / 19:40\n"
    "401호 앞에 신발이 한 짝뿐이었다.\n"
    "그대로 상자를 둔 대원은 발목을 잡혔다.\n"
    "나머지 한 짝은 가운데 복도 바닥에 있었다.\n"
    "주워서 401호 앞에 맞춰 놓고 둔 상자는 그대로 놓였다."
)
DESIGN = ("탐사자 메모, 진짜. 한 짝만 남은 신발 수칙(R4_ONE_SHOE)을 알리는 유일한 기록. 5일차 401호, 6일차 402호가 한 짝이고 "
          "나머지는 가운데 복도 남쪽 벽 아래에 떨어져 있다. 2026-11-13에 문 위 등 수칙(숨은 시간제한)을 없애고 이 내용으로 바꿨다.")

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
    hit = False
    for r in rows:
        r = dict(r)
        if r["Name"] == NOTE:
            if OLD_MARK not in r["RawText"]:
                raise RuntimeError("already applied")
            r["RawText"] = TEXT
            r["DesignNote"] = DESIGN
            hit = True
        out.append(r)
    if not hit:
        raise RuntimeError(NOTE + " is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
if after.get(NOTE, {}).get("RawText") != TEXT:
    raise RuntimeError("the change did not land; not saving")
unreal.log_warning(NOTE + " -> " + TEXT.replace("\n", " / "))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
