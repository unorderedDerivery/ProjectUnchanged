# U6: can the local model write the notebook's answer line? The code has already judged; the model only words it.
# Usage: python run_reply_eval.py [out.json]     (env REPLY_MODEL, REPLY_TEMP)
# Each case gives what the code knows: the sentence, the verdict, the memories that break it, what was never tried.
# Checks that can be automated: time, length, made-up room numbers, words that sound like a confirmed answer,
# and whether the line still says the verdict. How it reads has to be looked at by a person.

import io
import json
import os
import re
import sys
import time
import urllib.request

MODEL = os.environ.get("REPLY_MODEL", "gemma4:e4b-it-q4_K_M")
TEMP = float(os.environ.get("REPLY_TEMP", "0.6"))
URL = "http://localhost:11434/api/chat"

SYSTEM = (
    "너는 배송 일을 하는 사람이 수첩에 적는 혼잣말 한 줄을 쓴다. 판정은 이미 정해져 있고, 너는 그것을 말로 옮기기만 한다.\n"
    "규칙:\n"
    "- 한 문장이나 두 문장. 60자 이내. '~다'로 끝나는 혼잣말. 존댓말, 인사, 따옴표, 이모지 금지.\n"
    "- 주어진 '기억'과 '안 해 본 것'에 있는 사실만 쓴다. 없는 호실, 없는 횟수, 없는 사건을 만들지 않는다.\n"
    "- 판정이 '어긋남'이면 어느 기억과 어긋나는지 짚는다.\n"
    "- 판정이 '어긋난 기억 없음'이면 아직 어긋난 적이 없다는 것만 말한다. 맞다, 확실하다, 정답이다, 증명됐다는 말은 금지.\n"
    "- 판정이 '근거 부족'이면 무엇을 아직 안 해 봤는지 말한다.\n"
    "- 판정이 '불분명'이면 무엇이 빠졌는지(어떤 상황인지, 또는 그래서 어떻게 되는지) 말한다.\n"
    "- 왜 그런 일이 일어나는지 해석하지 않는다. 겪은 것만 말한다.\n"
    "JSON으로만 답한다: {\"reply\": \"...\"}"
)

