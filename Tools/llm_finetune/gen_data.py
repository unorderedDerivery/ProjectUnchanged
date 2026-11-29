# Makes training sentences for the notebook parser, labels first.
#
# A label is picked (floor, the situation, the outcome, how the sentence is put), a writer model writes several
# sentences that say exactly that, and a reader model reads each one back through the game's own request
# (Tools/llm_eval/run_eval_v5.py: the same prompt, schema and post-processing the game uses). A sentence is kept only
# if what was read back is what was asked for, so a writer's slip never becomes a wrong label. The label that is
# stored is the reader's whole answer, keywords and all.
#
# Both models are local (Ollama). The scored sentences in Tools/llm_eval/testset_*.json are never shown to either,
# and a generated sentence that happens to equal one of them is dropped.
#
#   python -I Tools/llm_finetune/gen_data.py [per_spec=6] [limit=0]
# Output: Tools/llm_finetune/data/generated.jsonl (appended to; a spec already done is skipped, so it can be stopped
# and run again), and data/rejected.jsonl for what the reader read differently.
import glob
import io
import json
import os
import random
import re
import sys
import time
import urllib.request

HERE = os.path.dirname(os.path.abspath(__file__))
EVAL = os.path.join(os.path.dirname(HERE), "llm_eval")
WRITER = os.environ.get("FT_WRITER", "gemma4:12b-it-q4_K_M")
os.environ.setdefault("V5_MODEL", os.environ.get("FT_READER", "gemma4:12b-it-q4_K_M"))
sys.path.insert(0, EVAL)
import run_eval_v5 as ev  # noqa: E402  (after V5_MODEL is set: the reader is chosen at import)

# by number, not by name: looking "localhost" up cost about two seconds a request on this PC
URL = "http://127.0.0.1:11434/api/chat"
ev.URL = URL
DATA = os.path.join(HERE, "data")
UNKNOWN = "모름"

