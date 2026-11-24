# 2026-11-20: floor 8's door notes (Docs/기획/7-8층_기획서.html, 문의 쪽지). Its, on the doors that take cargo that day:
# one on day 11, two on day 12, three on day 13. Not rules: nothing happens for following them or not. The first three
# ask what anyone at home might; the last day's ask for the opposite of floor 8's own rules.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")

NOTES = [
    ("EV-8-D1", "804", 11, "부재중입니다.\n택배는 옆집 805호 앞에 놓아 주세요.", "생활 요청. 입주 세대가 없는 건물이다."),
    ("EV-8-D2", "803", 12, "아기가 자고 있어요.\n벨 누르지 말고 살살 두 번만 두드려 주세요.", "생활 요청. 803호는 이날 벨이 혼자 울리는 집이다."),
    ("EV-8-D3", "806", 12, "8층은 요즘 택배가 자꾸 없어져서요.\n아래층 706호 앞에 놓아 주세요. 제가 찾으러 갑니다.", "생활 요청. 다른 층의 문으로 꾄다."),
    ("EV-8-D4", "805", 13, "벨이 고장 나서 혼자 울려요.\n신경 쓰지 마시고 먼저 놓고 가세요.", "마지막 날. 8층 게시판 4번(벨이 울린 집은 맨 나중에)의 반대를 부탁한다."),
    ("EV-8-D5", "808", 13, "같은 분이 보내신 건 한 번에 주세요.\n나눠서 오시면 번거로워요.", "마지막 날. 8층 게시판 3번(보내는 이가 같은 화물은 이어서 두지 않는다)의 반대."),
    ("EV-8-D6", "809", 13, "다리가 약해요.\n건너오실 때 짐은 내려놓고 오세요.", "마지막 날. 8층 게시판 2번(다리는 화물을 든 채로만 건넌다)의 반대."),
]

NEW = [{"Name": n, "FoundAt": "8층 %s호 문에 붙은 쪽지" % room, "AppliesToFloor": "F8", "Medium": "HandNote", "ClaimedAuthor": "%s호" % room,
        "ClaimedTime": "unknown", "RecoveryDay": day, "RawText": text + "\n― %s호" % room,
        "DesignNote": "그것이 쓴 것. 수칙이 아니다. " + note} for n, room, day, text, note in NOTES]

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
