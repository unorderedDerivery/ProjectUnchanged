# v3: the model only turns the hypothesis into condition slots; game code finds counterexamples
# in the structured observations; then the model writes a short explanation of the code's verdict.
# Each run is "model|mode|think": mode = gpu or cpu, think = on, off or none. think applies to the parse step only.
param(
    [string[]]$Runs = @(
        "gemma4:e2b-it-q4_K_M|gpu|on",
        "gemma4:e2b-it-q4_K_M|gpu|off",
        "gemma4:e2b-it-q4_K_M|cpu|off",
        "gemma4:e2b-it-q4_K_M|cpu|on"
    ),
    [string]$TestSet = "$PSScriptRoot\testset_v3.json",
    [string]$OutDir = "$PSScriptRoot\results",
    [string]$OutFile = "",
    [int]$MaxTokens = 1500
)

$utf8 = New-Object System.Text.UTF8Encoding($false)
$set = [System.IO.File]::ReadAllText($TestSet, $utf8) | ConvertFrom-Json
New-Item -ItemType Directory -Force $OutDir | Out-Null
$Runs = @($Runs | ForEach-Object { $_ -split "," } | Where-Object { $_ })

$unknown = "모름"
$parseSchema = @{
    type = "object"
    properties = @{
        type = @{ type = "string"; enum = @("조건결과", "필수조건", "불분명") }
        rooms = @{ type = "array"; items = @{ type = "string" } }
        knock = @{ type = "integer" }
        light = @{ type = "string"; enum = @("있음", "없음", $unknown) }
        answer = @{ type = "string"; enum = @("없음", "계속", "그침", $unknown) }
        gaze = @{ type = "string"; enum = @("있음", "없음", $unknown) }
        predicted = @{ type = "string"; enum = @("안전", "피해", $unknown) }
    }
    required = @("type", "rooms", "knock", "light", "answer", "gaze", "predicted")
}

