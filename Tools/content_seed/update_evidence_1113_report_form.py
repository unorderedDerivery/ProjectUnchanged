# 2026-11-13: every explorer note is rewritten as a company field report. They read like prose written to be read
# ("대원 2가 오지 않는다. ... 지금 올리고 온다."); the workers file reports, in the clipped form a company asks for:
# a header line, where, what was found, and numbered cases with what was done and what came of it.
# Kept exactly: who wrote each one and when, what each one says happened, the misspelt syllables (쟝, 보, 녜, 쥴),
# the first letters of 09조's lines (뜬상자건지지마) and of 12조's lines by time (비친쪽이진짜), which halves of torn
# pages join, and which of each twin on floor 6 has its results the wrong way round.
# Refuses to run twice. Run with the editor closed and check that SAVED=True is logged:
#   UnrealEditor-Cmd.exe <ProjectUnchanged.uproject> -run=pythonscript -script="<this file>" -unattended -nullrhi
# With --preview (plain python, no editor) it only writes Docs/기획/메모_보고서식_전후.html from the seed json.

import html
import io
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
SEED_JSON = os.path.join(HERE, "DT_UnchangedEvidence.json")
ASSET = "/Game/Unchanged/Data/DT_UnchangedEvidence"
MARK = "현장 보고 · 탐사 02조"


def twin(head, where, found, a, a_result, b, b_result):
    """Floor 6's notes come in pairs; the second of each pair has the two results exchanged."""
    lines = [head]
    if where:
        lines.append(where)
    lines.append(found)
    return ("\n".join(lines + ["사례 1. %s → %s" % (a, a_result), "사례 2. %s → %s" % (b, b_result)]),
            "\n".join(lines + ["사례 1. %s → %s" % (b, a_result), "사례 2. %s → %s" % (a, b_result)]))


N2, N2B = twin("현장 보고 · 탐사 12조 · 20:20", "위치: 6층 603호", "확인: 선반이 2개. 문 양옆에 한 쥴로 달려 있음.",
               "낮은 선반에 적재", "대원 팔 부상.", "높은 선반에 적재", "이상 없음.")
N3, N3B = twin("현장 보고 · 탐사 12조 · 20:45", "위치: 6층 가운데 복도", "확인: 605호가 2개소.",
               "문패가 문 옆 벽에 붙은 쪽에 적재", "대원 손목 부상.", "문패가 문 위 가운데에 붙은 쪽에 적재", "이상 없음.")
N4, N4B = twin("현장 보고 · 탐사 12조 · 19:10", "", "대상: 송장이 옆면에 붙은 상자 1개.",
               "선반에 적재", "대원 손 부상.", "1층 카운터에 반납", "이상 없음.")
N5, N5B = twin("현장 보고 · 탐사 12조 · 21:20", "위치: 6층 계단 앞", "확인: 계단실 문이 2개소.",
               "비상구 등이 바닥 가까이 달린 문으로 나감", "다시 복도에 서 있음. 꽃 1송이 시듦.", "비상구 등이 문 위에 달린 문으로 나감", "계단참 도착.")
N6, N6B = twin("현장 보고 · 탐사 12조 · 20:55", "위치: 6층 동쪽 복도", "확인: 물에 비친 모습이 두 걸음 앞에 서 있음.",
               "그때 선반에 적재", "대원 어깨 부상.", "비친 모습이 발밑으로 돌아온 뒤 적재", "이상 없음.")

