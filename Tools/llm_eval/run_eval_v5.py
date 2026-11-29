# Slot accuracy of the notebook parser with the later floors' conditions (floors 3 to 6), and the floor-2 set again
# under the same request, to see that the added fields cost nothing there.
# Sends what the game sends: the system prompt of parse_prompt_v2.txt plus the per-floor addition that
# UnchangedLlm.cpp builds (MakeExtraPrompt), and the same schema. The conditions are copied from
# UnchangedReview::GetConditions in conditions.json: change both together.
#   python -I Tools/llm_eval/run_eval_v5.py [testset_v5.json] [seeds, e.g. 1,2,3]
import io
import json
import os
import sys
import time
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
MODEL = os.environ.get("V5_MODEL", "gemma4:e4b-it-q4_K_M")  # V5_MODEL=<name> measures another model with the same request
# 127.0.0.1, as the game: "localhost" cost about two seconds a request on this PC (5-20), which every time measured before 2026-11-22 includes
URL = "http://127.0.0.1:11434/api/chat"
# V5_BACKEND=llama: the game's backend since 11-29, llama-server's /v1/chat/completions (run_llama_eval.ps1 starts it).
# The same request as UnchangedLlm.cpp's MakeChatBody: json_schema, temperature 0, the seed, thinking off
BACKEND = os.environ.get("V5_BACKEND", "ollama")
LLAMA_URL = os.environ.get("V5_LLAMA_URL", "http://127.0.0.1:8095/v1/chat/completions")
UNKNOWN = "모름"
NL = chr(10)


def read_json(name):
    with io.open(os.path.join(HERE, name), encoding="utf-8-sig") as f:
        return json.load(f)


CONDITIONS = read_json("conditions.json")
EXAMPLES = read_json("condition_examples.json")["examples"]
USE_EXAMPLES = os.environ.get("V5_EX", "") == "1"
PREDICTED = ("- predicted: 문장이 나쁜 일을 적었으면 다쳤다는 말이 없어도 피해다. 몸이나 화물이 붙거나 묶이는 것, 화물이 없어지거나 못 쓰게 되는 것, "
             "나가지 못하고 같은 곳을 헤매는 것이 모두 피해다. '꽃이 시든다', '잡힌다', '다친다', '손이 차가워졌다', '~하면 안 된다'도 피해다. "
             "아무 일도 없거나 가려던 곳으로 제대로 나가면 안전이다.\n")
# V5_SAFE=1: safe only when the sentence says nothing happened; an outcome that is not plainly bad is unknown, not safe
if os.environ.get("V5_SAFE", "") == "1":
    PREDICTED = ("- predicted: 문장이 결과를 어떻게 적었는지만 본다. '괜찮다', '무사하다', '아무 일 없다', '탈이 없다', '~해도 된다', '배송됐다'처럼 "
                 "별일 없었다고 적었을 때만 안전이다. '다친다', '시든다', '잡힌다', '위험하다', '~하면 안 된다'는 피해다. "
                 "몸이나 화물이 붙거나 묶이는 것, 화물이 없어지거나 못 쓰게 되는 것, 나가지 못하고 같은 곳을 헤매는 것도 다쳤다는 말이 없어도 피해다. "
                 "무슨 일이 생겼다고만 적혀 있고 나쁜지 알 수 없으면 안전이 아니라 모름이다.\n")
THINK = os.environ.get("V5_THINK", "") == "1"
# V5_NEG=1 adds lines about negated sentences. Measured 2026-11-18 and not adopted: the game does not send them.
NEGATION = "" if os.environ.get("V5_NEG", "") != "1" else (
    "  '~하지 않은', '~이 아니면', '~하고 있지 않을 때'처럼 상황을 부정한 문장은 같은 것의 반대쪽을 고른다. 다른 것으로 넘어가지 않는다:\n"
    "  '비가 오고 있지 않으면 둬도 된다', '비가 내리지 않는 날은 무사하다' -> extra '비가 그침', predicted 안전\n"
    "  '비가 그치지 않았을 때 두면 다친다' -> extra '비가 오는 중', predicted 피해\n")


