# Scores the notebook reader on the game's backend (llama-server + the tuned E4B, 11-29) over the 503 sentences the
# game model was scored on (13 sets) and the 100 messy player sentences, with seed 1 (temperature 0: the seeds gave the same answers, 11-29). Runs on its own, outside
# Claude Code; sends a Discord message at the end. Summary: Saved\llm_eval_llama_summary_<model>.txt
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools\llm_eval\run_llama_eval.ps1 [-Seeds 1] [-Only testset_v9_messy.json]
param(
    [string]$Seeds = "1",
    [string]$Model = "gemma-4-E4B-it-tuned-run2-Q4_K_M.gguf",
    [int]$Port = 8095,
    # only these sets (comma list), e.g. testset_v9_messy.json; all of them when empty
    [string]$Only = "",
    # sentences at a time: llama-server gets as many slots (-np) and context for each; 1 is how the 11-29 scores were taken
    [int]$Jobs = 1,
    # added to the log and summary names, e.g. "_jobs4"
    [string]$Tag2 = ""
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Here = $PSScriptRoot
$Python = "C:\Users\c9606\AppData\Local\Programs\Python\Python312\python.exe"
$Server = Join-Path $Root "Saved\llm_server\vulkan\llama-server.exe"
$Gguf = Join-Path $Root "Saved\llm_server\models\$Model"
$Name = [IO.Path]::GetFileNameWithoutExtension($Model)
# a run of only some sets keeps its own log and summary, beside the whole run's
$Tag = $(if ($Only) { "_" + [IO.Path]::GetFileNameWithoutExtension($Only.Split(",")[0]) } else { "" }) + $Tag2
$Log = Join-Path $Root "Saved\llm_eval_llama_$Name$Tag.log"
$Summary = Join-Path $Root "Saved\llm_eval_llama_summary_$Name$Tag.txt"
$Sets = @("testset_v4.json", "testset_v5.json", "testset_v5_validation.json", "testset_v5_holdout.json", "testset_v5_holdout2.json",
    "testset_v5_1117.json", "testset_v5_1118.json", "testset_v5_1118b.json", "testset_v5_1118c.json", "testset_v5_1119.json",
    "testset_v6_floors789.json", "testset_v7_sides.json", "testset_v8_floor10.json", "testset_v9_messy.json")

if ($Only) { $Sets = $Only.Split(",") }
"llama eval started $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss'), seeds $Seeds, $Model" | Set-Content $Log -Encoding utf8
$Started = Get-Date
$Proc = Start-Process $Server -PassThru -WindowStyle Hidden -ArgumentList "-m `"$Gguf`" -ngl 99 -c $(4096 * $Jobs) -np $Jobs --host 127.0.0.1 --port $Port"
try {
    $Ready = $false
    for ($i = 0; $i -lt 240 -and -not $Ready; $i++) {
        Start-Sleep -Milliseconds 500
        try { $Ready = (Invoke-WebRequest "http://127.0.0.1:$Port/health" -UseBasicParsing -TimeoutSec 2).StatusCode -eq 200 } catch {}
    }
    if (-not $Ready) { throw "llama-server did not come up on $Port" }

    $env:V5_BACKEND = "llama"
    $env:V5_LLAMA_URL = "http://127.0.0.1:$Port/v1/chat/completions"
    $env:PYTHONIOENCODING = "utf-8"
    $env:V5_JOBS = "$Jobs"
    foreach ($Set in $Sets) {
        "== $Set $(Get-Date -Format 'HH:mm:ss')" | Add-Content $Log -Encoding utf8
        & $Python -I (Join-Path $Here "run_eval_v5.py") $Set $Seeds 2>&1 | Add-Content $Log -Encoding utf8
    }
}
finally {
    if ($Proc -and -not $Proc.HasExited) { Stop-Process -Id $Proc.Id -Force }
}

# per set and seed: sentences with every slot right, from the result files this run wrote
$Code = @"
import glob, io, json, os, sys, time
here, since, out = sys.argv[1], float(sys.argv[2]), sys.argv[3]
files = [f for f in glob.glob(os.path.join(here, 'results', 'v5_llama_*.json')) if os.path.getmtime(f) >= since]
lines, total = [], {}
for f in sorted(files):
    rows = json.load(io.open(f, encoding='utf-8'))
    name = os.path.basename(f)[len('v5_llama_'):-len('_YYYYmmdd_HHMMSS.json')]
    seeds = sorted({r['seed'] for r in rows})
    per = []
    for s in seeds:
        part = [r for r in rows if r['seed'] == s]
        ok = sum(r['ok'] for r in part)
        per.append('%d/%d' % (ok, len(part)))
        if name != 'testset_v9_messy':
            total.setdefault(s, [0, 0]); total[s][0] += ok; total[s][1] += len(part)
    secs = sorted(r['sec'] for r in rows)
    lines.append('%-28s %s   median %.2fs' % (name, '  '.join(per), secs[len(secs) // 2] if secs else 0))
lines.append('13 sets (the 503): ' + '  '.join('seed %d %d/%d' % (s, t[0], t[1]) for s, t in sorted(total.items())))
io.open(out, 'w', encoding='utf-8').write('\n'.join(lines) + '\n')
print('\n'.join(lines))
"@
$Since = [DateTimeOffset]::new($Started).ToUnixTimeSeconds()
$Code | & $Python -I - $Here $Since $Summary 2>&1 | Add-Content $Log -Encoding utf8
"finished $(Get-Date -Format 'yyyy-MM-dd HH:mm:ss') ($([int]((Get-Date) - $Started).TotalMinutes) min)" | Add-Content $Log -Encoding utf8

$Last = (Get-Content $Summary -Encoding utf8 | Select-Object -Last 1)
& (Join-Path $Root "Tools\Send-Discord.ps1") "llama-server 재측정 끝 ($Name): $Last"
