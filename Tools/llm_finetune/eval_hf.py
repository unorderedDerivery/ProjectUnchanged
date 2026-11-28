# Scores a trained reader on the sentences the prompt work was scored on (Tools/llm_eval/testset_*.json), the same
# way run_eval_v5.py scores the game's request: the same two fix-ups after reading, the same slot-by-slot comparison.
# None of these sentences is in the training data.
#
#   Saved/llm_finetune/venv/Scripts/python.exe Tools/llm_finetune/eval_hf.py [model=google/gemma-4-E2B-it] [adapter dir, or "none"]
# Output: Saved/llm_finetune/out/<model name>/eval.json and a table on the screen.
import glob
import io
import json
import os
import sys
import time

import torch
from peft import PeftModel

import common

sys.path.insert(0, common.EVAL)
import run_eval_v5 as ev  # noqa: E402  the scoring, and the words that let "safe" stand

ROOT = os.path.dirname(os.path.dirname(common.HERE))
MODEL = sys.argv[1] if len(sys.argv) > 1 else "google/gemma-4-E2B-it"
OUT = os.path.join(ROOT, "Saved", "llm_finetune", "out", MODEL.split("/")[-1])
ADAPTER = sys.argv[2] if len(sys.argv) > 2 else OUT
SETS = ["testset_v5.json", "testset_v5_validation.json", "testset_v5_holdout.json", "testset_v5_holdout2.json", "testset_v5_1117.json",
        "testset_v5_1118.json", "testset_v5_1118b.json", "testset_v5_1118c.json", "testset_v5_1119.json", "testset_v4.json",
        "testset_v6_floors789.json", "testset_v7_sides.json", "testset_v8_floor10.json"]
# a third argument scores only those sets (comma between them) and writes eval_<first set>.json, leaving eval.json alone
ONLY = [s for s in (sys.argv[3].split(",") if len(sys.argv) > 3 else []) if s]
if ONLY:
    SETS = ONLY


def fix_up(case, got):
    # as the game does after parsing (see run_eval_v5.ask)
    if any(got["extra"] in (c["yes"], c["no"]) for c in ev.CONDITIONS):
        got["light"] = ev.UNKNOWN
        got["answer"] = ev.UNKNOWN
    if got["predicted"] == "안전" and not any(w in case["hypothesis"] + " " for w in ev.SAFE_WORDS):
        got["predicted"] = ev.UNKNOWN
    return got


def verdict_wrong(case, wrong):
    """Slots that can change the verdict: a wrong "type" does not when the sentence predicts harm (the judge only reads it for safe)."""
    return [w for w in wrong if not (w == "type" and case.get("predicted") == "피해")]


def main():
    tokenizer, model = common.load(MODEL)
    if ADAPTER != "none":
        model = PeftModel.from_pretrained(model, ADAPTER)
    model.eval()
    end = tokenizer.convert_tokens_to_ids("<turn|>")

    rows, table = [], []
    for name in SETS:
        with io.open(os.path.join(common.EVAL, name), encoding="utf-8-sig") as f:
            cases = json.load(f)["cases"]
        slots_ok = verdict_ok = 0
        for case in cases:
            chat = [{"role": "user", "content": [{"type": "text", "text": common.request(case["floor"], case["hypothesis"])}]}]
            prompt = tokenizer.apply_chat_template(chat, tokenize=False, add_generation_prompt=True)
            ids = tokenizer(prompt, add_special_tokens=False, return_tensors="pt").to("cuda")
            start = time.time()
            with torch.no_grad():
                out = model.generate(**ids, max_new_tokens=160, do_sample=False, eos_token_id=[end, tokenizer.eos_token_id], pad_token_id=tokenizer.pad_token_id)
            text = tokenizer.decode(out[0, ids["input_ids"].shape[1]:], skip_special_tokens=True)
            got = common.parse(text)
            if got is None or got["extra"] not in common.extra_choices(case["floor"]):
                wrong = ["error"]
            else:
                wrong = ev.wrong_slots(case, fix_up(case, got))
            slots_ok += not wrong
            verdict_ok += not verdict_wrong(case, wrong)
            rows.append({"set": name, "id": case["id"], "floor": case["floor"], "hypothesis": case["hypothesis"], "ok": not wrong, "wrong": ",".join(wrong),
                         "text": text, "sec": round(time.time() - start, 2)})
        table.append((name, len(cases), slots_ok, verdict_ok))
        print("%-32s %3d  slots %3d  verdict %3d" % table[-1], flush=True)

    total = [sum(t[i] for t in table) for i in (1, 2, 3)]
    apart = [t for t in table if t[0] != "testset_v5.json" and t[0] != "testset_v4.json"]
    print("%-32s %3d  slots %3d  verdict %3d" % ("all", *total))
    print("%-32s %3d  slots %3d  verdict %3d" % ("all but v4 and 1119 (floors 3-6)", *[sum(t[i] for t in table if t[0] not in ("testset_v4.json", "testset_v5_1119.json")) for i in (1, 2, 3)]))
    times = sorted(r["sec"] for r in rows)
    print("median %.2fs a sentence (4-bit, through transformers: not the game's speed)" % times[len(times) // 2])
    for r in rows:
        if not r["ok"]:
            print("  miss %s %s [%s] %s -> %s" % (r["set"].replace("testset_", "").replace(".json", ""), r["id"], r["wrong"], r["hypothesis"], r["text"][:110]))

    os.makedirs(OUT, exist_ok=True)
    name = "eval_base.json" if ADAPTER == "none" else "eval.json"
    if ONLY:
        name = name.replace(".json", "_%s.json" % ONLY[0].replace("testset_", "").replace(".json", ""))
    with io.open(os.path.join(OUT, name), "w", encoding="utf-8") as f:
        json.dump({"model": MODEL, "adapter": ADAPTER, "table": table, "rows": rows}, f, ensure_ascii=False, indent=1)
    print("saved: %s" % os.path.join(OUT, name))


if __name__ == "__main__":
    main()
