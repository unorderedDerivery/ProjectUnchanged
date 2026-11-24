# 2026-11-21: the ledger in the office (EV-L-02) names who the deliveries are assigned to, from the first day: one line,
# "탐사 14조". Day 15's ending shows that line struck out (and one more beside it); see Docs/기획/9층_대화와_엔딩_설계.html.
# Run with the editor closed:  UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
ADD = NL + NL + "배송 담당" + NL + "탐사 14조"
library = unreal.DataTableFunctionLibrary


def apply(rows):
    out = []
    for r in rows:
        r = dict(r)
        if r["Name"] == "EV-L-02":
            if "배송 담당" in r["RawText"]:
                raise RuntimeError("already applied")
            r["RawText"] = r["RawText"] + ADD
            r["DesignNote"] = r["DesignNote"] + " 맨 아래 '배송 담당 · 탐사 14조'는 엔딩에서 지워지는 줄이다(15일차 열림 버튼, 진엔딩)."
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
