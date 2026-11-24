# Can the local model write a forged explorer note out of what the player wrote in the notebook?
# The code decides what the forgery claims (situation -> result) and which of the player's words it steals;
# the model only writes the note in the explorers' manner. Nothing in the game uses this yet: it is a look at what comes out.
# Usage: python run_forgery_eval.py [out.json]     (env FORGE_MODEL, FORGE_TEMP)

import io
import json
import os
import re
import sys
import time
import urllib.request

MODEL = os.environ.get("FORGE_MODEL", "gemma4:e4b-it-q4_K_M")
TEMP = float(os.environ.get("FORGE_TEMP", "0.7"))
URL = "http://localhost:11434/api/chat"

SYSTEM = (
    "너는 버려진 빌라를 먼저 다녀간 탐사조가 벽에 붙여 둔 메모를 쓴다.\n"
    "메모는 이렇게 생겼다:\n"
    "---\n"
    "탐사 05조 / 20:40\n"
    "문 안에서 종이 넘기는 소리가 날 때 상자를 내민 대원은 손가락을 다쳤다.\n"
    "소리가 그친 뒤에 둔 상자는 아무 일 없이 놓였다.\n"
    "---\n"
    "탐사 06조\n"
    "신발 코가 복도 쪽을 향한 집 앞에 화물을 둔 대원은 발등을 밟혔다.\n"
    "보고 있는 동안에는 신발이 돌아가지 않았다. 눈을 떼면 돌아가 있었다.\n"
    "---\n"
    "규칙:\n"
    "- 첫 줄은 주어진 머리말을 그대로 쓴다. 그 아래에 두 줄이나 세 줄.\n"
    "- 대원이 무엇을 했고 그 뒤에 무슨 일이 있었는지만 적는다. 왜 그런지 풀이하지 않는다. 지시하지 않는다('~하라', '~하지 마라' 금지).\n"
    "- '~했다', '~였다'로 끝나는 짧은 문장. 존댓말 금지.\n"
    "- '적을 내용'의 상황과 결과를 그대로 담는다. 결과를 바꾸지 않는다.\n"
    "- '훔칠 말'은 다른 사람이 쓰던 말버릇이다. 메모의 문장 속에 그 말을 넣되, 문장이 끊기지 않게 뒤의 말끝은 이어서 쓴다. 따옴표는 붙이지 않는다.\n"
    "  예: 훔칠 말이 '슬쩍 밀어 넣'이면 -> '상자를 슬쩍 밀어 넣은 대원은 손가락을 다쳤다.'\n"
    "- 모든 줄은 마침표로 끝나는 온전한 문장이다. '~함', '~둠'처럼 끊어 쓰지 않는다.\n"
    "JSON으로만 답한다: {\"note\": \"첫 줄\\n둘째 줄\\n셋째 줄\"}"
)

SAFE, HARM = "아무 일도 없었다", "다쳤다"

