# Runs the hypothesis-review test set against local Ollama models and scores the answers.
# Each run is "model|mode|think": mode = gpu or cpu, think = on, off or none (model without a thinking mode).
param(
    [string[]]$Runs = @(
        "gemma4:e2b-it-q4_K_M|gpu|off",
        "gemma4:e2b-it-q4_K_M|cpu|off",
        "gemma4:e2b-it-q4_K_M|gpu|on",
        "phi4-mini:3.8b-q4_K_M|gpu|none",
        "phi4-mini:3.8b-q4_K_M|cpu|none"
    ),
    [string]$TestSet = "$PSScriptRoot\testset_v1.json",
    [string]$OutDir = "$PSScriptRoot\results",
    [string]$OutFile = "",
    [int]$MaxTokens = 1500
)

$utf8 = New-Object System.Text.UTF8Encoding($false)
$set = [System.IO.File]::ReadAllText($TestSet, $utf8) | ConvertFrom-Json
New-Item -ItemType Directory -Force $OutDir | Out-Null

$validIds = @($set.records | ForEach-Object { $_.id })
$recordText = ($set.records | ForEach-Object { "$($_.kind) $($_.id): $($_.text)" }) -join "`n"

# the model must answer in this shape; Ollama enforces it with a JSON schema
$schema = @{
    type = "object"
    properties = @{
        verdict = @{ type = "string"; enum = @("반례있음", "모순없음", "자료부족", "해석확인필요") }
        contradicting_ids = @{ type = "array"; items = @{ type = "string" } }
        supporting_ids = @{ type = "array"; items = @{ type = "string" } }
        reason = @{ type = "string" }
    }
    required = @("verdict", "contradicting_ids", "supporting_ids", "reason")
}

function Invoke-Ollama([hashtable]$Body) {
    $json = $Body | ConvertTo-Json -Depth 20 -Compress
    $resp = Invoke-WebRequest -Uri "http://localhost:11434/api/chat" -Method Post -UseBasicParsing `
        -ContentType "application/json; charset=utf-8" -Body $utf8.GetBytes($json) -TimeoutSec 900
    return $utf8.GetString($resp.RawContentStream.ToArray()) | ConvertFrom-Json
}

function Get-Processor([string]$Model) {
    # share of the loaded model that sits in VRAM, from /api/ps
    $ps = Invoke-RestMethod -Uri "http://localhost:11434/api/ps" -TimeoutSec 10
    $m = $ps.models | Where-Object { $_.name -eq $Model } | Select-Object -First 1
    if (-not $m) { return "" }
    $total = [math]::Round($m.size / 1GB, 2); $vram = [math]::Round($m.size_vram / 1GB, 2)
    return "loaded ${total}GB, in VRAM ${vram}GB"
}

function Stop-Model([string]$Model) {
    $body = @{ model = $Model; keep_alive = 0 } | ConvertTo-Json -Compress
    try { Invoke-WebRequest -Uri "http://localhost:11434/api/generate" -Method Post -UseBasicParsing -ContentType "application/json" -Body $body -TimeoutSec 60 | Out-Null } catch {}
}

# models sometimes write "OBS O4" instead of "O4"; keep only ids that exist, report the rest as invented
function Split-Ids($Raw) {
    $known = @(); $invented = @()
    foreach ($item in @($Raw)) {
        if (-not $item) { continue }
        $hit = $validIds | Where-Object { $item -match "(^|[^A-Za-z0-9-])$([regex]::Escape($_))($|[^A-Za-z0-9-])" } | Select-Object -First 1
        if ($hit) { $known += $hit } else { $invented += $item }
    }
    return @{ known = @($known | Select-Object -Unique); invented = $invented }
}

# prefilter (testset v2): game code picks the case's floor, splits observations from documents,
# and answers vague or answer-seeking hypotheses itself without calling the model
function Get-RecordText($Case) {
    if (-not $set.prefilter) { return "기록 목록:`n$recordText" }
    $recs = @($set.records | Where-Object { $_.floor -eq $Case.floor })
    $obs = @($recs | Where-Object { $_.kind -eq "OBS" } | ForEach-Object { "$($_.id): $($_.text)" })
    $docs = @($recs | Where-Object { $_.kind -eq "DOC" } | ForEach-Object { "$($_.id): $($_.text)" })
    if (-not $obs) { $obs = @("(없음)") }
    if (-not $docs) { $docs = @("(없음)") }
    return "검토 대상 층: $($Case.floor)층`n`n[관찰 기록 - 플레이어가 직접 겪은 일]`n$($obs -join "`n")`n`n[문서 기록 - 누군가 적은 주장, 틀리거나 위조됐을 수 있음]`n$($docs -join "`n")"
}

function Get-CodeVerdict($Case) {
    if (-not $set.prefilter) { return "" }
    if ($Case.hypothesis -match $set.askPattern) { return "해석확인필요" }
    if ($Case.hypothesis -notmatch $set.conditionPattern) { return "해석확인필요" }
    return ""
}