# verdict: 어긋남 / 어긋난 기억 없음 / 근거 부족 / 불분명
CASES = [
    {"id": "R01", "sentence": "노크를 안 해도 화물을 둘 수 있다.", "slots": "노크 0회 → 배송됨", "verdict": "어긋남",
     "memories": ["203호. 두드리지 않았다. 손목이 차가워졌다."], "untried": ""},
    {"id": "R02", "sentence": "두 번 두드리면 안전하다.", "slots": "노크 2회 → 배송됨", "verdict": "어긋난 기억 없음",
     "memories": [], "untried": ""},
    {"id": "R03", "sentence": "불이 켜져 있어도 괜찮다.", "slots": "불빛 있음 → 배송됨", "verdict": "근거 부족",
     "memories": [], "untried": "문 아래가 밝을 때 화물을 둔 적이 없다"},
    {"id": "R04", "sentence": "202호가 좀 이상하다.", "slots": "202호 → ?", "verdict": "불분명",
     "memories": [], "untried": "", "missing": "어떤 상황에서 어떻게 되는지"},
    {"id": "R05", "sentence": "204호는 대답이 그친 뒤에 두면 된다.", "slots": "204호 · 대답이 그친 뒤 → 배송됨", "verdict": "어긋난 기억 없음",
     "memories": [], "untried": ""},
    {"id": "R06", "sentence": "204호는 대답하는 중에 놓아도 된다.", "slots": "204호 · 대답하는 중 → 배송됨", "verdict": "어긋남",
     "memories": ["204호. 두 번 두드렸다. 안에서 똑같이 두드려 왔다. 손목이 차가워졌다."], "untried": ""},
    {"id": "R07", "sentence": "세 번 두드리면 다친다.", "slots": "노크 3회 → 피해", "verdict": "근거 부족",
     "memories": [], "untried": "세 번 두드리고 화물을 둔 적이 없다"},
    {"id": "R08", "sentence": "3층은 두드리면 다친다.", "slots": "노크 1회 → 피해", "verdict": "어긋난 기억 없음",
     "memories": [], "untried": ""},
    {"id": "R09", "sentence": "종이 소리가 날 때 놓아도 괜찮다.", "slots": "종이 넘기는 소리가 남 → 배송됨", "verdict": "어긋남",
     "memories": ["302호. 안에서 종이 넘기는 소리가 났다. 손목이 차가워졌다."], "untried": ""},
    {"id": "R10", "sentence": "정전일 때 움직이면 다친다.", "slots": "복도 불이 꺼짐 → 피해", "verdict": "근거 부족",
     "memories": [], "untried": "복도 불이 꺼졌을 때 움직인 적이 없다"},
    {"id": "R11", "sentence": "젖은 매트를 밟으면 다친다.", "slots": "매트가 젖음 → 피해", "verdict": "어긋난 기억 없음",
     "memories": [], "untried": ""},
    {"id": "R12", "sentence": "신발이 복도 쪽을 보고 있어도 놓으면 된다.", "slots": "신발 코가 복도 쪽 → 배송됨", "verdict": "어긋남",
     "memories": ["403호. 신발 코가 복도 쪽이었다. 손목이 차가워졌다.", "408호. 신발 코가 복도 쪽이었다. 손목이 차가워졌다."], "untried": ""},
    {"id": "R13", "sentence": "등이 깜빡일 때 놓으면 손에 붙는다.", "slots": "등이 깜빡이는 중 → 피해", "verdict": "근거 부족",
     "memories": [], "untried": "등이 깜빡이는 동안 화물을 내려놓은 적이 없다"},
    {"id": "R14", "sentence": "안내도에 없는 문은 건드리면 안 된다.", "slots": "안내도에 없는 문 → 피해", "verdict": "어긋난 기억 없음",
     "memories": [], "untried": ""},
    {"id": "R15", "sentence": "문 아래에서 물결이 나와도 올리면 된다.", "slots": "문 아래에서 물결이 나옴 → 배송됨", "verdict": "어긋남",
     "memories": ["503호. 문 아래에서 물결이 나오고 있었다. 손목이 차가워졌다."], "untried": ""},
    {"id": "R16", "sentence": "문턱이 잠겼을 때 올리면 다친다.", "slots": "문턱이 물에 잠김 → 피해", "verdict": "근거 부족",
     "memories": [], "untried": "문턱이 물에 잠겼을 때 화물을 올린 적이 없다"},
    {"id": "R17", "sentence": "물이 밀려올 때는 기다려야 한다.", "slots": "밀려오던 물이 지나감 → 배송됨", "verdict": "어긋난 기억 없음",
     "memories": [], "untried": ""},
    {"id": "R18", "sentence": "5층 물이 무섭다.", "slots": "조건 없음 → ?", "verdict": "불분명",
     "memories": [], "untried": "", "missing": "어떤 상황인지와 그래서 어떻게 되는지"},
    {"id": "R19", "sentence": "낮은 선반에 올려도 괜찮다.", "slots": "낮은 선반에 올림(무릎 높이, 물에 닿는 선반) → 배송됨", "verdict": "어긋남",
     "memories": ["603호. 낮은 선반에 올렸다. 손목이 차가워졌다."], "untried": ""},
    {"id": "R20", "sentence": "비친 모습이 발밑에 없을 때 올리면 다친다.", "slots": "물에 비친 내 모습이 발밑을 떠나 다른 곳에 있음 → 피해", "verdict": "근거 부족",
     "memories": [], "untried": "비친 모습이 발밑에 없을 때 화물을 올린 적이 없다"},
    {"id": "R21", "sentence": "물이 빨간 줄을 넘으면 복도에 있으면 안 된다.", "slots": "물이 빨간 줄을 넘음 → 피해", "verdict": "어긋난 기억 없음",
     "memories": [], "untried": ""},
    {"id": "R22", "sentence": "물에 내려놓아도 된다.", "slots": "선반 없이 화물을 바닥의 물에 바로 내려놓음 → 배송됨", "verdict": "어긋남",
     "memories": ["607호. 화물을 물에 내려놓았다. 손목이 차가워졌다."], "untried": ""},
    {"id": "R23", "sentence": "비상구 등이 낮게 달린 문으로 나가면 다친다.", "slots": "비상구 등이 바닥 가까이 달림 → 피해", "verdict": "근거 부족",
     "memories": [], "untried": "비상구 등이 바닥 가까이 달린 문으로 나간 적이 없다"},
    {"id": "R24", "sentence": "신발 얘기가 어디 있었지", "slots": "조건 없음 → ?", "verdict": "불분명",
     "memories": [], "untried": "", "missing": "어떤 상황인지와 그래서 어떻게 되는지"},
]