# 2026-11-22, as UnchangedLlm.cpp: the light under a door against the corridor's, and a sentence that forbids.
# V5_OLD=1 leaves them out, to measure against the instructions as they were
DOOR_LIGHT = "  '문 아래', '문 밑', '문틈'의 불이라고 적혀 있으면 복도 불이 아니라 light다. extra는 '없음'으로 둔다: '문 아래 불이 꺼진 뒤에 두면 괜찮다' -> light 없음, extra 없음, predicted 안전\n"
FORBIDS = "  '~하지 마', '~하지 마라', '~하지 말 것', '~하면 안 된다'처럼 하지 말라는 문장은 하지 말라는 그 일을 한 쪽을 고르고 predicted는 피해다. 하지 않은 쪽을 고르지 않는다. 고를 것이 '비를 맞음', '비를 피함'이라면:\n  '비 맞지 마', '비는 맞지 말 것', '비를 맞으면 안 된다' -> extra '비를 맞음', predicted 피해\n"
# V5_OLD=1 leaves both out, to measure against the instructions as they were; V5_NOFORBID=1 leaves out the second
ADDED = "" if os.environ.get("V5_OLD", "") == "1" else DOOR_LIGHT if os.environ.get("V5_NOFORBID", "") == "1" else DOOR_LIGHT + FORBIDS


def floor_examples(floor):
    lines = []
    for c in on_floor(floor):
        for text, state, predicted in EXAMPLES[c["name"]]:
            lines.append("  '%s' -> extra '%s', predicted %s" % (text, c["yes"] if state == "예" else c["no"], predicted))
    return NL.join(lines) + NL
with io.open(os.path.join(HERE, "parse_prompt_v2.txt"), encoding="utf-8-sig") as f:
    SYSTEM = f.read().strip()


def on_floor(floor):
    return [c for c in CONDITIONS if floor in (c["floor"], c["also"])]


def extra_prompt(floor):
    names = ", ".join("'%s', '%s'" % (c["yes"], c["no"]) for c in on_floor(floor))
    keywords = "- keywords: 문장에서 찾아볼 만한 낱말을 조사 없이 최대 세 개. 예: '신발 얘기가 어디 있었지' -> [\"신발\"]."
    if not names:
        return "\n추가 칸:\n- extra: 항상 '없음'.\n" + keywords
    if USE_EXAMPLES:
        return ("\n추가 칸:\n"
                "- extra: 문장이 말하는 상황과 뜻이 같은 것을 다음에서 하나 고른다. 해당하는 것이 없으면 '없음'. %s.\n"
                "  화물을 두거나 움직이는 그 순간의 상황을 고른다. 결과가 안전인지 피해인지에 맞춰 고르지 않는다.\n"
                "  '~할 때까지 기다렸다가', '~한 뒤에', '~이 멎으면'은 그것이 끝난 쪽이다. '~하는 동안', '~할 때', '~하는 중에'는 아직 그런 쪽이다.\n"
                "  light는 문 아래 틈으로 새는 불빛만이다. 복도 불, 정전, 문 위의 등은 light가 아니라 extra다. answer는 노크에 대한 대답만이다. 종이 넘기는 소리는 answer가 아니라 extra다.\n"
                "- predicted: '꽃이 시든다', '잡힌다', '다친다', '~하면 안 된다'는 모두 피해다.\n"
                "예시:\n%s"
                "%s") % (names, floor_examples(floor), keywords)
    return ("\n추가 칸:\n"
            "- extra: 문장이 말하는 상황과 뜻이 같은 것을 다음에서 하나 고른다. 해당하는 것이 없으면 '없음'. %s.\n"
            "  문장의 상황 그대로 고른다. '~한 뒤', '~이 멎으면', '~이 없을 때'는 그 조건이 끝난 쪽을 고른다.\n"
            "  결과가 안전인지 피해인지에 맞춰 고르지 않는다. 'A인 동안 B하면 무사하다'는 A인 쪽을 고르고 predicted 안전이다.\n"
            "  기다리라는 문장은 기다린 뒤의 상황을 고른다. 고를 것이 '비가 오는 중', '비가 그침'이라면:\n"
            "  '비가 올 때는 그칠 때까지 들고 있어야 한다' -> extra '비가 그침', predicted 안전\n"
            "  '비가 내릴 때는 끝날 때까지 상자를 들고 기다려야 한다' -> extra '비가 그침', predicted 안전\n"
            "  기다리라는 말이 없으면 문장에 적힌 상황 그대로다:\n"
            "  '비가 오는 동안 두면 다친다', '비가 올 때 두었다가 다쳤다' -> extra '비가 오는 중', predicted 피해\n"
            "  '비가 오는 동안 가만히 있으면 무사하다' -> extra '비가 오는 중', predicted 안전\n"
            + NEGATION +
            "  light는 문 아래 틈으로 새는 불빛만이다. 복도 불, 정전, 문 위의 등은 light가 아니라 extra다. answer는 노크에 대한 대답만이다. 종이 넘기는 소리는 answer가 아니라 extra다.\n"
            "  문이나 문 아래를 말하지 않고 '어두울 때', '어둠 속에서', '깜깜할 때', '불이 꺼지면', '불이 나가면'이라고만 하면 문 아래 불빛이 아니라 복도 불 이야기다. light는 '모름'으로 두고, 고를 것에 복도 불이 나간 쪽이 있으면 extra로 그것을 고른다.\n"
            "  '어두울 때 사진을 찍으면 안 된다', '어둠 속에서 움직이면 다친다' -> light 모름, extra는 복도 불이 나간 쪽, predicted 피해\n"
            + ADDED +
            "%s"
            "%s") % (names, PREDICTED, keywords)


