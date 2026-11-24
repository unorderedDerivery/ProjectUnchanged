# 2026-11-20: floor 8's two more tricks (Docs/기획/트릭_후보.html).
#  - EV-78-L2: the company's movement log, sent to the tablet with the list (EV-78-L1). 13조 대원 3's lines on floor 8
#    come every few minutes and stop after "다리 진입 · 소지 화물 0" (「로그」). 12조 대원 1 is on floor 7 the whole
#    while 19:12 to 19:31 (「식물」, for EV-8-C2).
#  - EV-8-C2: its, by the bridge: signed 12조 대원 1 at 19:20, with a real number and team, saying the bridge was crossed
#    empty-handed with no harm. He was on floor 7 then. Nailed, as its papers are.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")
NL = chr(10)

LOG = NL.join([
    "7·8층 통행 기록 (일부) · 회사 수신",
    "",
    "탐사 12조 · 대원 1",
    "19:12 · 7층 진입 (중앙 계단)",
    "19:18 · 7층 704호 앞",
    "19:24 · 7층 서쪽 긴 길",
    "19:31 · 8층 진입 (남서쪽 안쪽 계단)",
    "",
    "탐사 13조 · 대원 3",
    "20:02 · 8층 진입 (북서쪽 안쪽 계단)",
    "20:05 · 8층 801호 적재",
    "20:09 · 8층 803호 적재",
    "20:13 · 8층 806호 적재",
    "20:14 · 8층 다리 진입 · 소지 화물 0",
    "(이후 수신 없음)",
])
FAKE = NL.join([
    "현장 보고 · 탐사 12조 · 대원 1 · 19:20 · 접수 08-1",
    "",
    "다리를 빈손으로 건넘 → 이상 없음.",
    "화물을 든 채 건넌 대원 → 부상.",
])

NEW = [
    {"Name": "EV-78-L2", "FoundAt": "태블릿 · 회사가 보낸 통행 기록", "AppliesToFloor": "F8", "Medium": "CompanyManual", "ClaimedAuthor": "회사",
     "ClaimedTime": "unknown", "RecoveryDay": 11, "RawText": LOG,
     "DesignNote": "회사의 것, 진짜. 13조 대원 3의 줄은 몇 분마다 오다가 빈손으로 다리에 들어선 뒤 끊긴다(8층 게시판 2번의 무게). 12조 대원 1은 19:12~19:31에 7층에 있었다: 8층 다리 앞 EV-8-C2가 그것의 것이라는 근거."},
    {"Name": "EV-8-C2", "FoundAt": "8층 다리 앞 벽", "AppliesToFloor": "F8", "Medium": "HandNote", "ClaimedAuthor": "탐사 12조",
     "ClaimedTime": "19:20", "RecoveryDay": 11, "RawText": FAKE,
     "DesignNote": "그것이 쓴 것. 조도 접수 번호도 목록과 맞다. 그 시각 12조 대원 1은 7층에 있었다(EV-78-L2). 다리 수칙(8층 게시판 2번)의 반대. 못으로 박혀 있다."},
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
with open(SEED_JSON, "w", encoding="utf-8", newline=NL) as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write(NL)
