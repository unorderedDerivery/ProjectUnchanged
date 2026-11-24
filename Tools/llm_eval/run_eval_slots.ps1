# Slot accuracy of the notebook parser: every sentence in testset_v4.json has its right slots, so a wrong read
# is caught even when the verdict happens to come out right. No game code or sentence hints are involved.
# Each run is "model|think", or "model|think|layers|threads": think = on, off or none (for models that have no thinking mode),
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools\llm_eval\run_eval_slots.ps1 -Runs "gemma4:e2b-it-q4_K_M|on" -Groups player,new
param(
    [string[]]$Runs = @("gemma4:e2b-it-q4_K_M|on", "gemma4:e2b-it-q4_K_M|off"),
    [string[]]$Groups = @("player", "new", "validation"),
    [string[]]$Seeds = @("1", "2", "3"),
    [string]$PromptFile = "$PSScriptRoot\parse_prompt_v2.txt",
    [string]$TestSet = "$PSScriptRoot\testset_v4.json",
    [string]$OutFile = "",
    [int]$MaxTokens = 1500
)

$utf8 = New-Object System.Text.UTF8Encoding($false)
$set = [System.IO.File]::ReadAllText($TestSet, $utf8) | ConvertFrom-Json
$system = [System.IO.File]::ReadAllText($PromptFile, $utf8).Trim()
$Runs = @($Runs | ForEach-Object { $_ -split "," } | Where-Object { $_ })
$Groups = @($Groups | ForEach-Object { $_ -split "," } | Where-Object { $_ })
# powershell -File hands "1,2,3" over as one string, and reading that as a number gives 123
$Seeds = @($Seeds | ForEach-Object { $_ -split "," } | Where-Object { $_ })
$cases = @($set.cases | Where-Object { $Groups -contains $_.group })
if (-not $OutFile) { $OutFile = Join-Path $PSScriptRoot ("results\slots_{0}.json" -f (Get-Date -Format "yyyyMMdd_HHmmss")) }

$unknown = "모름"
$schema = @{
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
        -ContentType "application/json; charset=utf-8" -Body $utf8.GetBytes($json) -TimeoutSec 300
    return $utf8.GetString($resp.RawContentStream.ToArray()) | ConvertFrom-Json
}

# returns the names of the slots the model got wrong
function Get-WrongSlots($Case, $P) {
    $wrong = @()
    $types = if ($Case.typeAny) { @($Case.typeAny) } else { @($Case.type) }
    if ($types -notcontains $P.type) { $wrong += "type" }
    if ($Case.onlyType) { return $wrong }

    $rooms = @($P.rooms | ForEach-Object { "$_" -replace "[^0-9]", "" } | Where-Object { $_.Length -eq 3 } | Sort-Object)
    $wantRooms = @($Case.rooms | Where-Object { $_ } | Sort-Object)
    if (($rooms -join ",") -ne ($wantRooms -join ",")) { $wrong += "rooms" }

    $wantKnock = if ($null -ne $Case.knock) { $Case.knock } else { -1 }
    if ([int]$P.knock -ne $wantKnock -and -not ($P.knock -lt 0 -and $wantKnock -lt 0)) { $wrong += "knock" }

    foreach ($slot in "light", "answer", "gaze", "predicted") {
        $want = if ($Case.$slot) { $Case.$slot } else { $unknown }
        if ($P.$slot -ne $want) { $wrong += $slot }
    }
    return $wrong
}

$rows = New-Object System.Collections.ArrayList
foreach ($run in $Runs) {
    $model, $think, $layers, $threads = $run.Split("|")
    $options = @{ temperature = 0; seed = 1; num_ctx = 4096; num_predict = $MaxTokens }
    if ($layers) { $options.num_gpu = [int]$layers }
    if ($threads) { $options.num_thread = [int]$threads }
    foreach ($seed in $Seeds) {
        $options.seed = [int]$seed
        foreach ($case in $cases) {
            $body = @{
                model = $model; stream = $false; format = $schema; keep_alive = "10m"
                options = $options
                messages = @(
                    @{ role = "system"; content = $system },
                    @{ role = "user"; content = "검토 대상 층: $($case.floor)층`n가설: $($case.hypothesis)`n`nJSON으로만 답하라." }
                )
            }
            if ($think -ne "none") { $body.think = ($think -eq "on") }

            $sw = [System.Diagnostics.Stopwatch]::StartNew()
            $err = ""; $wrong = @("error"); $content = ""
            try {
                $r = Invoke-Ollama $body
                $content = $r.message.content
                $wrong = @(Get-WrongSlots $case ($content | ConvertFrom-Json))
            } catch {
                $err = "$($_.Exception.Message)"
            }
            $sw.Stop()

            [void]$rows.Add([pscustomobject]@{
                run = $run; model = $model; think = $think; seed = $seed; id = $case.id; group = $case.group
                hypothesis = $case.hypothesis; ok = ($wrong.Count -eq 0); wrong = ($wrong -join ",")
                got = $content; sec = [math]::Round($sw.Elapsed.TotalSeconds, 2); error = $err
            })
            [System.IO.File]::WriteAllText($OutFile, (ConvertTo-Json -InputObject $rows.ToArray() -Depth 4), $utf8)
        }
    }

    $mine = @($rows | Where-Object { $_.run -eq $run })
    $times = @($mine | ForEach-Object { $_.sec } | Sort-Object)
    Write-Output ("{0}: {1}/{2} perfect, median {3}s, max {4}s" -f $run, @($mine | Where-Object { $_.ok }).Count, $mine.Count, $times[[int]($times.Count / 2)], $times[-1])
    foreach ($g in $Groups) {
        $part = @($mine | Where-Object { $_.group -eq $g })
        Write-Output ("  {0}: {1}/{2}" -f $g, @($part | Where-Object { $_.ok }).Count, $part.Count)
    }
    $mine | Where-Object { -not $_.ok } | Group-Object id | ForEach-Object {
        Write-Output ("  miss {0} {1}x [{2}] {3}" -f $_.Name, $_.Count, (($_.Group.wrong | Select-Object -Unique) -join " / "), $_.Group[0].hypothesis)
    }
}
Write-Output "saved: $OutFile"