def schema(floor):
    return {
        "type": "object",
        "properties": {
            "type": {"type": "string", "enum": ["조건결과", "필수조건", "불분명"]},
            "rooms": {"type": "array", "items": {"type": "string"}},
            "knock": {"type": "integer"},
            "light": {"type": "string", "enum": ["있음", "없음", UNKNOWN]},
            "answer": {"type": "string", "enum": ["없음", "계속", "그침", UNKNOWN]},
            "gaze": {"type": "string", "enum": ["있음", "없음", UNKNOWN]},
            "predicted": {"type": "string", "enum": ["안전", "피해", UNKNOWN]},
            "extra": {"type": "string", "enum": ["없음"] + [label for c in on_floor(floor) for label in (c["yes"], c["no"])]},
            "keywords": {"type": "array", "items": {"type": "string"}},
        },
        "required": ["type", "rooms", "knock", "light", "answer", "gaze", "predicted", "extra", "keywords"],
    }


# as UnchangedLlm::KnockedHoweverOften: a sentence that speaks of knocking and gives no count means knocked, however
# often (-2). Not when it speaks of not knocking, nor when the knocking is the door's own (the answer slot is filled).
# A sentence that forbids knocking is about knocking, whatever count the model gave it
KNOCK_WORDS = ["두드리", "두드려", "두드린", "노크"]
NOT_KNOCKING = ["두드리지 않", "두드리지 않고", "노크하지 않", "노크 없이", "노크를 하지 않", "안 두드", "노크 안 ", "노크를 안 "]
KNOCK_FORBIDDEN = ["두드리지 마", "두드리지 말", "노크하지 마", "노크하지 말", "노크 금지"]


COUNT_WORDS = ["번", "회", "차례"]
# as UnchangedLlm::ForbiddenMeansHarm: a sentence that ends by forbidding says harm, when the model left the result open
FORBID_ENDINGS = ["지 마", "지마", "지 마라", "지마라", "지 말 것", "지 말라", "지 마시오", "지 마십시오", "면 안 된다", "면 안된다", "면 안 돼", "면 안돼", "금지", "안됨", "안 됨", "마셈", "말것", "ㄴㄴ", " x", " X"]


