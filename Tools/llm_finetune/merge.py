"""Merge a LoRA adapter from train.py into its base model and save a plain HF model for GGUF conversion.

usage: python merge.py <base id> <adapter dir> <out dir>
Runs on the CPU in bf16 (the 4-bit training copy is not used, so the merge is exact).
"""
import glob
import os
import shutil
import sys

import torch
from peft import PeftModel
from huggingface_hub import snapshot_download
from transformers import AutoModelForMultimodalLM

base_id, adapter_dir, out_dir = sys.argv[1:4]
if not glob.glob(os.path.join(out_dir, "*.safetensors")):
    model = AutoModelForMultimodalLM.from_pretrained(base_id, torch_dtype=torch.bfloat16, device_map="cpu", low_cpu_mem_usage=True)
    model = PeftModel.from_pretrained(model, adapter_dir)
    model = model.merge_and_unload()
    model.save_pretrained(out_dir, safe_serialization=True, max_shard_size="4GB")
# tokenizer, chat template and processor settings as they came from the base (the processor class needs Pillow, which the venv lacks)
snap = snapshot_download(base_id, local_files_only=True)
for f in os.listdir(snap):
    if not f.endswith(".safetensors") and not f.endswith(".index.json") and f != "config.json":
        shutil.copy(os.path.join(snap, f), os.path.join(out_dir, f))
print("merged:", out_dir)
