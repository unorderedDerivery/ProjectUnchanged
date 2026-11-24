# 2026-11-20: floors 7 and 8, the company's list on the tablet and the note about yesterday (Docs/기획/7-8층_기획서.html).
#  - EV-78-L1: sent to the tablet the first time a board of floor 7 or 8 is photographed. Who handed in which report, and
#    who went up there. It says nothing of the teams that did not come back: what is not on it is the point.
#  - EV-8-M1: its, on floor 8 from day 13. The text here stands in; the building writes it on the morning of day 13 from
#    what the player did on day 12 (UUnchangedDeliverySubsystem::WriteYesterdayNote).
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NEW = [
    {"Name": "EV-78-L1", "FoundAt": "태블릿 · 회사가 보낸 목록", "AppliesToFloor": "F7", "Medium": "CompanyManual", "ClaimedAuthor": "회사",
     "ClaimedTime": "unknown", "RecoveryDay": 11,
     "RawText": "7·8층 보고 접수 목록 · 회사 보관용\n\n"
                "7층 이상 투입: 탐사 11조 2명 · 12조 3명 · 13조 3명 · 14조 1명\n\n"
                "07-1 13조 · 07-2 11조 · 07-3 (삭제됨) · 07-4 12조 · 07-5 12조\n"
                "07-6 13조 · 07-7 11조 · 07-8 13조 · 07-10 13조\n"
                "08-1 12조 · 08-2 13조 · 08-3 13조 · 08-5 11조 · 08-6 13조\n"
                "08-7 11조 · 08-8 11조",
     "DesignNote": "회사의 것, 진짜. 태블릿 안의 것은 그것이 쓰지 못한다. 벽의 기록의 접수 번호와 조가 이 목록과 다르면 그것의 것. 10조 아래는 투입 목록에 없다. 미복귀라는 말은 쓰지 않는다."},
    {"Name": "EV-8-M1", "FoundAt": "8층 다리 앞 벽", "AppliesToFloor": "F8", "Medium": "HandNote", "ClaimedAuthor": "탐사 08조",
     "ClaimedTime": "unknown", "RecoveryDay": 13,
     "RawText": "현장 보고 · 탐사 08조 · 12일차\n\n(13일차 아침에 어제 한 일로 쓰인다)",
     "DesignNote": "그것이 쓴 것. 어제(12일차) 플레이어가 한 일로 만든다. 앞 줄들은 사실이고 끝줄(비고)만 거짓이다. 08조는 7층 이상 투입 목록에 없다. 11조 기록(EV-8-N8)이 실마리."},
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
    clash = sorted({r["Name"] for r in rows} & {r["Name"] for r in NEW})
    if clash:
        raise RuntimeError("already applied: %s" % clash)
    template = next(r for r in rows if r["Name"] == "EV-6-N7")
    out = [dict(r) for r in rows]
    for new in NEW:
        r = dict(template)
        r.update(new)
        out.append(r)
    return out


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for new in NEW:
    for field, value in new.items():
        if after.get(new["Name"], {}).get(field) != value:
            raise RuntimeError("the change did not land for %s.%s; not saving" % (new["Name"], field))
unreal.log_warning("ADDED=%d" % len(NEW))
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
