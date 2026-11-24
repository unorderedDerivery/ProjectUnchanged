# 2026-11-21: floor 9 has no stairs, so 12조's report (EV-9-N2) is no longer about the stair door. Rule 13 is now "the
# corridor is not walked with the camera up", and the report says that, still carrying the true ending's misspelt
# letter (내리거 → 고). The notes of floor 9's rows say [회사], not [본사]: the heading was dropped the same day.
# Run with the editor closed:  UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)
OLD = "비상계단 문을 열어 두고"
N2 = {
    "FoundAt": "9층 복도 벽",
    "RawText": NL.join(["현장 보고 · 탐사 12조 · 접수 09-2", "", "카메라를 든 채 복도를 걸음 → 부상.", "카메라를 내리거 감 → 이상 없음."]),
    "DesignNote": "진짜. 9층 수칙 13(카메라를 든 채 복도를 걷지 않는다). [회사]의 힌트와 같은 말을 한다. 틀린 글자: 내리거 → 고 (진엔딩 여덟 자의 일곱째).",
}
library = unreal.DataTableFunctionLibrary


def apply(rows):
    out = []
    for r in rows:
        r = dict(r)
        if r["Name"] == "EV-9-N2":
            if OLD not in r["RawText"]:
                raise RuntimeError("already applied, or EV-9-N2 no longer reads as expected")
            r.update(N2)
        if r["Name"].startswith("EV-9-"):
            r["DesignNote"] = r["DesignNote"].replace("[본사]", "[회사]")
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