# How a sentence is put. Each says what the writer is told, and how the label changes with it.
FORMS = {
    "plain": "'~하면 ~한다' 꼴의 평범한 조건문.",
    "forbid": "'~하면 안 된다', '~하지 말 것', '~는 금지'처럼 하지 말라는 꼴. 다친다는 말을 직접 쓰지 않아도 된다.",
    "must": "'~해야 한다', '~해야만 무사하다', '꼭 ~할 것'처럼 그렇게 해야 한다는 꼴.",
    "happened": "'~했더니 ~했다', '~했는데 ~였다'처럼 직접 겪은 일을 적은 꼴. 과거형.",
    "guess": "'~인 것 같다', '~일 듯', '~일 것이다', '아마 ~'처럼 추측하는 말투.",
    "negated": "상황을 반대쪽 말의 부정으로 적는다. 예: '비가 그침'을 '비가 오고 있지 않을 때', '비가 안 올 때'로. 뜻은 그대로여야 한다.",
    "wait": "'~일 때는 ~될 때까지 기다렸다가 해야 한다', '~이 끝난 뒤에 한다'처럼 기다리라는 꼴. 기다린 뒤의 상황이 아래에 적힌 상황이다.",
    "short": "수첩에 급히 적은 짧은 메모. 조사를 빼거나 명사로 끝낸다. 예: '비 올 때 두면 다침', '비 그친 뒤 → 무사'.",
    # 2026-11-19: three ways players really write that the first data had none of, and the tuned model read backwards
    "after2": "두 마디 문장. 먼저 그 일이 생기는 것을 말하고('~할 경우', '~하면', '~일 때는'), 이어서 그것이 끝난 뒤에 한다고 적는다. "
              "예: '비가 올 경우 그 비가 그친 뒤에 나가야 한다', '비가 오면 다 그치고 나서 나가면 괜찮다'. 끝난 뒤의 상황이 아래에 적힌 상황이다.",
    "before": "아직 끝나지 않았다는 것을 '~기 전에', '아직 ~하지 않았는데', '~가 끝나기도 전에'로 적는다. "
              "예: '비가 오는 중'을 '비가 그치기 전에', '비가 아직 안 그쳤는데'로. 뜻은 아래에 적힌 상황 그대로여야 한다.",
    # 2026-11-29: how players type in a hurry (testset_v9_messy: 94/100, the misses were sides read backwards). The
    # writer never sees that set, and a sentence equal to one of it is dropped like any scored sentence
    "messy": "게임하다 급히 친 반말 한 줄. 오타 한두 개, 띄어쓰기 생략, 'ㅇㅇ', 'ㄴㄴ', 'x', 'ㄱㄱ', 'ㅇㅋ', 'ㅠㅠ', '~함', '~됨', '~셈' 같은 줄임말이나 "
             "감탄('아', '헐', '와')을 섞는다. 앞뒤에 짧은 딴소리가 붙어도 된다. 뜻(상황과 결과)은 그대로여야 한다. "
             "예: '비올때 두면 다침 ㅠㅠ', '비 그치고 두면 ㅇㅋ', '아 비맞으면 안됨 x'.",
    # 2026-11-29: the tuned model's misses on testset_v9_messy. After a "don't" the player adds what to do instead, and the
    # model picked that instead ('발자국 계단 안됨 딴 계단 ㄱㄱ'); a question with an aside after it was read as 모름
    "forbid_alt": "급히 친 반말 한 줄. 먼저 위의 상황을 하지 말라고 적고('~하면 안됨', '~하지마', '~x'), 이어서 대신 할 일을 짧게 덧붙인다: %s. "
                  "덧붙인 말은 대신 할 일일 뿐, 문장이 말하는 상황은 앞의 하지 말라는 그 일이다. 예: '비맞으면서 두면 안됨 그치고 두기', '비 맞지마 처마 밑 ㄱㄱ'.",
    "ask_aside": "급히 친 반말 물음 한 줄. 위의 상황에서 위의 결과가 되는지 묻고('~하면 다치나?', '~해도 됨??'), 뒤에 짧은 딴소리나 혼잣말을 붙인다"
                 "('일단 보기만 하자', '그런 데 없던데', '모르겠다 ㅠ'). 묻는 것이 그 결과라는 짐작이다. 예: '비올때 두면 다치나?? 일단 기다림', '비 그치면 둬도 됨? 잘 모르겠네'.",
}

STYLES = [
    "'~다'로 끝나는 평서문", "반말 메모체", "띄어쓰기를 일부 붙여 쓴 문장", "구어체('~하면 됨', '~인 듯', '~더라')",
    "호실이나 물건을 가리키는 말을 다르게 쓴 문장", "길고 자세한 문장", "아주 짧은 문장", "맞춤법이 한 군데 틀린 문장",
]


def chat(model, system, user, schema, temperature, seed):
    body = {
        "model": model, "stream": False, "think": False, "keep_alive": "10m", "format": schema,
        "options": {"temperature": temperature, "seed": seed, "num_ctx": 4096, "num_predict": 900},
        "messages": [{"role": "system", "content": system}, {"role": "user", "content": user}],
    }
    req = urllib.request.Request(URL, data=json.dumps(body, ensure_ascii=False).encode("utf-8"), headers={"Content-Type": "application/json; charset=utf-8"})
    with urllib.request.urlopen(req, timeout=300) as resp:
        return json.loads(json.loads(resp.read().decode("utf-8"))["message"]["content"])


WRITER_SYSTEM = (
    "너는 한국어 문장을 여러 말투로 바꿔 쓰는 도우미다. 배송 탐사 게임의 플레이어가 수첩에 적는 가설 한 줄을 쓴다. "
    "플레이어는 건물의 문 앞에 화물을 두는 일을 하고, 어떤 상황에서 어떻게 하면 다치는지 또는 무사한지를 스스로 짐작해서 적는다. "
    "주어진 뜻에서 벗어나지 않는다. 상황과 결과를 바꾸거나 더하지 않는다. 설명이나 번호 없이 문장만 쓴다."
)


