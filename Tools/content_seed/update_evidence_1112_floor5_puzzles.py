# 2026-11-12: floor 5 after the design in Docs/기획/수칙과_퍼즐_풀이.html.
# The wall board's third line is a copy of the stairwell notice and its closing line is gone; the water under it shows
# the office's own board. 09조's record hides "뜬상자건지지마" in the first letters of its lines, 10조's memo says where to
# look, and the other hidden rules get a sheet three workers wrote on, a note with nothing copied under it, the
# company's case sheet and two photos. The misspelt syllable of this floor is 녜 (네).
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi

import json
import os
import tempfile
import unreal

ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
SEED_JSON = os.path.join(os.path.dirname(os.path.abspath(__file__)), "DT_UnchangedEvidence.json")


def row(name, found_at, floor, medium, author, text, day, note, time="unknown"):
    return {
        "Name": name, "FoundAt": found_at, "AppliesToFloor": floor, "Medium": medium,
        "ClaimedAuthor": author, "ClaimedTime": time, "RawText": text, "RecoveryDay": day, "DesignNote": note,
    }


RULE1 = "1. 화물은 문 앞 문턱 위에 두십시오. 두드리지 않아도 됩니다."
RULE2 = "2. 문 아래에서 물결이 번져 나오는 동안에는 그 문에 화물을 두지 마십시오. 물결이 멎은 뒤에 두십시오."
STAIR_LINE = "※ 떨어진 물건은 주워서 주인에게 돌려주십시오."

RECORD_09 = [
    "뜬눈으로 가운데 복도를 지켰다.",
    "상자 하나가 물 위에 떠 있었다.",
    "자정이 지나도 그 자리에서 돌기만 했다.",
    "건너편 벽까지는 녜 걸음이다.",
    "지켜보는 동안 물은 두 번 높아졌다.",
    "지금까지 송장을 확인한 사람은 없다.",
    "마른 수건은 계단참에 걸어 두었다.",
]

NEW_ROWS = [
    row("EV-5-02", "5층 게시판 아래 수면에 비친 글", "F5", "PostedNotice", "관리실",
        "[5층 배송 수칙]\n" + RULE1 + "\n" + RULE2 + "\n3. 문턱이 물에 잠겨 있으면 그 문에 화물을 두지 마십시오. 화물이 물에 닿아서는 안 됩니다.\n\n수칙은 변경되지 않았습니다.",
        0, "관리실의 진짜 게시판. 벽에 걸린 것은 괴이가 손댄 것이고 물에 비친 쪽이 원래 글이다. 끝줄이 있는 쪽이 진짜. 가만히 서서 물이 잔잔해져야 읽힌다."),
    row("EV-L-07", "5층 계단참 벽", "None", "PostedNotice", "관리실",
        STAIR_LINE + "\n\n― 관리실",
        0, "아파트 게시물, 진짜. 계단에서는 해가 없는 말이다. 5층 괴이가 이 한 줄을 모양 그대로 게시판 셋째 줄에 베꼈다. ※로 시작하는 것이 출처를 알려 준다. 컵 자국은 아스트라 작업 후 얹는다."),
    row("EV-5-N4", "5층 서쪽 복도 벽에 붙은 메모", "F5", "HandNote", "탐사 09조",
        "탐사 09조 / 21:30\n\n뜬눈으로 가운데 복도를 지켰다. 상자 하나가\n물 위에 떠 있었다. 자정이 지나도 그 자리에서\n돌기만 했다. 건너편 벽까지는 녜 걸음이다.\n지켜보는 동안 물은 두 번 높아졌다. 지금까지\n송장을 확인한 사람은 없다. 마른 수건은\n계단참에 걸어 두었다.",
        8, "괴이가 베낀 사본. 글자는 같고 줄을 다르게 바꿔서 줄 첫 글자가 뜻이 없다. 베낄 줄은 알아도 세로로 읽을 줄은 모른다.", "21:30"),
    row("EV-5-N5", "5층 동쪽 복도 벽에 붙은 쪽지", "F5", "HandNote", "탐사 11조",
        "탐사 11조 · 대원 번호순으로 이어 적음\n\n대원 1. 509호 문턱에 올리고 온다. 돌아오면 내 줄에 동그라미를 친다. ○\n\n대원 2. 505호는 문턱에 상자가 먼저 놓여 있다. 그 옆에 올리고 온다. 돌아오면 동그라미를 친다.\n\n대원 3. 대원 2가 오지 않는다. 505호 문턱의 상자가 없어졌다. 지금 올리고 온다. 돌아오면 동그라미를 친다. ○",
        7, "이어 쓴 쪽지. 세 사람이 한 줄씩 쓰고 떠났고 돌아온 사람만 동그라미를 쳤다. 대원 2와 3은 같은 문에 갔고 다른 것은 문턱에 상자가 먼저 있었느냐뿐(R5_SILL_TAKEN)."),
    row("EV-5-N6", "5층 가운데 복도 남쪽 벽에 붙은 쪽지", "F5", "HandNote", "탐사 09조",
        "탐사 09조\n떠 있는 것을 한 장 건져 본다.\n읽고 나서 이 아래에 옮겨 적는다.",
        7, "표시가 없는 쪽지. 아래에 옮겨 적은 것이 없다(R5_NO_FLOATING_PAPER). 3층에서 한 번 쓴 방식."),
    row("EV-5-N7", "5층 가운데 복도 북쪽 벽에 붙은 기록", "F5", "HandNote", "회사",
        "5층 배송 기록 · 회사 보관용\n\n05-1 · 탐사 03조 · 송장 503 · 벽의 문패 503 · 물에 비친 문패 503 · 벽의 503에 둠 · 결과: 복귀\n05-2 · 탐사 05조 · 송장 506 · 벽의 문패 506 · 물에 비친 문패 508 · 벽의 506에 둠 · 결과: 미복귀\n05-3 · 탐사 07조 · 송장 506 · 벽의 문패 508 · 물에 비친 문패 506 · 물의 506에 둠 · 결과: 복귀\n05-4 · 탐사 08조 · 송장 507 · 벽의 문패 507 · 물에 비친 문패 505 · 벽의 507에 둠 · 결과: 미복귀\n05-5 · 탐사 11조 · 송장 502 · 벽의 문패 504 · 물에 비친 문패 502 · 물의 502에 둠 · 결과: 복귀",
        8, "사례집. 사례마다 다른 조가 한 번 한 일. 벽의 문패를 믿고 둔 조는 미복귀, 물에 비친 숫자를 보고 둔 조는 복귀(R5_MIRROR_PLATE). 05-4가 8일차 게임 상황과 같다(벽 507, 물 505)."),
    row("EV-5-N8", "5층 북서쪽 복도 502호 옆 벽에 붙은 사진 두 장", "F5", "HandNote", "불명",
        "[사진 1]\n문턱을 위에서 찍었다. 윗면에 노란 선이 있다. 문턱 위에 상자가 놓여 있다.\n사진 귀퉁이에 볼펜으로 ○\n\n[사진 2]\n같은 각도로 찍은 다른 문턱. 조금 더 높고 물 밖에 나와 있다. 윗면에 선이 없다. 상자는 없다.\n사진 귀퉁이에 표시가 없다.",
        8, "사진 두 장. 동그라미가 있는 쪽이 참이고 복도에서 그것과 같은 문턱(선이 있는 쪽)을 찾는다(R5_MARKED_SILL). 지금은 글로 적었고, 게임 화면을 찍은 사진으로 바꿀 예정."),
]

