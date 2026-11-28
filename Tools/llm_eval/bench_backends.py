# Before/after of the notebook reader's backend, on the same PC and the same 60 sentences (testset_v5.json, floors 3-6):
#   before: Ollama + stock Gemma 4 E4B (what the game uses in development)
#   after:  llama-server (llama.cpp, Vulkan) + the LoRA-tuned E4B, Q4_K_M GGUF (the shipping plan)
# Same request as the game (run_eval_v5.py's prompt and schema), temperature 0, one seed. Reports accuracy, the median
# and worst seconds per sentence, and the GPU memory the backend added (nvidia-smi, whole card, before vs loaded).
#   python -I Tools/llm_eval/bench_backends.py ollama|llama [out.json]
import io
import json
import os
import statistics
import subprocess
import sys
import time
import urllib.request

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import run_eval_v5 as v5  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
SERVER = os.path.join(ROOT, "Saved", "llm_server", "vulkan", "llama-server.exe")
# BENCH_GGUF=<file name in Saved/llm_server/models> measures another GGUF
GGUF = os.path.join(ROOT, "Saved", "llm_server", "models", os.environ.get("BENCH_GGUF", "gemma-4-E4B-it-tuned-Q4_K_M.gguf"))
PORT = 8093


def gpu_used_mib():
    out = subprocess.run(["nvidia-smi", "--query-gpu=memory.used", "--format=csv,noheader,nounits"], capture_output=True, text=True).stdout
    return int(out.strip().splitlines()[0])


def post(url, body):
    req = urllib.request.Request(url, data=json.dumps(body, ensure_ascii=False).encode("utf-8"), headers={"Content-Type": "application/json; charset=utf-8"})
    with urllib.request.urlopen(req, timeout=300) as resp:
        return json.loads(resp.read().decode("utf-8"))


def messages(case):
    return [{"role": "system", "content": v5.SYSTEM + v5.extra_prompt(case["floor"])},
            {"role": "user", "content": "검토 대상 층: %d층\n가설: %s\n\nJSON으로만 답하라." % (case["floor"], case["hypothesis"])}]


def ask_ollama(case):
    body = {"model": "gemma4:e4b-it-q4_K_M", "stream": False, "think": False, "keep_alive": "10m", "format": v5.schema(case["floor"]),
            "options": {"temperature": 0, "seed": 1, "num_ctx": 4096, "num_predict": 1500}, "messages": messages(case)}
    return json.loads(post("http://127.0.0.1:11434/api/chat", body)["message"]["content"])


def ask_llama(case):
    body = {"messages": messages(case), "temperature": 0, "seed": 1, "max_tokens": 1500, "json_schema": v5.schema(case["floor"]),
            "chat_template_kwargs": {"enable_thinking": False}}
    return json.loads(post("http://127.0.0.1:%d/v1/chat/completions" % PORT, body)["choices"][0]["message"]["content"])


def after_parse(case, got):
    # what the game does after parsing (run_eval_v5.ask)
    if any(got["extra"] in (c["yes"], c["no"]) for c in v5.CONDITIONS):
        got["light"] = v5.UNKNOWN
        got["answer"] = v5.UNKNOWN
    if got["predicted"] == "안전" and not any(w in case["hypothesis"] + " " for w in v5.SAFE_WORDS):
        got["predicted"] = v5.UNKNOWN
    return got


def main():
    backend = sys.argv[1]
    out = sys.argv[2] if len(sys.argv) > 2 else os.path.join(ROOT, "Saved", "bench_%s.json" % backend)
    cases = v5.read_json("testset_v5.json")["cases"]
    sys.stdout = io.TextIOWrapper(sys.stdout.buffer, encoding="utf-8")

    idle = gpu_used_mib()
    server = None
    start = time.time()
    if backend == "ollama":
        subprocess.run(["ollama", "stop", "gemma4:e4b-it-q4_K_M"], capture_output=True)
        time.sleep(3)
        idle = gpu_used_mib()
        ask = ask_ollama
        ask(cases[0])  # loads the model
    else:
        server = subprocess.Popen([SERVER, "-m", GGUF, "-ngl", "99", "-c", "4096", "-np", "1", "--host", "127.0.0.1", "--port", str(PORT)],
                                  stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
        for _ in range(240):
            try:
                urllib.request.urlopen("http://127.0.0.1:%d/health" % PORT, timeout=1)
                break
            except Exception:
                time.sleep(0.5)
        ask = ask_llama
        ask(cases[0])
    load_sec = time.time() - start
    loaded = gpu_used_mib()

    rows, peak = [], loaded
    for case in cases:
        t = time.time()
        try:
            got = after_parse(case, ask(case))
            wrong = v5.wrong_slots(case, got)
        except Exception as e:
            got, wrong = None, ["error: %s" % e]
        rows.append({"id": case["id"], "floor": case["floor"], "hypothesis": case["hypothesis"], "ok": not wrong, "wrong": wrong, "got": got,
                     "sec": round(time.time() - t, 3)})
        peak = max(peak, gpu_used_mib())

    if server:
        server.terminate()
    else:
        subprocess.run(["ollama", "stop", "gemma4:e4b-it-q4_K_M"], capture_output=True)

    secs = [r["sec"] for r in rows]
    summary = {"backend": backend, "sentences": len(rows), "correct": sum(r["ok"] for r in rows), "median_sec": round(statistics.median(secs), 3),
               "mean_sec": round(statistics.mean(secs), 3), "max_sec": round(max(secs), 3), "load_sec": round(load_sec, 1),
               "gpu_idle_mib": idle, "gpu_loaded_mib": loaded, "gpu_peak_mib": peak, "added_mib": peak - idle,
               "measured_at": time.strftime("%Y-%m-%d %H:%M:%S")}
    with io.open(out, "w", encoding="utf-8", newline="\n") as f:
        json.dump({"summary": summary, "rows": rows}, f, ensure_ascii=False, indent=1)
    print(json.dumps(summary, ensure_ascii=False))


if __name__ == "__main__":
    main()