def write(spec, count, seed):
    styles = random.Random(seed).sample(STYLES, k=min(count, len(STYLES)))
    lines = ["다음 뜻의 가설 문장을 %d개 쓴다. 문장마다 말투와 낱말을 다르게 한다." % count,
             "상황: %s" % spec["situation"],
             "결과: %s" % spec["outcome"],
             "문장 꼴: %s" % (FORMS[spec["form"]] % spec["alt"] if spec.get("alt") else FORMS[spec["form"]])]
    if spec.get("rooms"):
        lines.append("호실: 문장 안에 '%s호'를 넣는다." % spec["rooms"][0])
    lines.append("상황을 적은 위의 글귀를 그대로 베끼지 말고, 같은 뜻의 다른 말로 쓴다. 한 문장에 한 줄.")
    lines.append("말투 예: " + " / ".join(styles))
    got = chat(WRITER, WRITER_SYSTEM, "\n".join(lines), {"type": "object", "properties": {"sentences": {"type": "array", "items": {"type": "string"}}}, "required": ["sentences"]}, 0.9, seed)
    out = []
    for s in got.get("sentences", []):
        s = re.sub(r"^\s*(\d+[.)]|[-*·])\s*", "", str(s)).strip().strip("\"'")
        if 4 <= len(s) <= 90 and "\n" not in s:
            out.append(s)
    return out


def matches(spec, got):
    want = spec["want"]
    if spec["form"] == "unclear":
        return got["type"] == "불분명"
    if got["type"] == "불분명":
        return False
    rooms = sorted(r for r in ("".join(ch for ch in str(x) if ch.isdigit()) for x in got["rooms"]) if len(r) in (3, 4))  # 10층은 네 자리
    if rooms != sorted(spec.get("rooms", [])):
        return False
    if got["extra"] != want.get("extra", "없음") or got["predicted"] != want.get("predicted", UNKNOWN):
        return False
    knock = want.get("knock", -1)
    if got["knock"] != knock and not (got["knock"] < 0 and knock < 0):
        return False
    return all(got[slot] == want.get(slot, UNKNOWN) for slot in ("light", "answer", "gaze"))


