# 2026-11-23: two records reworded so that what they say is what the game does and what a careful reader needs that day.
# Nothing of play, rules or judging changes.
#   EV-2-N2 (202's light): "문에 접촉" -> "적재". Knocking at a lit door costs nothing; only setting cargo down does, and
#     the board says so. The report of a real team said otherwise, on the floor where reports are first trusted.
#   EV-4-T4 / EV-4-T5 (the lamps that blink): the tear is one line lower. The top half (day 5) now says what happened to
#     the one who was setting a box down; before, the result came only with the bottom half on day 6, while the lamps
#     blink at every door from day 5. The bottom half keeps the remedy, and its wrong letter ("다음보터는") untouched.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

# name: (old text, new text)
CHANGES = {
    "EV-2-N2": (
        "현장 보고 · 탐사 01조\n위치: 2층 202호\n확인: 문 아래로 불빛이 샘. 해당 호실은 단전 상태임.\n"
        "사례 1. 불빛이 새는 동안 문에 접촉 → 대원 부상.\n사례 2. 불빛이 꺼질 때까지 대기 후 적재 → 이상 없음.",
        "현장 보고 · 탐사 01조\n위치: 2층 202호\n확인: 문 아래로 불빛이 샘. 해당 호실은 단전 상태임.\n"
        "사례 1. 불빛이 새는 동안 적재 → 대원 부상.\n사례 2. 불빛이 꺼질 때까지 대기 후 적재 → 이상 없음."),
    "EV-4-T4": (
        "현장 보고 · 탐사 08조 · 20:40\n확인: 등이 1개 꺼질 때마다 남은 등이 일제히 깜빡임.\n사례: 그때 상자를 내려놓던 대원은",
        "현장 보고 · 탐사 08조 · 20:40\n확인: 등이 1개 꺼질 때마다 남은 등이 일제히 깜빡임.\n"
        "사례: 그때 상자를 내려놓던 대원은 손을 떼지 못함. 깜빡임이 멎고서야 놓임."),
    "EV-4-T5": (
        "손을 떼지 못함. 깜빡임이 멎고서야 놓임.\n조치: 다음보터는 멎을 때까지 들고 대기함.",
        "조치: 다음보터는 멎을 때까지 들고 대기함."),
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
    out, done = [], set()
    for r in rows:
        r = dict(r)
        if r["Name"] in CHANGES:
            old, new = CHANGES[r["Name"]]
            if r["RawText"] != old:
                raise RuntimeError("%s: already applied, or the record no longer reads as expected" % r["Name"])
            r["RawText"] = new
            done.add(r["Name"])
        out.append(r)
    if done != set(CHANGES):
        raise RuntimeError("missing: %s" % sorted(set(CHANGES) - done))
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for name, (old, new) in CHANGES.items():
    if after[name]["RawText"] != new:
        raise RuntimeError("the change did not land for %s; not saving" % name)
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=%s rows=%s" % (saved, sorted(CHANGES)))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