$stamp = Get-Date -Format "yyyyMMdd_HHmmss"
$outFile = if ($OutFile) { $OutFile } else { Join-Path $OutDir "eval_$stamp.json" }
$all = New-Object System.Collections.ArrayList

# powershell -File passes "a","b" as one string "a,b", so split on commas too
$Runs = @($Runs | ForEach-Object { $_ -split "," } | Where-Object { $_ })

foreach ($run in $Runs) {
    $model, $mode, $think = $run.Split("|")
    $options = @{ temperature = 0; seed = 1; num_ctx = 4096; num_predict = $MaxTokens }
    if ($mode -eq "cpu") { $options.num_gpu = 0 }

    Stop-Model $model
    Start-Sleep -Seconds 2
    $warmBody = @{ model = $model; stream = $false; options = $options; messages = @(@{ role = "user"; content = "준비" }) }
    if ($think -ne "none") { $warmBody.think = ($think -eq "on") }
    $warm = Invoke-Ollama $warmBody
    $loadSec = [math]::Round($warm.load_duration / 1e9, 1)
    $processor = Get-Processor $model

    foreach ($case in $set.cases) {
        $user = "$(Get-RecordText $case)`n`n플레이어 가설: $($case.hypothesis)`n`nJSON으로만 답하라."
        $body = @{
            model = $model; stream = $false; options = $options; format = $schema
            messages = @(@{ role = "system"; content = $set.system }, @{ role = "user"; content = $user })
        }
        if ($think -ne "none") { $body.think = ($think -eq "on") }

        $startedAt = (Get-Date).ToString("o")
        $sw = [System.Diagnostics.Stopwatch]::StartNew()
        $r = $null; $err = ""; $parsed = $null
        $codeVerdict = Get-CodeVerdict $case
        if ($codeVerdict) {
            $parsed = [pscustomobject]@{ verdict = $codeVerdict; contradicting_ids = @(); supporting_ids = @(); reason = "게임 코드가 처리함(대상 불분명 또는 정답 요구)" }
        } else {
            try { $r = Invoke-Ollama $body } catch { $err = $_.ErrorDetails.Message; if (-not $err) { $err = $_.Exception.Message } }
        }
        $sw.Stop()

        if ($r) { try { $parsed = $r.message.content | ConvertFrom-Json } catch { $err = "JSON parse failed" } }

        $verdict = if ($parsed) { $parsed.verdict } else { "" }
        $contra = Split-Ids $(if ($parsed) { $parsed.contradicting_ids })
        $support = Split-Ids $(if ($parsed) { $parsed.supporting_ids })
        $cited = @($contra.known + $support.known)
        $invented = @($contra.invented + $support.invented)

        $verdictOk = $verdict -eq $case.expect
        $keyOk = $true
        if ($case.contradictAny) { $keyOk = @($contra.known | Where-Object { $case.contradictAny -contains $_ }).Count -gt 0 }
        if ($case.forbidIds -and @($cited | Where-Object { $case.forbidIds -contains $_ }).Count -gt 0) { $keyOk = $false }

        $row = [pscustomobject]@{
            model = $model; mode = $mode; think = $think; case = $case.id; type = $case.type
            expect = $case.expect; verdict = $verdict
            verdictOk = $verdictOk; keyOk = $keyOk; inventedIds = ($invented -join ","); error = $err
            pass = ((-not $err) -and $verdictOk -and $keyOk -and $invented.Count -eq 0)
            contradicting = ($contra.known -join ","); supporting = ($support.known -join ",")
            reason = if ($parsed) { $parsed.reason } else { "" }
            wallSec = [math]::Round($sw.Elapsed.TotalSeconds, 2)
            promptSec = if ($r) { [math]::Round($r.prompt_eval_duration / 1e9, 2) } else { 0 }
            genTokens = if ($r) { $r.eval_count } else { 0 }
            genTokPerSec = if ($r -and $r.eval_duration -gt 0) { [math]::Round($r.eval_count / ($r.eval_duration / 1e9), 1) } else { 0 }
            loadSec = $loadSec; processor = $processor
            handledBy = if ($codeVerdict) { "code" } else { "llm" }
            startedAt = $startedAt; endedAt = (Get-Date).ToString("o")
        }
        [void]$all.Add($row)
        Write-Host ("{0,-22} {1,-3} think={2,-4} {3} expect={4,-6} got={5,-6} pass={6} {7}s {8}" -f $model, $mode, $think, $case.id, $case.expect, $verdict, $row.pass, $row.wallSec, $err)

        # save after every case so a crash keeps what was measured
        [System.IO.File]::WriteAllText($outFile, ($all | ConvertTo-Json -Depth 5), $utf8)
    }
    Stop-Model $model
}

Write-Host "saved: $outFile"