def specs():
    out = []
    harm, safe = "다친다 (피해를 입는다)", "무사하다 (아무 일도 없다)"

    def add(floor, situation, predicted, form, want, rooms=None, alt=""):
        spec = {"floor": floor, "situation": situation, "outcome": harm if predicted == "피해" else safe, "form": form,
                "want": dict(want, predicted=predicted), "rooms": rooms or [], "alt": alt}
        spec["id"] = "%d|%s|%s|%s|%s" % (floor, situation, predicted, form, ",".join(spec["rooms"]))
        out.append(spec)

    # floors 3 to 10: each condition, either way round, with either outcome, put every way
    for c in ev.CONDITIONS:
        for floor in [f for f in (c["floor"], c["also"]) if f]:
            for state, other in ((c["yes"], c["no"]), (c["no"], c["yes"])):
                for predicted in ("피해", "안전"):
                    for form in ("plain", "happened", "guess", "short", "negated"):
                        add(floor, state, predicted, form, {"extra": state})
                    add(floor, state, predicted, "forbid" if predicted == "피해" else "must", {"extra": state})
                    add(floor, state, predicted, "plain", {"extra": state}, rooms=["%d%02d" % (floor, random.Random(state + predicted).randint(1, 9))])
                # waiting: the sentence starts from the other state and ends in this one, and that is safe
                add(floor, "%s (처음에는 '%s'였고, 이렇게 될 때까지 기다린 뒤)" % (state, other), "안전", "wait", {"extra": state})

    # floor 2, and the same slots on the floors above: knocks, the light under the door, the answer from inside, a colleague watching
    simple = [
        ("노크를 하지 않음", {"knock": 0}), ("노크를 한 번 함", {"knock": 1}), ("노크를 두 번 함", {"knock": 2}),
        ("노크를 세 번 함", {"knock": 3}), ("노크를 네 번 함", {"knock": 4}),
        ("화물을 둘 때 문 아래로 불빛이 새어 나옴", {"light": "있음"}), ("화물을 둘 때 문 아래에 불빛이 없음", {"light": "없음"}),
        ("화물을 둘 때 문 안쪽에서 대답하는 소리(두드리는 소리)가 계속 남", {"answer": "계속"}),
        ("문 안쪽에서 나던 대답 소리가 그친 뒤에 화물을 둠", {"answer": "그침"}),
        ("노크해도 문 안쪽에서 아무 대답이 없음", {"answer": "없음"}),
        ("동료가 지켜보고 있음", {"gaze": "있음"}), ("동료가 보고 있지 않음", {"gaze": "없음"}),
        ("노크를 두 번 하고, 안쪽의 대답 소리가 그친 뒤에 둠", {"knock": 2, "answer": "그침"}),
        ("노크를 두 번 하고, 문 아래 불빛이 없을 때 둠", {"knock": 2, "light": "없음"}),
        ("노크를 두 번 했는데 문 아래로 불빛이 새는 중에 둠", {"knock": 2, "light": "있음"}),
    ]
    for floor in (2, 2, 3, 4, 5, 6):
        for situation, want in simple:
            for predicted in ("피해", "안전"):
                forms = ("plain", "happened", "guess", "short", "forbid" if predicted == "피해" else "must") if floor == 2 else ("plain", "short")
                for form in forms:
                    add(floor, situation, predicted, form, want)
                if floor == 2:
                    add(floor, situation, predicted, "plain", want, rooms=["2%02d" % random.Random(situation + predicted).randint(1, 9)])

    # 2026-11-19: the reply and the light, put as "when it happens, after it ends", as waiting, and as "before it ends".
    # Floor 2 several times over (the id carries the round), the floors above once.
    ended = [("문 안쪽에서 나던 대답 소리(두드리는 소리)가 그친 뒤에 화물을 둠", {"answer": "그침"}),
             ("문 아래로 새던 불빛이 꺼진 뒤에 화물을 둠", {"light": "없음"})]
    ongoing = [("화물을 둘 때 문 안쪽에서 대답하는 소리(두드리는 소리)가 아직 계속 남", {"answer": "계속"}),
               ("화물을 둘 때 문 아래로 불빛이 아직 새어 나옴", {"light": "있음"})]
    for floor, rounds in ((2, 5), (3, 1), (4, 1), (5, 1), (6, 1)):
        for n in range(rounds):
            def more(situation, predicted, form, want):
                add(floor, situation, predicted, form, want)
                out[-1]["id"] += "|r%d" % n
            for situation, want in ended:
                for form in ("after2", "wait"):
                    more(situation, "안전", form, want)
                more(situation, "피해", "after2", want)
            for situation, want in ongoing:
                more(situation, "피해", "before", want)
                more(situation, "안전", "before", want)

    # 2026-11-29: the hurried player's way of writing, for every condition either way round with either outcome, and
    # for floor 2's knocks, light, answer and colleague
    for c in ev.CONDITIONS:
        for floor in [f for f in (c["floor"], c["also"]) if f]:
            for state in (c["yes"], c["no"]):
                for predicted in ("피해", "안전"):
                    add(floor, state, predicted, "messy", {"extra": state})
    for situation, want in simple:
        for predicted in ("피해", "안전"):
            add(2, situation, predicted, "messy", want)
    # the two shapes testset_v9_messy still missed: a "don't" with what to do instead, and a question with an aside
    for c in ev.CONDITIONS:
        for floor in [f for f in (c["floor"], c["also"]) if f]:
            for state, other in ((c["yes"], c["no"]), (c["no"], c["yes"])):
                add(floor, state, "피해", "forbid_alt", {"extra": state}, alt="'%s'" % other)
                for predicted in ("피해", "안전"):
                    add(floor, state, predicted, "ask_aside", {"extra": state})

    # a flat alone, with no situation at all
    for floor in (2, 3, 4, 5, 6):
        for predicted in ("피해", "안전"):
            room = "%d%02d" % (floor, random.Random("room%d%s" % (floor, predicted)).randint(1, 9))
            add(floor, "%s호 문 앞에 화물을 둠 (다른 조건은 말하지 않는다)" % room, predicted, "plain", {}, rooms=[room])

    # nothing claimed: the reader should say so
    for floor in (2, 3, 4, 5, 6):
        for n in range(3):
            spec = {"floor": floor, "form": "unclear", "want": {}, "rooms": [], "id": "%d|unclear|%d" % (floor, n),
                    "situation": "", "outcome": ""}
            out.append(spec)
    return out