def knocked_however_often(sentence, got):
    if any(w in sentence for w in KNOCK_FORBIDDEN):
        got["knock"] = -2
    elif got["answer"] == UNKNOWN and any(w in sentence for w in KNOCK_WORDS) and not any(w in sentence for w in NOT_KNOCKING)             and (got["knock"] < 0 or (got["knock"] >= 1 and not any(w in sentence for w in COUNT_WORDS))):
        # no count in the sentence: a count the model made up is not kept either
        got["knock"] = -2
    elif got["knock"] < 0:
        got["knock"] = -1


def forbidden_means_harm(sentence, got):
    said = sentence.strip().rstrip(".!。 ")
    if got["predicted"] == UNKNOWN and any(said.endswith(w) for w in FORBID_ENDINGS):
        got["predicted"] = "피해"


# as UnchangedLlm.cpp (SidePrompt, SideExamples, AskSides): when the first reading picked a condition, which side of it
# is asked twice more, and the side is what two of the three say. V5_NOVOTE=1 leaves the two questions out
SIDE = NL.join([
    "배송원의 수첩에 적힌 문장 하나를 읽고, 그 문장이 말하는 상황이 '가'와 '나' 가운데 어느 쪽인지 고른다.",
    "- 화물을 두거나 움직이는 그 순간의 상황을 고른다. 결과가 좋은지 나쁜지에 맞춰 고르지 않는다.",
    "- '~할 때', '~하는 동안', '~하는데', '~인 집'은 아직 그런 쪽이다.",
    "- '~한 뒤에', '~이 멎으면', '~이 끝나면', '~할 때까지 기다렸다가'는 그것이 끝난 쪽이다. 기다리라는 문장은 기다린 뒤의 상황이다.",
    "- '~하지 마', '~하면 안 된다'처럼 하지 말라는 문장은 하지 말라는 그 일을 한 쪽이다.",
    "- '~하지 않은', '~이 아닌', '~하고 있지 않을 때'처럼 부정해서 적은 문장은 적힌 것의 반대쪽이다.",
    "JSON으로만 답한다.",
])
SIDE_EXAMPLES = NL + NL.join([
    "예 (가: 비가 오는 중 / 나: 비가 그침):",
    "'비가 올 때 두면 다친다', '비가 오는데 그냥 두었다가 다쳤다' -> 가",
    "'비가 올 때는 그칠 때까지 들고 기다려야 한다', '비가 그친 뒤에 두면 괜찮다' -> 나",
    "'비가 그치지 않았을 때 두면 다친다' -> 가",
    "예 (가: 비를 맞음 / 나: 비를 피함):",
    "'비 맞지 마', '비를 맞으면 안 된다' -> 가",
    "'비를 피하면 무사하다' -> 나",
])
VOTE = os.environ.get("V5_NOVOTE", "") != "1"
# as UnchangedLlm::WaitedUntilMeansAfter. V5_NOWAIT=1 leaves it out
WAIT = os.environ.get("V5_NOWAIT", "") != "1"


def chat(messages, shape, seed):
    """The model's JSON answer to one chat request, from whichever backend is measured"""
    if BACKEND == "llama":
        body = {"stream": False, "temperature": 0, "seed": seed, "max_tokens": 1500, "json_schema": shape,
                "chat_template_kwargs": {"enable_thinking": THINK}, "messages": messages}
        url = LLAMA_URL
    else:
        body = {"model": MODEL, "stream": False, "think": THINK, "keep_alive": "10m", "format": shape,
                "options": {"temperature": 0, "seed": seed, "num_ctx": 4096, "num_predict": 1500}, "messages": messages}
        url = URL
    req = urllib.request.Request(url, data=json.dumps(body, ensure_ascii=False).encode("utf-8"), headers={"Content-Type": "application/json; charset=utf-8"})
    with urllib.request.urlopen(req, timeout=300) as resp:
        answer = json.loads(resp.read().decode("utf-8"))
    return json.loads(answer["choices"][0]["message"]["content"] if BACKEND == "llama" else answer["message"]["content"])


def ask_side(sentence, cond, examples):
    shape = {"type": "object", "properties": {"side": {"type": "string", "enum": ["가", "나"]}}, "required": ["side"]}
    messages = [
        {"role": "system", "content": SIDE + (SIDE_EXAMPLES if examples else "")},
        {"role": "user", "content": "문장: %s%s가: %s%s나: %s" % (sentence, NL, cond["yes"], NL, cond["no"])},
    ]
    return chat(messages, shape, 1)["side"] == "가"


