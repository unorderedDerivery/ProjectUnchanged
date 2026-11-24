# 2026-11-18: floor 6's seventh rule is no longer the second stair door but the flower on a shelf
# (Docs/기획/6층_선반의_꽃_설계.html). 12조's two sheets by the stairs (EV-6-N5, EV-6-N5B) are rewritten for it; their form,
# their place and the day they turn up stay as they were. The real sheet shows in the water; the copied one does not, has
# the two outcomes changed over, and in doing so says that picking the flower up gains one: that is its bait.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

HEAD = "작업 일지 · 탐사 12조 · 6층\n위치: 계단 앞\n\n"
OLD_MARK = "계단실 문이 2개소"

NEW = {
    "EV-6-N5": {
        "RawText": HEAD
        + "21:20 · 604호 선반 위에 꽃 1송이.\n"
        + "21:22 · 꽃을 집은 대원, 지니고 있던 꽃 1송이 시듦. 집은 꽃은 손에 없음.\n"
        + "21:25 · 꽃을 두고 그 옆에 화물을 올린 대원, 배송 완료.",
        "DesignNote": "진짜. 물에 비치는 쪽. 10일차. 선반 위에 놓인 꽃은 집지 않고 화물은 그 옆에 올린다(R6_SHELF_FLOWER).",
    },
    "EV-6-N5B": {
        "RawText": HEAD
        + "21:20 · 604호 선반 위에 꽃 1송이.\n"
        + "21:22 · 꽃을 두고 그 옆에 화물을 올린 대원, 지니고 있던 꽃 1송이 시듦.\n"
        + "21:25 · 꽃을 집은 대원, 꽃 1송이를 더 지니고 복귀.",
        "DesignNote": "괴이가 낱말의 자리를 바꿔 베낀 것. 물에 비치지 않는다. 두 결과가 진짜와 뒤바뀌어 있어 '집으면 꽃이 는다'고 읽힌다: 그것이 미끼다.",
    },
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
    for r in rows:
        r = dict(r)
        if r["Name"] in NEW:
            if OLD_MARK not in r["RawText"]:
                raise RuntimeError("already applied, or %s no longer reads as expected" % r["Name"])
            r.update(NEW[r["Name"]])
            done.add(r["Name"])
        out.append(r)
    if done != set(NEW):
        raise RuntimeError("missing rows: %s" % sorted(set(NEW) - done))
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for name, change in NEW.items():
    if any(after.get(name, {}).get(field) != value for field, value in change.items()):
        raise RuntimeError("the change did not land for %s; not saving" % name)
    unreal.log_warning(name + " -> " + " / ".join(after[name]["RawText"].split("\n")[3:]))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
