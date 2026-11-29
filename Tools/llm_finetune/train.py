# Teaches a small Gemma 4 to read notebook sentences: a LoRA adapter on the 4-bit model, trained on
# data/generated.jsonl (gen_data.py). Only the answer is learned from; the request is context.
#
#   Saved/llm_finetune/venv/Scripts/python.exe Tools/llm_finetune/train.py [model=google/gemma-4-E2B-it] [epochs=3]
# Environment: FT_BATCH (8), FT_ACCUM (1), FT_LR (2e-4), FT_RANK (16), FT_MAX (0 = every sentence),
# FT_CAP_GB (9.5: the most of the card the run may take before it stops itself).
# Output: Saved/llm_finetune/out/<model name>/ (the adapter, and log.json with the loss per step).
import io
import json
import math
import os
import random
import sys
import time

import torch
from peft import LoraConfig, get_peft_model

import common

ROOT = os.path.dirname(os.path.dirname(common.HERE))
MODEL = sys.argv[1] if len(sys.argv) > 1 else "google/gemma-4-E2B-it"
EPOCHS = int(sys.argv[2]) if len(sys.argv) > 2 else 3
# FT_BATCH sentences at a time, FT_ACCUM of those to a step
BATCH = int(os.environ.get("FT_BATCH", "8"))
ACCUM = int(os.environ.get("FT_ACCUM", "1"))
LR = float(os.environ.get("FT_LR", "2e-4"))
RANK = int(os.environ.get("FT_RANK", "16"))
MAX = int(os.environ.get("FT_MAX", "0"))
CAP_GB = float(os.environ.get("FT_CAP_GB", "9.5"))
# the most tokens (sentences x the longest of them) that go through the model at once
TOKENS = int(os.environ.get("FT_TOKENS", "240"))
EMPTY = os.environ.get("FT_EMPTY", "") == "1"
# a short follow-up run instead of the whole set again: FT_INIT continues from an adapter already trained,
# FT_FORMS (comma list, e.g. "forbid_alt,ask_aside") trains on those forms only, with FT_REPLAY sentences of the
# other forms mixed back in so what the adapter learned before is not lost
INIT = os.environ.get("FT_INIT", "")
FORMS = [f for f in os.environ.get("FT_FORMS", "").split(",") if f]
REPLAY = int(os.environ.get("FT_REPLAY", "0"))
OUT = os.path.join(ROOT, "Saved", "llm_finetune", "out", MODEL.split("/")[-1])