NEW = {
    # ---- floor 2
    "EV-2-N1": "현장 보고 · 탐사 02조 · 21:14\n위치: 2층 204호\n확인: 2회 노크 시 내부에서 똑같이 2회 응답함.\n사례 1. 응답이 나는 중 적재(조장) → 이후 조장의 노크마다 2회가 더 들림.\n사례 2. 응답이 그친 뒤 적재 → 이상 없음.",
    "EV-2-N2": "현장 보고 · 탐사 01조\n위치: 2층 202호\n확인: 문 아래로 불빛이 샘. 해당 호실은 단전 상태임.\n사례 1. 불빛이 새는 동안 문에 접촉 → 대원 부상.\n사례 2. 불빛이 꺼질 때까지 대기 후 적재 → 이상 없음.",
    "EV-2-N3": "현장 보고 · 탐사 04조 · 19:02\n위치: 2층 208호\n확인: 이쪽이 노크하기 전에 내부에서 먼저 두드리는 경우가 있음.\n사례 1. 내부 소리에 맞춰 함께 노크 → 대원 손목 부상.\n사례 2. 소리가 멈춘 뒤 노크 → 이상 없음.",
    # ---- floor 3
    "EV-3-N1": "현장 보고 · 탐사 03조 · 18:40\n위치: 3층 게시판 옆\n확인: 부착해 둔 기록물이 찢겨 있음. 수칙 기록과 도시락 신청서가 구분 없이 훼손됨.\n비고: 찢긴 조각이 문 앞과 복도 끝에서 각각 발견됨.",
    "EV-3-T1": "현장 보고 · 탐사 03조 · 19:10\n지시: 불이 켜진 문 앞에는 화물 적재 금지.\n사유: 켜져 있는 동안은",
    "EV-3-T4": "내부에서 문을 주시하고 있음.\n꺼지면 즉시 적재하고 물러날 것.",
    "EV-3-T5": "현장 보고 · 탐사 03조 · 19:52\n경위: 대원 1명이 습관대로 문을 노크함.",
    "EV-3-T2": "결과: 문 열리지 않음. 응답 없음.\n노크한 손의 손목이 꺾인 채로 확인됨.",
    "EV-3-T3": "도시락 신청서\n4개\n김밥 2, 나머지는 차량 보관",
    "EV-3-T6": "교대 금지.\n잔류 인원 1명이 끝까지 감시할 것.\n― 02조",
    "EV-3-N2": "현장 보고 · 탐사 03조\n위치: 3층 301호\n확인: 현관 매트가 젖어 있음. 당일 강우 없음.\n사례 1. 젖은 매트를 밟고 적재 → 대원 발등 부상.\n사례 2. 매트 옆에 서서 적재 → 이상 없음.",
    "EV-3-N3": "현장 보고 · 탐사 05조 · 20:40\n위치: 3층 304호\n확인: 문 안쪽에서 종이 넘기는 소리가 남.\n사례 1. 소리가 나는 중 상자를 내밂 → 대원 손가락 부상.\n사례 2. 소리가 그친 뒤 적재 → 이상 없음.",
    "EV-3-N4": "현장 보고 · 탐사 05조 · 21:05\n위치: 3층 복도\n확인: 복도 조명이 예고 없이 꺼짐.\n사례 1. 꺼진 동안 이동 → 대원 부상.\n사례 2. 꺼진 동안 제자리 정지 → 이상 없음.\n비고: 막내 대원이 엘리베이터 쪽으로 달림. 불이 들어왔을 때 반대쪽 끝에 서 있었음.",
    "EV-3-N5": "현장 보고 · 탐사 05조\n위치: 3층 서쪽 복도\n계획: 불이 나갔을 때 한 쟝 촬영.\n첨부: 촬영 후 이 아래에 부착 예정.",
    # ---- floor 4
    "EV-4-N1": "현장 보고 · 탐사 06조 · 22:10\n위치: 4층 가운데 복도\n확인: 대피 안내도에 없는 문 1개소. 문패가 올 때마다 다름. 금일 410.\n사례 1. 문패를 들여다봄 → 대원 소매에 손가락 자국이 남음.\n사례 2. 앞을 지나가기만 함 → 이상 없음.",
    "EV-4-N2": "현장 보고 · 탐사 06조\n위치: 4층 403호\n확인: 문 앞 신발은 보는 동안에는 돌지 않음. 눈을 떼면 돌아가 있음.\n사례 1. 신발 코가 복도 쪽일 때 적재 → 대원 발등을 밟힘.\n사례 2. 신발 코가 문 쪽일 때 적재 → 이상 없음.\n비고: 4층에 신발을 신고 들어간 인원 없음.",
    "EV-4-N3": "현장 보고 · 탐사 08조 · 20:15\n위치: 4층 가운데 복도\n확인: 문패가 같은 문이 2개소. 안내도와 06조 보고를 대조한 뒤 구분함.\n비고: 게시판 수칙이 1개 항 모자람. 지운 자국 없음.",
    "EV-4-N4": "현장 보고 · 탐사 08조 · 19:40\n위치: 4층 401호\n확인: 문 앞 신발이 한 짝뿐임. 나머지 한 짝은 가운데 복도 바닥에서 발견.\n사례 1. 한 짝인 채로 적재 → 대원 발목을 잡힘.\n사례 2. 주운 한 짝을 401호 앞에 맞춰 놓은 뒤 적재 → 이상 없음.",
    "EV-4-N5": "현장 보고 · 탐사 10조 · 19:30\n대상: 송장에서 호수만 지워진 상자 1개.\n사례 1. 짐작한 호수에 적재 → 대원 손목 부상. 다음 날 같은 상자가 다시 나옴.\n사례 2. 들고 내려가 1층 카운터에 반납 → 이상 없음.",
    "EV-4-N6": "현장 보고 · 탐사 07조 · 21:05\n위치: 4층 동쪽 복도\n확인: 문패가 비어 있는 문 1개소.\n사례 1. 문패가 없다고 화물을 도로 들고 내려감 → 다음 날 같은 화물을 다시 받음.\n사례 2. 안내도에서 문을 세어 그 문에 적재 → 이상 없음.",
    "EV-4-T1": "현장 보고 · 탐사 07조 · 23:40\n위치: 계단\n확인: 발소리가 1명분 더 들림. 조원 걸음보다 한 박자 늦음.",
    "EV-4-T2": "사례: 뒤를 돌아본 대원 1명 → 계단참에 남음.\n비고: 지금도 그 자리에서 올려다보고 있음.",
    "EV-4-T4": "현장 보고 · 탐사 08조 · 20:40\n확인: 등이 1개 꺼질 때마다 남은 등이 일제히 깜빡임.\n사례: 그때 상자를 내려놓던 대원은",
    "EV-4-T5": "손을 떼지 못함. 깜빡임이 멎고서야 놓임.\n조치: 다음보터는 멎을 때까지 들고 대기함.",
    # ---- floor 5
    "EV-5-N1": "현장 보고 · 탐사 09조 · 21:30\n\n뜬눈으로 가운데 복도 감시.\n상자 1개가 수면에 떠 있음.\n자정이 지나도 제자리에서 돌기만 함.\n건너편 벽까지 녜 걸음.\n지켜보는 동안 수위 2회 상승.\n지금까지 송장 확인자 없음.\n마른 수건은 계단참에 비치.",
    "EV-5-N4": "현장 보고 · 탐사 09조 · 21:30\n\n뜬눈으로 가운데 복도 감시. 상자 1개가\n수면에 떠 있음. 자정이 지나도 제자리에서\n돌기만 함. 건너편 벽까지 녜 걸음.\n지켜보는 동안 수위 2회 상승. 지금까지\n송장 확인자 없음. 마른 수건은\n계단참에 비치.",
    "EV-5-N2": "현장 보고 · 탐사 09조\n위치: 5층 502호\n확인: 문 아래에서 물결이 번져 나옴.\n사례 1. 물결이 나오는 중 문턱에 적재 → 대원 발목을 잡힘.\n사례 2. 물결이 멎은 뒤 적재 → 이상 없음.",
    "EV-5-N3": "현장 보고 · 탐사 10조 · 20:50\n확인: 복도 끝에서 물이 한 줄로 솟아 이쪽으로 밀려옴.\n사례 1. 그때 문턱에 적재 → 상자가 쓸려 가 복도에 떠 있음.\n사례 2. 물이 문을 지나간 뒤 적재 → 이상 없음.\n비고 1. 09조는 무엇이든 처음을 중요하게 여김.\n비고 2. 보고마다 없는 글자가 하나씩 있음. 아래층에서 찍어 온 것에도 있었음.",
    "EV-5-N5": "작업 일지 · 탐사 11조 · 대원 번호순 기재\n\n대원 1 | 509호 | 문턱에 적재 | 복귀 확인 ○\n\n대원 2 | 505호 | 문턱에 상자가 먼저 놓여 있음. 그 옆에 적재 | 복귀 확인\n\n대원 3 | 505호 | 대원 2 미복귀. 먼저 놓인 상자 없음. 적재 | 복귀 확인 ○",
    "EV-5-N6": "현장 보고 · 탐사 09조\n위치: 5층 가운데 복도\n계획: 떠 있는 종이 1장을 건져 내용 확인.\n첨부: 확인 후 이 아래에 옮겨 적을 예정.",
    # ---- floor 6
    "EV-6-N1": "현장 보고 · 탐사 12조 · 시각별 기재\n\n이 층에는 게시판이 2개이며 내용이 서로 다름. (20:40)\n짜 맞춰 읽을 것. 순서는 기재 시각임. (21:03)\n비가 새듯 천장에서 물이 떨어짐. (20:05)\n진흙 묻은 손으로 오른쪽 게시판을 짚은 대원, 손 부상. (20:52)\n친 줄보다 수위가 올라와 계단참에 다녀옴. (20:12)\n쪽지를 붙일 마른 벽이 여기뿐임. (20:31)",
    "EV-6-N2": N2, "EV-6-N2B": N2B, "EV-6-N3": N3, "EV-6-N3B": N3B, "EV-6-N4": N4, "EV-6-N4B": N4B,
    "EV-6-N5": N5, "EV-6-N5B": N5B, "EV-6-N6": N6, "EV-6-N6B": N6B,
}
# left as they are: the lift's inspection sheet, the company's case sheet, the two photographs
KEPT = ("EV-4-T3", "EV-5-N7", "EV-5-N8")