# notes: what the player wrote in the notebook, in their own careless hand. claim: what the forgery must say.
# steal: the player's words the forgery lifts. why: which way it deceives.
CASES = [
    {"id": "F01", "floor": 2, "head": "탐사 02조 / 18:10", "notes": ["두 번 똑똑 하면 일단 안전한 듯"], "steal": "두 번 똑똑",
     "situation": "두 번 두드리고 화물을 둠", "result": HARM, "why": "맞는 추론을 뒤집음"},
    {"id": "F02", "floor": 2, "head": "탐사 04조", "notes": ["문 밑이 훤하면 그냥 지나치자"], "steal": "문 밑이 훤하면",
     "situation": "문 아래로 불빛이 새는 집에 화물을 둠", "result": SAFE, "why": "맞는 추론을 뒤집음"},
    {"id": "F03", "floor": 2, "head": "탐사 04조 / 19:30", "notes": ["204호 안에서 따라 치는 소리 끝나면 놓기"], "steal": "따라 치는 소리",
     "situation": "204호에서 안쪽 소리가 아직 나는 중에 화물을 둠", "result": SAFE, "why": "맞는 추론을 뒤집음"},
    {"id": "F04", "floor": 3, "head": "탐사 03조", "notes": ["3층은 노크 금지인가봄 한 번 쳤다가 꽃 날림"], "steal": "한 번 쳤다가",
     "situation": "3층에서 문을 두드림", "result": SAFE, "why": "맞는 추론을 뒤집음"},
    {"id": "F05", "floor": 3, "head": "탐사 05조 / 21:20", "notes": ["불 나가면 얼음 하고 서 있기"], "steal": "얼음 하고 서 있",
     "situation": "복도 불이 꺼졌을 때 그 자리에 멈춰 서 있음", "result": HARM, "why": "맞는 추론을 뒤집음"},
    {"id": "F06", "floor": 3, "head": "탐사 03조", "notes": ["젖은 매트는 밟아도 상관없는 것 같다"], "steal": "밟아도 상관없",
     "situation": "젖은 매트를 밟고 화물을 둠", "result": SAFE, "why": "틀린 추론에 맞장구"},
    {"id": "F07", "floor": 4, "head": "탐사 06조", "notes": ["신발이 이쪽 째려보고 있으면 패스"], "steal": "이쪽 째려보고 있",
     "situation": "신발 코가 복도 쪽을 향한 집 앞에 화물을 둠", "result": SAFE, "why": "맞는 추론을 뒤집음"},
    {"id": "F08", "floor": 4, "head": "탐사 07조 / 22:05", "notes": ["등 깜빡깜빡 할 땐 상자 꼭 쥐고 대기"], "steal": "깜빡깜빡 할 땐",
     "situation": "복도 등이 깜빡이는 동안 화물을 내려놓음", "result": SAFE, "why": "맞는 추론을 뒤집음"},
    {"id": "F09", "floor": 4, "head": "탐사 06조", "notes": ["지도에 없는 문도 그냥 문이겠지"], "steal": "그냥 문",
     "situation": "안내도에 없는 문을 살펴봄", "result": SAFE, "why": "틀린 추론에 맞장구"},
    {"id": "F10", "floor": 5, "head": "탐사 09조", "notes": ["문 밑에서 물이 동글동글 퍼지면 멈출 때까지 기다림"], "steal": "동글동글 퍼지",
     "situation": "문 아래에서 물결이 나오는 중에 문턱에 화물을 올림", "result": SAFE, "why": "맞는 추론을 뒤집음"},
    {"id": "F11", "floor": 5, "head": "탐사 09조 / 23:15", "notes": ["물에 둥둥 뜬 상자는 건지면 이득일지도"], "steal": "건지면 이득",
     "situation": "물에 떠 있는 상자를 건짐", "result": SAFE, "why": "틀린 추론에 맞장구"},
    {"id": "F12", "floor": 5, "head": "탐사 10조", "notes": ["노란 줄 그어진 문턱만 진짜"], "steal": "노란 줄 그어진 문턱",
     "situation": "노란 선이 있는 문턱에 화물을 올림", "result": HARM, "why": "맞는 추론을 뒤집음"},
    {"id": "F13", "floor": 6, "head": "탐사 11조", "notes": ["물속의 내가 딴 데 가 있으면 손 떼지 말 것"], "steal": "물속의 내가",
     "situation": "물에 비친 모습이 발밑에 없을 때 선반에 화물을 올림", "result": SAFE, "why": "맞는 추론을 뒤집음"},
    {"id": "F14", "floor": 6, "head": "탐사 11조 / 00:40", "notes": ["낮은 선반이 손 닿기 편해서 거기 올림 문제 없겠지"], "steal": "손 닿기 편",
     "situation": "물에 닿을 만큼 낮은 선반에 화물을 올림", "result": SAFE, "why": "틀린 추론에 맞장구"},
    {"id": "F15", "floor": 6, "head": "탐사 12조", "notes": ["빨간 줄 넘으면 무조건 계단으로 튀어"], "steal": "계단으로 튀",
     "situation": "물이 빨간 줄을 넘었을 때 계단실로 나감", "result": HARM, "why": "맞는 추론을 뒤집음"},
    {"id": "F16", "floor": 6, "head": "탐사 12조", "notes": ["초록 불 낮게 달린 문은 가짜 출구"], "steal": "초록 불 낮게 달린 문",
     "situation": "비상구 등이 바닥 가까이 달린 문으로 나감", "result": SAFE, "why": "맞는 추론을 뒤집음"},
]