def vote_on_side(sentence, got):
    cond = next((c for c in CONDITIONS if got["extra"] in (c["yes"], c["no"])), None)
    if not cond:
        return
    so = got["extra"] == cond["yes"]
    if VOTE:
        so = [so, ask_side(sentence, cond, False), ask_side(sentence, cond, True)].count(True) >= 2
    # a sentence that says to wait until something ends, read as safe, speaks of the time after it ended
    if WAIT and so and "때까지" in sentence and got["predicted"] == "안전":
        so = False
    got["extra"] = cond["yes"] if so else cond["no"]


SAFE_WORDS = ["괜찮", "무사", "아무 일", "안전", "된다", "멀쩡", "문제없", "문제가 없", "문제 없", "탈 없", "탈이 없", "별일", "별 일", "다치지 않", "배송됐", "배송된", "좋다", "상관없", "이상 없", "아무렇지", "끄떡없", "충분", "야 ", "야만", "야한", "야된", "야함", "도 됨", "도됨", "도 돼", "도돼", "ㄱㄱ", "ㅇㅋ"]  # as UnchangedLlm::DoubtUnsaidSafe


def ask(case, seed):
    messages = [
        {"role": "system", "content": SYSTEM + extra_prompt(case["floor"])},
        {"role": "user", "content": "검토 대상 층: %d층\n가설: %s\n\nJSON으로만 답하라." % (case["floor"], case["hypothesis"])},
    ]
    got = chat(messages, schema(case["floor"]), seed)

    # as the game does after parsing: a sentence about one of the later floors' conditions is not about floor 2's
    # door light or reply, whatever those slots were filled with
    if any(got["extra"] in (c["yes"], c["no"]) for c in CONDITIONS):
        got["light"] = UNKNOWN
        got["answer"] = UNKNOWN
    # as the game does: safe is kept only if the sentence says so, otherwise it is unknown
    if got["predicted"] == "안전" and not any(w in case["hypothesis"] + " " for w in SAFE_WORDS):
        got["predicted"] = UNKNOWN
    knocked_however_often(case["hypothesis"], got)
    forbidden_means_harm(case["hypothesis"], got)
    vote_on_side(case["hypothesis"], got)
    return got


def wrong_slots(case, got):
    wrong = []
    types = case.get("typeAny") or [case["type"]]
    if got["type"] not in types:
        wrong.append("type")
    if case.get("onlyType"):
        return wrong

    # what the game does after parsing: a sentence about the corridor's lamps or the pages behind a door is not about
    # floor 2's door light or reply, whatever those slots were filled with
    picked = next((c for c in CONDITIONS if got["extra"] in (c["yes"], c["no"])), None)
    if picked and picked["key"] in ("lightsOut", "lampsBlinking"):
        got["light"] = UNKNOWN
    if picked and picked["key"] == "readingHeard":
        got["answer"] = UNKNOWN

    rooms = sorted(r for r in ("".join(ch for ch in str(x) if ch.isdigit()) for x in got["rooms"]) if len(r) == 3)
    if rooms != sorted(case.get("rooms", [])):
        wrong.append("rooms")
    want_knock = case.get("knock", -1)
    if "knockAny" in case and (got["knock"] == -2) != case["knockAny"]:
        # the sets written since 2026-11-22 say whether the sentence is about knocking at all
        wrong.append("knock")
    elif got["knock"] != want_knock and not (got["knock"] < 0 and want_knock < 0):
        wrong.append("knock")
    for slot in ("light", "answer", "gaze"):
        if got[slot] != case.get(slot, UNKNOWN):
            wrong.append(slot)
    # predictedAny: a sentence that does not say whether the result is bad ("다시 복도다") has no one right reading
    if got["predicted"] not in (case.get("predictedAny") or [case.get("predicted", UNKNOWN)]):
        wrong.append("predicted")

    # the later floors' condition: the phrase the test set names by condition and yes or no
    want = "없음"
    if case.get("extra"):
        cond = next(c for c in CONDITIONS if c["name"] == case["extra"])
        want = cond["yes"] if case["extra_state"] == "예" else cond["no"]
    if got["extra"] != want:
        wrong.append("extra")
    # sideAny: a sentence written as what to keep doing ("~해야 한다") can be read from either side, the game judges both
    if case.get("sideAny") and {"predicted", "extra"} & set(wrong) and case.get("extra"):
        flip = {"피해": "안전", "안전": "피해"}
        other = cond["no"] if case["extra_state"] == "예" else cond["yes"]
        if got["extra"] == other and got["predicted"] == flip.get(case.get("predicted")):
            wrong = [w for w in wrong if w not in ("predicted", "extra")]
    return wrong


