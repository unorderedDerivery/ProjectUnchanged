# Merge the tuned LoRA adapters into their base models and make Q4_K_M GGUF files for llama-server.
# usage: powershell -File Tools\llm_finetune\to_gguf.ps1 [E4B|E2B ...]
# needs: Saved\llm_finetune\venv (training venv), Saved\llm_server\src\llama.cpp-b12531 (source of the server build), Saved\llm_server\vulkan\llama-quantize.exe
param([string[]]$Which = @('E4B', 'E2B'))
$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$ft = "$root\Saved\llm_finetune"
$py = "$ft\venv\Scripts\python.exe"
$src = "$root\Saved\llm_server\src\llama.cpp-b12531"
$quant = "$root\Saved\llm_server\vulkan\llama-quantize.exe"
$models = "$root\Saved\llm_server\models"
New-Item -ItemType Directory -Force $models | Out-Null
$env:HF_HOME = "$ft\hf"
$env:PYTHONIOENCODING = 'utf-8'

& $py -m pip install -q "$src\gguf-py"
if ($LASTEXITCODE -ne 0) { throw 'gguf install failed' }

foreach ($w in $Which) {
    $id = "google/gemma-4-$w-it"
    $adapter = "$ft\out\gemma-4-$w-it"
    $merged = "$ft\merged\gemma-4-$w-it"
    $f16 = "$models\gemma-4-$w-it-tuned-bf16.gguf"
    $q4 = "$models\gemma-4-$w-it-tuned-Q4_K_M.gguf"
    "== $w merge"
    & $py -X utf8 "$PSScriptRoot\merge.py" $id $adapter $merged
    if ($LASTEXITCODE -ne 0) { throw "$w merge failed" }
    "== $w convert"
    & $py -X utf8 "$src\convert_hf_to_gguf.py" $merged --outtype bf16 --outfile $f16
    if ($LASTEXITCODE -ne 0) { throw "$w convert failed" }
    "== $w quantize"
    & $quant $f16 $q4 Q4_K_M
    if ($LASTEXITCODE -ne 0) { throw "$w quantize failed" }
    Remove-Item $f16
    Remove-Item -Recurse $merged
    "== $w done: $q4 $([int]((Get-Item $q4).Length/1MB)) MB"
}
