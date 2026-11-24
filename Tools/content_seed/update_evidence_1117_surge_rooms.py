# 2026-11-17: 10조's report on floor 5's swell (EV-5-N3) names the safe place by room number. "복도 끝" could be read as
# the ends of the bar, or as the end wall of a wing, where the water does reach: in front of 501 it catches whoever
# stands there, and the short corridor that turns in from there to 502 is out of its way.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NAME = "EV-5-N3"
OLD = "사례 2. 물이 모이는 것을 보고 복도 끝 막다른 곳으로 들어간 대원 → 이상 없음."
NEW = ("사례 2. 물이 모이는 것을 보고 501호 문 앞까지 가서 벽에 붙어 선 대원 → 물에 쓸려 넘어짐.\n"
       "사례 3. 501호 문 앞에서 옆으로 꺾어 502호 문 앞까지 들어간 대원 → 이상 없음.")
OLD_NOTE = "가운데 세 줄은 밀려오는 물 수칙(R5_NOT_DURING_SURGE): 솟은 물이 쏟아져 나올 때 복도에 서 있지 않는다. H자 네 끝의 막다른 곳만 안전하다."
NEW_NOTE = ("가운데 네 줄은 밀려오는 물 수칙(R5_NOT_DURING_SURGE): 솟은 물이 쏟아져 나올 때 복도에 서 있지 않는다. "
            "날개 맨 끝 벽 앞(501·505·506·509호 문 앞)은 맞고, 거기서 안으로 꺾인 짧은 복도(502·504·507·508호 앞) 넷만 안전하다. "
            "자리는 호수로 적는다: '복도 끝'은 가운데 복도의 끝으로도 읽힌다.")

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
    done = False
    for r in rows:
        r = dict(r)
        if r["Name"] == NAME:
            if OLD not in r["RawText"]:
                raise RuntimeError("already applied, or the report no longer reads as expected")
            r["RawText"] = r["RawText"].replace(OLD, NEW)
            r["DesignNote"] = r["DesignNote"].replace(OLD_NOTE, NEW_NOTE)
            done = True
        out.append(r)
    if not done:
        raise RuntimeError(NAME + " is missing")
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
if NEW not in after[NAME]["RawText"]:
    raise RuntimeError("the change did not land; not saving")
unreal.log_warning(NAME + " -> " + " / ".join(after[NAME]["RawText"].split("\n")[3:5]))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