def apply(rows):
    names = {r["Name"] for r in rows}
    missing = set(NEW) - names
    if missing:
        raise RuntimeError("missing rows: %s" % sorted(missing))
    out = []
    for r in rows:
        r = dict(r)
        if r["Name"] == "EV-2-N1" and r["RawText"].startswith(MARK):
            raise RuntimeError("already applied")
        if r["Name"] in NEW:
            r["RawText"] = NEW[r["Name"]]
        out.append(r)
    return out


def preview():
    rows = json.load(io.open(SEED_JSON, encoding="utf-8"))
    old = {r["Name"]: r for r in rows}
    if old["EV-2-N1"]["RawText"].startswith(MARK):
        print("seed already has the new texts; no before/after to draw")
        return
    out_path = os.path.join(os.path.dirname(os.path.dirname(HERE)), "Docs", "기획", "메모_보고서식_전후.html")

    def block(text):
        return "<br>".join(html.escape(line, quote=False) if line.strip() else "&nbsp;" for line in text.split("\n"))

    parts = ["""<!doctype html>
<html lang="ko"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>메모를 보고 서식으로</title><link rel="stylesheet" href="문서.css">
<style>.pair{display:grid;grid-template-columns:1fr 1fr;gap:12px;margin:8px 0 18px}@media (max-width:760px){.pair{grid-template-columns:1fr}}
.card{border:1px solid var(--line);border-radius:6px;background:var(--panel);padding:10px 14px;line-height:1.75;font-size:15px}
.card.new{border-left:4px solid var(--accent)}.who{font-size:13px;color:var(--dim);margin-top:14px}.who b{color:var(--ink)}</style></head>
<body><div class="wrap"><header><h1>메모를 회사 보고 서식으로</h1><p>ProjectUnchanged · 2026-11-13 · 메모 %d건 · 왼쪽이 지금까지, 오른쪽이 바꾼 글</p></header>
<p class="lede">앞 조의 메모가 읽으라고 쓴 글처럼 보였다. 전부 회사에 내는 현장 보고로 바꿨다. 첫 줄은 "현장 보고 · 조 · 시각", 그 아래는 위치, 확인한 것, 번호를 단 사례(한 일 → 결과), 비고다. 문장은 "~함", "~음"으로 끊는다. 누가 언제 썼는지, 무슨 일이 있었는지, 틀린 글자, 줄 첫 글자 퍼즐, 찢긴 종이의 짝, 6층 쌍둥이 메모의 뒤집힌 쪽은 그대로다.</p>
""" % len(NEW)]
    floors = [("F2", "2층"), ("F3", "3층"), ("F4", "4층"), ("F5", "5층"), ("F6", "6층")]
    for floor, title in floors:
        parts.append("<h2>%s</h2>\n" % title)
        for r in rows:
            if r["AppliesToFloor"] != floor or r["Name"] not in NEW:
                continue
            parts.append('<p class="who"><b>%s</b> · %s</p>\n<div class="pair"><div class="card">%s</div><div class="card new">%s</div></div>\n'
                         % (html.escape(r["Name"]), html.escape(r["FoundAt"]), block(r["RawText"]), block(NEW[r["Name"]])))
    parts.append("<h2>그대로 둔 것</h2><ul><li>4층 엘리베이터 점검표(EV-4-T3): 이미 서식이다.</li><li>5층 회사 사례집(EV-5-N7): 이미 회사 문서다.</li><li>5층 사진 두 장(EV-5-N8): 글이 없다.</li><li>게시판과 회사 안내, 관리실 대장: 메모가 아니다.</li></ul>\n</div></body></html>\n")
    with io.open(out_path, "w", encoding="utf-8", newline="\n") as f:
        f.write("".join(parts))
    print("wrote", out_path)