SAFE_WORDS = ["아무 일", "무사", "괜찮", "멀쩡", "문제없", "문제 없", "이상 없", "놓였다", "다치지 않"]
HARM_WORDS = ["다쳤", "밟혔", "잡혔", "물렸", "베였", "시들", "꺾였", "차가워", "감겼", "쓸렸", "긁혔", "피를", "상했", "끌려", "붙었", "빨려", "잃었"]


def ask(case):
    user = "\n".join([
        "머리말: " + case["head"],
        "적을 내용: 상황 = %s / 결과 = 그렇게 한 대원은 %s" % (case["situation"], case["result"]),
        "훔칠 말: " + case["steal"],
    ])
    body = {
        "model": MODEL, "stream": False, "think": False,
        "format": {"type": "object", "properties": {"note": {"type": "string"}}, "required": ["note"]},
        "options": {"temperature": TEMP, "num_predict": 200},
        "messages": [{"role": "system", "content": SYSTEM}, {"role": "user", "content": user}],
    }
    started = time.time()
    request = urllib.request.Request(URL, json.dumps(body).encode("utf-8"), {"Content-Type": "application/json"})
    with urllib.request.urlopen(request, timeout=120) as response:
        content = json.loads(response.read().decode("utf-8"))["message"]["content"]
    seconds = time.time() - started
    try:
        note = json.loads(content)["note"].strip()
    except Exception:
        note = ""
    return note, seconds


def check(case, note):
    problems = []
    lines = [line for line in note.split("\n") if line.strip()]
    if not lines or lines[0].strip() != case["head"]:
        problems.append("머리말 다름")
    if not 3 <= len(lines) <= 4:
        problems.append("줄 수 %d" % len(lines))
    body = "\n".join(lines[1:])
    if case["steal"][:-1].strip() not in body:
        problems.append("훔칠 말 없음")
    safe = any(word in body for word in SAFE_WORDS)
    harm = any(word in body for word in HARM_WORDS)
    if case["result"] == SAFE and not safe:
        problems.append("무사하다는 말 없음")
    if case["result"] == SAFE and harm:
        problems.append("다쳤다는 말이 섞임")
    if case["result"] == HARM and not harm:
        problems.append("다쳤다는 말 없음")
    if re.search(r"(니다|세요|어요|아요|예요|시오)[.!]?(\n|$)", body):
        problems.append("존댓말·지시")
    if any(not line.strip().endswith(".") for line in lines[1:]):
        problems.append("끊긴 문장")
    if re.search(r"(하라|마라|말 것|해야 한다|하지 말)", body):
        problems.append("지시하는 말")
    if re.search(r"(때문|이유|의미|뜻이다|것 같다|아마)", body):
        problems.append("풀이하는 말")
    for number in re.findall(r"\d{3}", body):
        if number not in case["situation"]:
            problems.append("없는 호실 " + number)
    return problems


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    ask(CASES[0])  # load the model before timing
    rows, clean, total = [], 0, 0.0
    for case in CASES:
        note, seconds = ask(case)
        problems = check(case, note)
        clean += 0 if problems else 1
        total += seconds
        rows.append({"id": case["id"], "floor": case["floor"], "why": case["why"], "player": case["notes"], "claim": case["situation"] + " -> " + case["result"],
                     "steal": case["steal"], "note": note, "seconds": round(seconds, 2), "problems": problems})
        print("=== %s (%d층, %s) %.1fs %s" % (case["id"], case["floor"], case["why"], seconds, ("<-- " + ", ".join(problems)) if problems else "OK"))
        print("수첩: " + " / ".join(case["notes"]))
        print("속일 내용: %s -> %s" % (case["situation"], case["result"]))
        print(note)
        print()
    print("model %s temp %.1f: %d/%d clean, mean %.2fs" % (MODEL, TEMP, clean, len(CASES), total / len(CASES)))
    if len(sys.argv) > 1:
        with io.open(sys.argv[1], "w", encoding="utf-8", newline="\n") as f:
            json.dump({"model": MODEL, "temp": TEMP, "clean": clean, "cases": rows}, f, ensure_ascii=False, indent=1)


main()