def load_rows():
    rows = []
    with io.open(os.path.join(common.HERE, "data", "generated.jsonl"), encoding="utf-8") as f:
        for line in f:
            rows.append(json.loads(line))
    random.Random(1).shuffle(rows)
    # one in twenty is kept back, to see the loss on sentences the adapter has not been shown
    cut = max(1, len(rows) // 20)
    held, train = rows[:cut], rows[cut:]
    if FORMS:
        wanted = [r for r in train if r.get("form") in FORMS]
        others = [r for r in train if r.get("form") not in FORMS]
        train = wanted + others[:REPLAY]
        random.Random(2).shuffle(train)
        held = [r for r in held if r.get("form") in FORMS] or held
    if MAX:
        train = train[:MAX]
    return train, held


def main():
    os.makedirs(OUT, exist_ok=True)
    # Past the card's own memory the driver borrows ordinary memory instead of refusing, and a run that did so took
    # the whole machine down (11-19). With a ceiling the run stops with an out-of-memory error instead.
    torch.cuda.set_per_process_memory_fraction(min(1.0, CAP_GB * 1e9 / torch.cuda.get_device_properties(0).total_memory))
    tokenizer, model = common.load(MODEL)
    model.config.use_cache = False
    # loading leaves blocks reserved in pieces; E4B could not place its adapters in them (2026-11-28)
    torch.cuda.empty_cache()

    # only the language model's own layers: the towers for pictures and sound are never used here
    targets = sorted({name for name, module in model.named_modules()
                      if isinstance(module, torch.nn.Linear) and name.split(".")[-1] in ("q_proj", "k_proj", "v_proj", "o_proj", "gate_proj", "up_proj", "down_proj")
                      and "vision" not in name and "audio" not in name})
    print("adapting %d layers, e.g. %s" % (len(targets), targets[:2]), flush=True)
    if INIT:
        from peft import PeftModel
        model = PeftModel.from_pretrained(model, INIT, is_trainable=True)
        print("continuing from %s" % INIT, flush=True)
    else:
        model = get_peft_model(model, LoraConfig(r=RANK, lora_alpha=RANK * 2, lora_dropout=0.05, target_modules=targets, task_type="CAUSAL_LM"))
    model.print_trainable_parameters()

    def encode(row):
        chat = [{"role": "user", "content": [{"type": "text", "text": common.request(row["floor"], row["sentence"])}]}]
        prompt = tokenizer.apply_chat_template(chat, tokenize=False, add_generation_prompt=True)
        ask = tokenizer(prompt, add_special_tokens=False)["input_ids"]
        say = tokenizer(common.answer(row["label"]) + "<turn|>", add_special_tokens=False)["input_ids"]
        return ask, say

    train, held = load_rows()
    probe_ask, probe_say = encode(train[0])
    print("%d sentences to learn from, %d kept back" % (len(train), len(held)), flush=True)
    print("a request is about %d tokens and an answer %d" % (len(probe_ask), len(probe_say)), flush=True)
    print(repr(tokenizer.decode(probe_ask + probe_say)), flush=True)

    def batch_of(rows):
        pairs = [encode(r) for r in rows]
        width = max(len(a) + len(s) for a, s in pairs)
        ids = torch.full((len(pairs), width), tokenizer.pad_token_id, dtype=torch.long)
        labels = torch.full((len(pairs), width), -100, dtype=torch.long)
        mask = torch.zeros((len(pairs), width), dtype=torch.long)
        for i, (a, s) in enumerate(pairs):
            n = len(a) + len(s)
            ids[i, :n] = torch.tensor(a + s)
            labels[i, len(a):n] = torch.tensor(s)
            mask[i, :n] = 1
        return ids.cuda(), mask.cuda(), labels.cuda()

    def answer_loss(ids, mask, labels):
        # the vocabulary is 262k words, so scores for every position of a 424-token request took 0.5 GB at once and
        # E4B ran out on the first step (11-29). Only the positions that predict the answer get scored.
        width = ids.shape[1]
        first = int((labels != -100).float().argmax(dim=1).min().item())
        keep = width - first + 1
        logits = model(input_ids=ids, attention_mask=mask, logits_to_keep=keep).logits
        logits = logits[:, :-1].float()
        target = labels[:, first:]
        return torch.nn.functional.cross_entropy(logits.reshape(-1, logits.shape[-1]), target.reshape(-1), ignore_index=-100)

    def held_loss():
        model.eval()
        total, count = 0.0, 0
        # one sentence at a time: a batch of eight long ones ran out of memory on the logits (2026-11-28)
        torch.cuda.empty_cache()
        with torch.no_grad():
            for row in held:
                ids, mask, labels = batch_of([row])
                with torch.autocast("cuda", dtype=torch.bfloat16):
                    total += answer_loss(ids, mask, labels).item()
                count += 1
        model.train()
        return total / max(1, count)

    params = [p for p in model.parameters() if p.requires_grad]
    optimizer = torch.optim.AdamW(params, lr=LR, weight_decay=0.0)
    steps = EPOCHS * math.ceil(len(train) / (BATCH * ACCUM))
    warm = max(1, steps // 20)
    schedule = torch.optim.lr_scheduler.LambdaLR(optimizer, lambda s: min(1.0, (s + 1) / warm) * max(0.0, 1.0 - s / steps))

    log, step, seen, start = [], 0, 0, time.time()
    model.train()
    for epoch in range(EPOCHS):
        random.Random(epoch).shuffle(train)
        for i in range(0, len(train), BATCH):
            rows = train[i:i + BATCH]
            # memory grows with the tokens sent at once (about 2.3 GB a sentence of 110), so a batch with a long
            # sentence in it goes through one sentence at a time; the step it adds up to is the same
            width = max(sum(len(part) for part in encode(r)) for r in rows)
            groups = [rows] if width * len(rows) <= TOKENS else [[r] for r in rows]
            loss = 0.0
            for group in groups:
                ids, mask, labels = batch_of(group)
                with torch.autocast("cuda", dtype=torch.bfloat16):
                    part = answer_loss(ids, mask, labels) * len(group) / len(rows)
                (part / ACCUM).backward()
                loss = loss + part.detach()
                # FT_EMPTY=1: hand back the cached blocks after every sentence. Slower, but on Windows the allocator cannot grow
                # its segments, and E4B ran out with half the cap held free in pieces too small to use (2026-11-20)
                if EMPTY:
                    torch.cuda.empty_cache()
            seen += 1
            if seen % ACCUM:
                continue
            torch.nn.utils.clip_grad_norm_(params, 1.0)
            optimizer.step()
            schedule.step()
            optimizer.zero_grad(set_to_none=True)
            step += 1
            log.append({"step": step, "loss": round(loss.item(), 4)})
            if step % 25 == 0 or step <= 3:
                print("step %d/%d loss %.4f  %.1f min in, %.2f GB" % (step, steps, loss.item(), (time.time() - start) / 60, torch.cuda.max_memory_allocated() / 1e9), flush=True)
        model.save_pretrained(OUT)
        log.append({"step": step, "epoch": epoch + 1, "held_loss": round(held_loss(), 4)})
        print("epoch %d done, loss on the sentences kept back %.4f" % (epoch + 1, log[-1]["held_loss"]), flush=True)
        model.save_pretrained(OUT)
        with io.open(os.path.join(OUT, "log.json"), "w", encoding="utf-8") as f:
            json.dump({"model": MODEL, "epochs": EPOCHS, "batch": BATCH * ACCUM, "lr": LR, "rank": RANK, "sentences": len(train), "minutes": round((time.time() - start) / 60, 1),
                       "peak_gb": round(torch.cuda.max_memory_allocated() / 1e9, 2), "steps": log}, f, ensure_ascii=False, indent=1)
    print("saved: %s" % OUT, flush=True)


if __name__ == "__main__":
    main()
