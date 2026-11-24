# What a trained reader is asked, and what it answers. Training and scoring both build the request here, so the two
# cannot drift apart.
#
# The request is one user turn and nothing else: no system turn, so the tokens are the same whether the chat template is
# Hugging Face's or the local server's. It is short on purpose. The game's present request carries a page of rules and
# examples for a model that was never taught the task; a model that was taught needs only the floor, the choices for
# "extra" on that floor, and the sentence.
import io
import json
import os

HERE = os.path.dirname(os.path.abspath(__file__))
EVAL = os.path.join(os.path.dirname(HERE), "llm_eval")
UNKNOWN = "모름"
KEYS = ["type", "rooms", "knock", "light", "answer", "gaze", "predicted", "extra", "keywords"]

with io.open(os.path.join(EVAL, "conditions.json"), encoding="utf-8-sig") as f:
    CONDITIONS = json.load(f)


def on_floor(floor):
    return [c for c in CONDITIONS if floor in (c["floor"], c["also"])]


def extra_choices(floor):
    return ["없음"] + [label for c in on_floor(floor) for label in (c["yes"], c["no"])]


def request(floor, sentence):
    return ("가설 문장을 칸으로 옮겨 JSON으로만 답한다.\n"
            "extra는 다음 중 하나: %s\n"
            "검토 대상 층: %d층\n"
            "가설: %s") % (" | ".join(extra_choices(floor)), floor, sentence)


def answer(label):
    """The label as the model is to write it: the nine keys in a fixed order, compact."""
    return json.dumps({k: label[k] for k in KEYS}, ensure_ascii=False, separators=(",", ":"))


def parse(text):
    """What the model wrote, as a label; None when it is not one."""
    start, end = text.find("{"), text.rfind("}")
    if start < 0 or end <= start:
        return None
    try:
        got = json.loads(text[start:end + 1])
    except ValueError:
        return None
    if not isinstance(got, dict) or any(k not in got for k in KEYS[:-1]):
        return None
    got.setdefault("keywords", [])
    if not isinstance(got["rooms"], list) or not isinstance(got["knock"], int):
        return None
    return got


def load(model_id):
    """The tokenizer and the 4-bit model, with the one table that needs no graphics card kept off it.

    Gemma 4's small models carry a second word table, one row per word per layer: 4.7 GB of the 6.7 GB the 4-bit E2B
    takes, and it is only ever looked up in. Left on the card it filled a 12 GB card before a single step. It is kept
    in ordinary memory, and the rows a sentence needs are sent over when they are looked up.
    """
    import torch
    from transformers import AutoModelForMultimodalLM, AutoTokenizer, BitsAndBytesConfig

    # the tokenizer alone: the processor also wants the picture libraries, and no picture is ever sent
    tokenizer = AutoTokenizer.from_pretrained(model_id)
    model = AutoModelForMultimodalLM.from_pretrained(
        model_id, device_map={"": 0},
        quantization_config=BitsAndBytesConfig(load_in_4bit=True, bnb_4bit_quant_type="nf4", bnb_4bit_use_double_quant=True, bnb_4bit_compute_dtype=torch.bfloat16))

    class LookedUpOffCard(torch.nn.Module):
        def __init__(self, inner):
            super().__init__()
            self.inner = inner.to("cpu")

        def forward(self, ids, *args, **kwargs):
            return self.inner(ids.to("cpu"), *args, **kwargs).to(ids.device)

        def __getattr__(self, name):
            try:
                return super().__getattr__(name)
            except AttributeError:
                return getattr(super().__getattr__("inner"), name)

    text = model.model.language_model
    if hasattr(text, "embed_tokens_per_layer"):
        text.embed_tokens_per_layer = LookedUpOffCard(text.embed_tokens_per_layer)
        torch.cuda.empty_cache()
    for p in model.parameters():
        p.requires_grad_(False)
    print("model on the card: %.2f GB" % (torch.cuda.memory_allocated() / 1e9), flush=True)
    return tokenizer, model
