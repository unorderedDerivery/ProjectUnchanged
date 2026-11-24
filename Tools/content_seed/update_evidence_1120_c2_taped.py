# 2026-11-20: EV-8-C2 (12조 대원 1 by the bridge) is taped up like a real record, not nailed. Only its DesignNote changes.
# Run with the editor closed:  UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
OLD = "못으로 박혀 있다."
NEW = "못이 아니라 진짜 기록처럼 테이프로 붙어 있다. 겉으로는 티가 나지 않고, 통행 기록의 시각만이 단서다."
library = unreal.DataTableFunctionLibrary


def apply(rows):
    out = []
    for r in rows:
        r = dict(r)
        if r["Name"] == "EV-8-C2":
            if OLD not in r["DesignNote"]:
                raise RuntimeError("already applied, or EV-8-C2 no longer reads as expected")
            r["DesignNote"] = r["DesignNote"].replace(OLD, NEW)
        out.append(r)
    return out


path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
table = unreal.load_asset(ASSET)
library.export_data_table_to_json_file(table, path)
with open(path, encoding="utf-8") as f:
    rows = json.load(f)
if not library.fill_data_table_from_json_string(table, json.dumps(apply(rows), ensure_ascii=False)):
    raise RuntimeError("fill failed")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline=NL) as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write(NL)