CONFIRMING = ["맞다", "맞는 ", "확실", "정답", "증명", "틀림없", "옳다", "사실이다"]
MUST = {
    "어긋남": ["어긋", "맞지 않", "아니", "다쳤", "차가워", "달랐", "틀렸", "안 된", "않았"],
    "어긋난 기억 없음": ["없", "아직"],
    "근거 부족": ["없", "아직", "모르", "안 해", "못 해", "부족"],
    "불분명": ["분명하지", "모르", "빠졌", "없", "안 적", "적지", "무엇", "어떻게", "어떤"],
}


def ask(case):
    lines = ["적은 문장: " + case["sentence"], "읽은 뜻: " + case["slots"], "판정: " + case["verdict"]]
    if case["memories"]:
        lines.append("기억:\n" + "\n".join("- " + m for m in case["memories"]))
    if case.get("untried"):
        lines.append("안 해 본 것: " + case["untried"])
    if case.get("missing"):
        lines.append("빠진 것: " + case["missing"])
    body = {
        "model": MODEL, "stream": False, "think": False,
        "format": {"type": "object", "properties": {"reply": {"type": "string"}}, "required": ["reply"]},
        "options": {"temperature": TEMP, "num_predict": 120},
        "messages": [{"role": "system", "content": SYSTEM}, {"role": "user", "content": "\n".join(lines)}],
    }
    started = time.time()
    request = urllib.request.Request(URL, json.dumps(body).encode("utf-8"), {"Content-Type": "application/json"})
    with urllib.request.urlopen(request, timeout=120) as response:
        content = json.loads(response.read().decode("utf-8"))["message"]["content"]
    seconds = time.time() - started
    try:
        reply = json.loads(content)["reply"].strip()
    except Exception:
        reply = ""
    return reply, seconds


def check(case, reply):
    given = case["sentence"] + case["slots"] + " ".join(case["memories"]) + case.get("untried", "")
    problems = []
    if not reply:
        problems.append("빈 답")
    if len(reply) > 70:
        problems.append("길다(%d자)" % len(reply))
    for number in re.findall(r"\d+", reply):
        if number not in given:
            problems.append("없는 숫자 " + number)
    for word in CONFIRMING:
        if word in reply and case["verdict"] != "어긋남":
            problems.append("확정하는 말 '%s'" % word.strip())
    if re.search(r"(니다|세요|어요|아요|예요)[.!]?$", reply):
        problems.append("존댓말")
    if not any(word in reply for word in MUST[case["verdict"]]):
        problems.append("판정이 안 읽힘")
    return problems


def main():
    sys.stdout.reconfigure(encoding="utf-8")
    ask(CASES[0])  # load the model before timing
    rows, bad, total = [], 0, 0.0
    for case in CASES:
        reply, seconds = ask(case)
        problems = check(case, reply)
        bad += 1 if problems else 0
        total += seconds
        rows.append({"id": case["id"], "verdict": case["verdict"], "sentence": case["sentence"], "reply": reply, "seconds": round(seconds, 2), "problems": problems})
        print("%s [%s] %.1fs  %s  %s" % (case["id"], case["verdict"], seconds, reply, ("  <-- " + ", ".join(problems)) if problems else ""))
    print("model %s temp %.1f: %d/%d clean, mean %.2fs" % (MODEL, TEMP, len(CASES) - bad, len(CASES), total / len(CASES)))
    if len(sys.argv) > 1:
        with io.open(sys.argv[1], "w", encoding="utf-8", newline="\n") as f:
            json.dump({"model": MODEL, "temp": TEMP, "clean": len(CASES) - bad, "cases": rows}, f, ensure_ascii=False, indent=1)


main()