# name -> fields to overwrite
EDITS = {
    "EV-5-01": {
        "RawText": "[5층 배송 수칙]\n" + RULE1 + "\n" + RULE2 + "\n" + STAIR_LINE,
        "DesignNote": "벽에 걸린 게시판. 1번과 2번은 관리실의 것 그대로다. 셋째 줄은 괴이가 계단실 안내문(EV-L-07)의 한 줄을 모양 그대로 옮긴 것이고, 끝줄 '수칙은 변경되지 않았습니다.'가 없다. 진짜는 물에 비친 쪽(EV-5-02). 셋째 줄대로 떠 있는 상자를 주우면 피해.",
    },
    "EV-5-N1": {
        "RawText": "탐사 09조 / 21:30\n\n" + "\n".join(RECORD_09),
        "DesignNote": "줄 첫 글자를 위에서 아래로: 뜬상자건지지마(R5_NO_FLOATING_BOX). 벽의 게시판 셋째 줄과 정반대. 겉으로는 결과를 적지 않는다. '녜'는 일부러 틀린 글자(고치면 '네'). 힌트는 EV-5-N3.",
    },
    "EV-5-N2": {
        "RawText": "탐사 09조\n502호 문 아래에서 물결이 나올 때 상자를 올린 대원은 발목을 잡혔다.\n물결이 멎은 뒤에 올린 상자는 그대로 있었다.",
        "DesignNote": "탐사자 메모, 진짜. 물결 수칙만. 문턱 수칙은 물에 비친 게시판에서만 알 수 있게 뺐다.",
    },
    "EV-5-N3": {
        "RawText": "탐사 10조 / 20:50\n09조는 무엇이든 처음을 중요하게 여겼다.\n복도 끝에서 물이 한 줄로 솟아 이쪽으로 밀려왔다.\n그때 문턱에 올린 상자는 쓸려 가 복도에 떠 있다.\n물이 문을 지나간 뒤에 올린 상자는 그대로 있었다.\n기록마다 없는 글자가 하나씩 있다. 아래층에서 찍어 온 것에도 있었다.",
        "ClaimedTime": "20:50",
        "RecoveryDay": 7,
        "DesignNote": "탐사자 메모, 진짜. 첫 줄은 09조 기록(EV-5-N1)을 읽는 법. 가운데 세 줄은 밀려오는 물 수칙(R5_NOT_DURING_SURGE). 마지막 줄은 틀린 글자 모으기를 읽는 법.",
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
    if {r["Name"] for r in rows} & {r["Name"] for r in NEW_ROWS}:
        raise RuntimeError("already applied")
    out = []
    hit = set()
    for r in rows:
        r = dict(r)
        if r["Name"] in EDITS:
            r.update(EDITS[r["Name"]])
            hit.add(r["Name"])
        out.append(r)
    if hit != set(EDITS):
        raise RuntimeError("a row to edit is missing")
    return out + NEW_ROWS


table = unreal.load_asset(ASSET)
wanted = apply(export_rows(table))
if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
    raise RuntimeError("fill failed")
after = {r["Name"]: r for r in export_rows(table)}
for r in NEW_ROWS:
    if after.get(r["Name"], {}).get("RawText") != r["RawText"]:
        raise RuntimeError(r["Name"] + " did not land; not saving")
for name, fields in EDITS.items():
    if after.get(name, {}).get("RawText") != fields["RawText"]:
        raise RuntimeError(name + " edit did not land; not saving")
saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
unreal.log_warning("SAVED=" + str(saved))
if not saved:
    raise RuntimeError("save failed")

with open(SEED_JSON, encoding="utf-8") as f:
    seed = json.load(f)
with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
    json.dump(apply(seed), f, ensure_ascii=False, indent=2)
    f.write("\n")