def main():
    testset = sys.argv[1] if len(sys.argv) > 1 else "testset_v5.json"
    seeds = [int(s) for s in (sys.argv[2] if len(sys.argv) > 2 else "1,2,3").split(",")]
    cases = read_json(testset)["cases"]
    if len(sys.argv) > 3:  # only some floors, e.g. 6 or 4,6
        cases = [c for c in cases if str(c["floor"]) in sys.argv[3].split(",")]
    tag = "llama_" if BACKEND == "llama" else ""
    out = os.path.join(HERE, "results", "v5_%s%s_%s.json" % (tag, os.path.splitext(testset)[0], time.strftime("%Y%m%d_%H%M%S")))
    def one(seed, case):
        start = time.time()
        got, error = None, ""
        try:
            got = ask(case, seed)
            wrong = wrong_slots(case, got)
        except Exception as e:  # a failed request is a miss, and the run goes on
            wrong, error = ["error"], str(e)
        return {"seed": seed, "id": case["id"], "floor": case["floor"], "group": case.get("group", ""), "hypothesis": case["hypothesis"],
                "ok": not wrong, "wrong": ",".join(wrong), "got": got, "sec": round(time.time() - start, 2), "error": error}

    # V5_JOBS sentences at a time (llama-server started with as many slots, -np); the rows keep the cases' order
    jobs = max(1, int(os.environ.get("V5_JOBS", "1")))
    rows = []
    for seed in seeds:
        if jobs == 1:
            done = (one(seed, case) for case in cases)
        else:
            from concurrent.futures import ThreadPoolExecutor
            done = ThreadPoolExecutor(jobs).map(lambda case: one(seed, case), cases)
        for row in done:
            rows.append(row)
            with io.open(out, "w", encoding="utf-8", newline="\n") as f:
                json.dump(rows, f, ensure_ascii=False, indent=1)

    sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8")
    times = sorted(r["sec"] for r in rows)
    print("%s: %d/%d perfect, median %.2fs, max %.2fs" % (testset, sum(r["ok"] for r in rows), len(rows), times[len(times) // 2], times[-1]))
    for floor in sorted({r["floor"] for r in rows}):
        part = [r for r in rows if r["floor"] == floor]
        print("  floor %d: %d/%d" % (floor, sum(r["ok"] for r in part), len(part)))
    slots = {}
    for r in rows:
        for w in filter(None, r["wrong"].split(",")):
            slots[w] = slots.get(w, 0) + 1
    print("  wrong slots: %s" % ", ".join("%s %d" % kv for kv in sorted(slots.items(), key=lambda kv: -kv[1])))
    misses = {}
    for r in rows:
        if not r["ok"]:
            misses.setdefault(r["id"], []).append(r)
    for case_id, group in sorted(misses.items()):
        got = group[0]["got"] or {}
        print("  miss %s %dx [%s] %s -> extra %s, predicted %s, light %s, answer %s" % (case_id, len(group), group[0]["wrong"], group[0]["hypothesis"],
              got.get("extra"), got.get("predicted"), got.get("light"), got.get("answer")))
    with_words = sum(1 for r in rows if r["got"] and r["got"].get("keywords"))
    print("  keywords given: %d/%d" % (with_words, len(rows)))
    print("saved: %s" % out)


if __name__ == "__main__":
    main()