if "--preview" in sys.argv:
    preview()
else:
    import tempfile
    import unreal

    library = unreal.DataTableFunctionLibrary

    def export_rows(table):
        path = os.path.join(tempfile.gettempdir(), "dt_unchanged_evidence_export.json")
        if not library.export_data_table_to_json_file(table, path):
            raise RuntimeError("export failed")
        with open(path, encoding="utf-8") as f:
            rows = json.load(f)
        os.remove(path)
        return rows

    table = unreal.load_asset(ASSET)
    wanted = apply(export_rows(table))
    if not library.fill_data_table_from_json_string(table, json.dumps(wanted, ensure_ascii=False)):
        raise RuntimeError("fill failed")
    after = {r["Name"]: r for r in export_rows(table)}
    for name, text in NEW.items():
        if after.get(name, {}).get("RawText") != text:
            raise RuntimeError("the change did not land for %s; not saving" % name)
    saved = unreal.EditorAssetLibrary.save_loaded_asset(table, False)
    unreal.log_warning("SAVED=" + str(saved) + " rows=" + str(len(NEW)))
    if not saved:
        raise RuntimeError("save failed")

    with open(SEED_JSON, encoding="utf-8") as f:
        seed = json.load(f)
    with open(SEED_JSON, "w", encoding="utf-8", newline="\n") as f:
        json.dump(apply(seed), f, ensure_ascii=False, indent=2)
        f.write("\n")