function Invoke-Ollama([hashtable]$Body) {
    $json = $Body | ConvertTo-Json -Depth 20 -Compress
    $resp = Invoke-WebRequest -Uri "http://localhost:11434/api/chat" -Method Post -UseBasicParsing `
        -ContentType "application/json; charset=utf-8" -Body $utf8.GetBytes($json) -TimeoutSec 900
    return $utf8.GetString($resp.RawContentStream.ToArray()) | ConvertFrom-Json
}

function Stop-Model([string]$Model) {
    $body = @{ model = $Model; keep_alive = 0 } | ConvertTo-Json -Compress
    try { Invoke-WebRequest -Uri "http://localhost:11434/api/generate" -Method Post -UseBasicParsing -ContentType "application/json" -Body $body -TimeoutSec 60 | Out-Null } catch {}
}

# an observation matches when every slot the hypothesis mentions has the same value
function Test-Condition($Obs, $P) {
    if ($P.knock -ge 0 -and $Obs.knock -ne $P.knock) { return $false }
    foreach ($k in "light", "answer", "gaze") {
        if ($P.$k -ne $unknown -and $Obs.$k -ne $P.$k) { return $false }
    }
    return $true
}

# the game's verdict: same-floor observations only, rooms narrow the scope
function Get-Judgement($Case, $P) {
    $none = @{ verdict = "해석확인필요"; counter = @(); support = @() }
    $hasCondition = ($P.knock -ge 0) -or (@("light", "answer", "gaze") | Where-Object { $P.$_ -ne $unknown })
    if ($P.type -eq "불분명" -or $P.predicted -eq $unknown -or -not $hasCondition) { return $none }

    # clean up slot values the model sometimes fills wrongly:
    # floors written as rooms ("2층") are dropped, and "required to be harmed" reads as a plain condition
    $type = $P.type
    if ($type -eq "필수조건" -and $P.predicted -eq "피해") { $type = "조건결과" }

    $scope = @($set.observations | Where-Object { $_.floor -eq $Case.floor })
    $rooms = @($P.rooms | Where-Object { $_ -match "^\s*\d{3}\s*호?\s*$" } | ForEach-Object { ($_ -replace "[^0-9]", "") })
    if ($rooms) { $scope = @($scope | Where-Object { $rooms -contains $_.room }) }

    $counter = @(); $support = @()
    foreach ($o in $scope) {
        $met = Test-Condition $o $P
        if ($met) {
            if ($o.result -eq $P.predicted) { $support += $o.id } else { $counter += $o.id }
        } elseif ($type -eq "필수조건") {
            # "only safe if X": skipping X and still being safe breaks the claim
            if ($o.result -eq "안전") { $counter += $o.id } else { $support += $o.id }
        }
    }
    $verdict = if ($counter) { "반례있음" } elseif ($support) { "모순없음" } else { "자료부족" }
    return @{ verdict = $verdict; counter = $counter; support = $support }
}

$stamp = Get-Date -Format "yyyyMMdd_HHmmss"
$outFile = if ($OutFile) { $OutFile } else { Join-Path $OutDir "eval_${stamp}_v3.json" }
$all = New-Object System.Collections.ArrayList
$allIds = @($set.observations | ForEach-Object { $_.id })

foreach ($run in $Runs) {
    $model, $mode, $think = $run.Split("|")
    $options = @{ temperature = 0; seed = 1; num_ctx = 4096; num_predict = $MaxTokens }
    if ($mode -eq "cpu") { $options.num_gpu = 0 }

    Stop-Model $model
    Start-Sleep -Seconds 2
    $warm = @{ model = $model; stream = $false; options = $options; messages = @(@{ role = "user"; content = "준비" }) }
    if ($think -ne "none") { $warm.think = $false }
    [void](Invoke-Ollama $warm)

    foreach ($case in $set.cases) {
        $startedAt = (Get-Date).ToString("o")
        $sw = [System.Diagnostics.Stopwatch]::StartNew()
        $err = ""; $p = $null; $handledBy = "llm"; $parseSec = 0; $explainSec = 0; $tokens = 0
        $j = @{ verdict = "해석확인필요"; counter = @(); support = @() }
        $explain = ""

        # same pre-check as v2: answer-seeking or condition-free sentences never reach the model
        if ($case.hypothesis -match $set.askPattern -or $case.hypothesis -notmatch $set.conditionPattern) {
            $handledBy = "code"
            $explain = "어떤 조건을 말하는지 알 수 없습니다. 층, 호실, 노크·불빛·대답 같은 조건을 넣어 다시 적어 주세요."
        } else {
            try {
                $body = @{
                    model = $model; stream = $false; options = $options; format = $parseSchema
                    messages = @(
                        @{ role = "system"; content = $set.parseSystem },
                        @{ role = "user"; content = "검토 대상 층: $($case.floor)층`n가설: $($case.hypothesis)`n`nJSON으로만 답하라." }
                    )
                }
                if ($think -ne "none") { $body.think = ($think -eq "on") }
                $r = Invoke-Ollama $body
                $parseSec = [math]::Round($sw.Elapsed.TotalSeconds, 2)
                $tokens += $r.eval_count
                $p = $r.message.content | ConvertFrom-Json
                $j = Get-Judgement $case $p

                $cited = @($j.counter + $j.support)
                $lines = @($set.observations | Where-Object { $cited -contains $_.id } | ForEach-Object {
                    $role = if ($j.counter -contains $_.id) { "반례" } else { "근거" }
                    "$($_.id) ($role): $($_.text)"
                })
                if (-not $lines) { $lines = @("(해당 조건의 관찰 기록 없음)") }
                $eBody = @{
                    model = $model; stream = $false; options = $options
                    messages = @(
                        @{ role = "system"; content = $set.explainSystem },
                        @{ role = "user"; content = "가설: $($case.hypothesis)`n게임 판정: $($j.verdict)`n관련 기록:`n$($lines -join "`n")`n`n설명을 한두 문장으로 써라." }
                    )
                }
                if ($think -ne "none") { $eBody.think = $false }
                $e = Invoke-Ollama $eBody
                $tokens += $e.eval_count
                $explain = $e.message.content.Trim()
                $explainSec = [math]::Round($sw.Elapsed.TotalSeconds - $parseSec, 2)
            } catch {
                $err = $_.ErrorDetails.Message; if (-not $err) { $err = $_.Exception.Message }
            }
        }
        $sw.Stop()

        # explanation may only mention ids the game handed over
        $mentioned = @([regex]::Matches($explain, "\bO\d+\b|EV-[0-9A-Z-]+") | ForEach-Object { $_.Value } | Select-Object -Unique)
        $invented = @($mentioned | Where-Object { @($j.counter + $j.support) -notcontains $_ })

        $verdictOk = $j.verdict -eq $case.expect
        $keyOk = $true
        if ($case.contradictAny) { $keyOk = @($j.counter | Where-Object { $case.contradictAny -contains $_ }).Count -gt 0 }
        if ($case.forbidIds -and @(@($j.counter + $j.support) | Where-Object { $case.forbidIds -contains $_ }).Count -gt 0) { $keyOk = $false }

        $row = [pscustomobject]@{
            model = $model; mode = $mode; think = $think; case = $case.id; type = $case.type
            expect = $case.expect; verdict = $j.verdict
            verdictOk = $verdictOk; keyOk = $keyOk; inventedIds = ($invented -join ","); error = $err
            pass = ((-not $err) -and $verdictOk -and $keyOk -and $invented.Count -eq 0)
            contradicting = ($j.counter -join ","); supporting = ($j.support -join ",")
            parsed = if ($p) { $p | ConvertTo-Json -Compress } else { "" }
            reason = $explain
            handledBy = $handledBy
            wallSec = [math]::Round($sw.Elapsed.TotalSeconds, 2); parseSec = $parseSec; explainSec = $explainSec
            genTokens = $tokens
            startedAt = $startedAt; endedAt = (Get-Date).ToString("o")
        }
        [void]$all.Add($row)
        Write-Host ("{0,-22} {1,-3} think={2,-4} {3} expect={4,-6} got={5,-6} pass={6} {7}s {8}" -f $model, $mode, $think, $case.id, $case.expect, $j.verdict, $row.pass, $row.wallSec, $err)
        [System.IO.File]::WriteAllText($outFile, ($all | ConvertTo-Json -Depth 5), $utf8)
    }
    Stop-Model $model
}

Write-Host "saved: $outFile"
