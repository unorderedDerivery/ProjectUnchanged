# 2026-11-13: floor 3's torn report had "지시: ... 금지 / 사유: 켜져 있는 동안은". A field team gives no orders and
# knows no reasons; read aloud it sounded like something the building wrote. The torn halves are cases like every other
# report now: what was done, an arrow, and the result on the other half of the tear.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NEW = {
    # upper and lower half of the report about the doors with light under them
    "EV-3-T1": "현장 보고 · 탐사 03조 · 19:10\n위치: 3층 303호\n확인: 문 아래 불빛이 켜졌다 꺼졌다 함.\n사례 1. 불빛이 켜진 동안 문 앞에 적재 →",
    "EV-3-T4": "대원 손목 부상.\n사례 2. 불빛이 꺼진 직후 적재하고 물러남 → 이상 없음.",
    # upper and lower half of the report about the knock
    "EV-3-T5": "현장 보고 · 탐사 03조 · 19:52\n확인: 대원 1명이 습관대로 문을 노크함.\n사례 1. 노크 직후 →",
    "EV-3-T2": "문 열리지 않음. 응답 없음.\n노크한 손의 손목이 꺾인 채로 확인됨.",
    # a lower half from another team's report: it reads on from either upper half, and is neither's
    "EV-3-T6": "교대 없이 대원 1명이 끝까지 남아 감시함.\n― 탐사 02조",
}
OLD_MARK = "지시: 불이 켜진 문 앞에는"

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
    if OLD_MARK not in by_name.get("EV-3-T1", {}).get("RawText", ""):
        raise RuntimeError("already applied")
    out = []
    for r in rows:
        r = dict(r)
        if r["Name"] in NEW:
            r["RawText"] = NEW[r["Name"]]
        out.append(r)
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for name, text in NEW.items():
    if after.get(name, {}).get("RawText") != text:
        raise RuntimeError("the change did not land for %s; not saving" % name)
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
