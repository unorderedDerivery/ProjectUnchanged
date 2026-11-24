# 2026-11-18, later the same day: the flowers are the player character's own ("꽃과 관련된 건 주인공 특유의 능력"), so no
# other crew carries one. 12조's two sheets by the stairs (EV-6-N5, EV-6-N5B) no longer tell of a flower: what they found on
# 604's shelf was a copy of a thing they carried, a torch. What the player finds there is a copy of what the player carries.
# The outcomes are written as the other 12조 sheets write them ("손 부상", "이상 없음"). The copied sheet has them changed
# over and says the one who took it came back with two: that is its bait.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

HEAD = "작업 일지 · 탐사 12조 · 6층\n위치: 계단 앞\n\n"
OLD_MARK = "꽃 1송이"

NEW = {
    "EV-6-N5": {
        "RawText": HEAD
        + "21:20 · 604호 선반 위에 손전등 1개. 대원이 허리에 찬 것과 같은 것.\n"
        + "21:22 · 그것을 집은 대원, 손 부상. 집은 것은 손에 없음.\n"
        + "21:25 · 그것을 두고 옆에 적재한 대원, 이상 없음.",
        "DesignNote": "진짜. 물에 비치는 쪽. 10일차. 선반 위에 놓인, 내가 지닌 것과 같은 것은 집지 않고 화물은 그 옆에 올린다(R6_SHELF_FLOWER). 12조에게는 손전등이었고 플레이어에게는 꽃이다. 꽃은 주인공만 지닌 것이라 앞 조의 글에 꽃이 나오지 않는다.",
    },
    "EV-6-N5B": {
        "RawText": HEAD
        + "21:20 · 604호 선반 위에 손전등 1개. 대원이 허리에 찬 것과 같은 것.\n"
        + "21:22 · 그것을 두고 옆에 적재한 대원, 손 부상.\n"
        + "21:25 · 그것을 집은 대원, 손전등 2개를 지니고 복귀.",
        "DesignNote": "괴이가 낱말의 자리를 바꿔 베낀 것. 물에 비치지 않는다. 두 결과가 진짜와 뒤바뀌어 있어 '집으면 하나가 는다'고 읽힌다: 그것이 미끼다.",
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