UNCLEAR_USER = ("배송 탐사 게임의 플레이어가 수첩에 적은 한 줄을 %d개 쓴다. 조건도 결과도 주장하지 않는, 무엇을 말하려는지 알 수 없는 줄이다. "
                "예: 느낌만 적은 줄, 할 일만 적은 줄, 물음, 낱말 한두 개. '~하면 ~한다'는 쓰지 않는다. 한 줄에 하나.")


def scored_sentences():
    seen = set()
    for path in glob.glob(os.path.join(EVAL, "testset_*.json")):
        with io.open(path, encoding="utf-8-sig") as f:
            data = json.load(f)
        for case in data.get("cases", []) if isinstance(data, dict) else []:
            if isinstance(case, dict) and case.get("hypothesis"):
                seen.add(re.sub(r"\s+", "", case["hypothesis"]))
    return seen


def main():
    per_spec = int(sys.argv[1]) if len(sys.argv) > 1 else 6
    limit = int(sys.argv[2]) if len(sys.argv) > 2 else 0
    os.makedirs(DATA, exist_ok=True)
    kept_path, rejected_path, done_path = (os.path.join(DATA, n) for n in ("generated.jsonl", "rejected.jsonl", "done.txt"))

    done = set()
    if os.path.exists(done_path):
        with io.open(done_path, encoding="utf-8") as f:
            done = {line.rstrip("\n") for line in f}
    seen = scored_sentences()
    if os.path.exists(kept_path):
        with io.open(kept_path, encoding="utf-8") as f:
            for line in f:
                seen.add(re.sub(r"\s+", "", json.loads(line)["sentence"]))

    todo = [s for s in specs() if s["id"] not in done]
    random.Random(7).shuffle(todo)  # so a run that is stopped early has a bit of everything
    if limit:
        todo = todo[:limit]
    print("%d specs to do, %d already done" % (len(todo), len(done)), flush=True)

    kept = rejected = 0
    start = time.time()
    for n, spec in enumerate(todo):
        try:
            if spec["form"] == "unclear":
                got = chat(WRITER, WRITER_SYSTEM, UNCLEAR_USER % per_spec, {"type": "object", "properties": {"sentences": {"type": "array", "items": {"type": "string"}}}, "required": ["sentences"]}, 1.0, n)
                sentences = [str(s).strip() for s in got.get("sentences", []) if 2 <= len(str(s).strip()) <= 60]
            else:
                sentences = write(spec, per_spec, n)
        except Exception as e:
            print("writer failed on %s: %s" % (spec["id"], e), flush=True)
            continue

        for sentence in sentences:
            key = re.sub(r"\s+", "", sentence)
            if key in seen:
                continue
            seen.add(key)
            try:
                read = ev.ask({"floor": spec["floor"], "hypothesis": sentence}, 1)
            except Exception as e:
                print("reader failed on %r: %s" % (sentence, e), flush=True)
                continue
            row = {"floor": spec["floor"], "sentence": sentence, "label": read, "spec": spec["id"], "form": spec["form"]}
            ok = matches(spec, read)
            with io.open(kept_path if ok else rejected_path, "a", encoding="utf-8", newline="\n") as f:
                f.write(json.dumps(row, ensure_ascii=False) + "\n")
            kept += ok
            rejected += not ok

        with io.open(done_path, "a", encoding="utf-8", newline="\n") as f:
            f.write(spec["id"] + "\n")
        if (n + 1) % 10 == 0:
            rate = (time.time() - start) / (n + 1)
            print("%d/%d specs, kept %d, rejected %d, %.0f min left" % (n + 1, len(todo), kept, rejected, rate * (len(todo) - n - 1) / 60), flush=True)
    print("finished: kept %d, rejected %d" % (kept, rejected), flush=True)


if __name__ == "__main__":
    main()
