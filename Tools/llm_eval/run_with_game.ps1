# Runs the LLM evaluation while the game is running and logs VRAM every second,
# so accuracy, speed under load, and game + LLM VRAM come out of one session.
# Phases in the log: idle (nothing) -> game (game alone) -> eval (game + LLM runs from run_eval.ps1).
param(
    [string[]]$Runs = @(
        "gemma4:e2b-it-q4_K_M|gpu|on",
        "gemma4:e2b-it-q4_K_M|gpu|off",
        "gemma4:e2b-it-q4_K_M|cpu|off",
        "gemma4:e2b-it-q4_K_M|cpu|on"
    ),
    [string]$TestSet = "$PSScriptRoot\testset_v2.json",
    [string]$EvalScript = "$PSScriptRoot\run_eval.ps1",
    [string]$GameArgs = "",
    [int]$WarmupSeconds = 60,
    [int]$GameOnlySeconds = 20
)

$Runs = @($Runs | ForEach-Object { $_ -split "," } | Where-Object { $_ })
$stamp = Get-Date -Format "yyyyMMdd_HHmmss"
$resultDir = "$PSScriptRoot\results"
$evalFile = Join-Path $resultDir "eval_${stamp}_withgame.json"
$sampleFile = Join-Path $resultDir "vram_${stamp}.csv"
$phaseFile = Join-Path $resultDir "vram_${stamp}.phase"
$summaryFile = Join-Path $resultDir "vram_${stamp}_summary.json"
New-Item -ItemType Directory -Force $resultDir | Out-Null

# unload every model so the baseline is clean
try {
    (Invoke-RestMethod -Uri "http://localhost:11434/api/ps" -TimeoutSec 10).models | ForEach-Object {
        $b = @{ model = $_.name; keep_alive = 0 } | ConvertTo-Json -Compress
        Invoke-WebRequest -Uri "http://localhost:11434/api/generate" -Method Post -UseBasicParsing -ContentType "application/json" -Body $b -TimeoutSec 60 | Out-Null
    }
} catch {}
Set-Content -Path $phaseFile -Value "idle"
Start-Sleep -Seconds 3

$exe = "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
$proj = '"C:\Users\c9606\Desktop\unreal\ProjectUnchanged\ProjectUnchanged.uproject"'
$gameArgList = "$proj -game -windowed -ResX=1920 -ResY=1080 -nosplash -nosound -log=VRAM_withLLM_$stamp.log $GameArgs"

# sampler: one CSV row per second with game, ollama and whole-GPU usage plus the current phase
$sampler = Start-Job -ArgumentList $sampleFile, $phaseFile -ScriptBlock {
    param($SampleFile, $PhaseFile)
    "time,phase,gameMiB,ollamaMiB,gpuTotalMiB" | Set-Content $SampleFile
    function Get-DedicatedMiB([int[]]$Pids) {
        if (-not $Pids) { return 0 }
        $paths = $Pids | ForEach-Object { "\GPU Process Memory(pid_$($_)_*)\Dedicated Usage" }
        $c = Get-Counter -Counter $paths -ErrorAction SilentlyContinue
        if (-not $c) { return 0 }
        return [math]::Round((($c.CounterSamples | Measure-Object -Property CookedValue -Sum).Sum) / 1MB)
    }
    while ($true) {
        $phase = (Get-Content $PhaseFile -ErrorAction SilentlyContinue | Select-Object -First 1)
        # only the launched game, not an editor that may be open
        $game = @(Get-Content "$PhaseFile.pid" -ErrorAction SilentlyContinue | ForEach-Object { [int]$_ })
        $oll = @(Get-Process -Name "ollama*" -ErrorAction SilentlyContinue | ForEach-Object { $_.Id })
        $g = Get-DedicatedMiB $game
        $o = Get-DedicatedMiB $oll
        $t = [int](nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits)
        "$((Get-Date).ToString('o')),$phase,$g,$o,$t" | Add-Content $SampleFile
        Start-Sleep -Milliseconds 700
    }
}

Start-Sleep -Seconds 5
Write-Host "starting game..."
$game = Start-Process -FilePath $exe -ArgumentList $gameArgList -PassThru
Set-Content -Path "$phaseFile.pid" -Value $game.Id
Start-Sleep -Seconds $WarmupSeconds
Set-Content -Path $phaseFile -Value "game"
Start-Sleep -Seconds $GameOnlySeconds

Set-Content -Path $phaseFile -Value "eval"
Write-Host "running eval with game alive..."
& $EvalScript -Runs $Runs -TestSet $TestSet -OutFile $evalFile

$gameAlive = -not $game.HasExited
Set-Content -Path $phaseFile -Value "done"
Start-Sleep -Seconds 2
Stop-Job $sampler; Remove-Job $sampler -Force
if ($gameAlive) { Stop-Process -Id $game.Id -Force }

# summary: game-alone baseline, then per run the peak during that run's cases
$samples = Import-Csv $sampleFile | ForEach-Object {
    [pscustomobject]@{ time = [datetime]$_.time; phase = $_.phase; game = [int]$_.gameMiB; ollama = [int]$_.ollamaMiB; total = [int]$_.gpuTotalMiB }
}
$rows = (Get-Content $evalFile -Raw -Encoding UTF8 | ConvertFrom-Json) | ForEach-Object { $_ }

function Get-Stats($S) {
    if (-not $S) { return $null }
    return [pscustomobject]@{
        samples = @($S).Count
        gameMax = ($S | Measure-Object game -Maximum).Maximum
        ollamaMax = ($S | Measure-Object ollama -Maximum).Maximum
        gpuTotalMax = ($S | Measure-Object total -Maximum).Maximum
    }
}

$idle = @($samples | Where-Object { $_.phase -eq "idle" })
$summary = [ordered]@{
    stamp = $stamp
    gameStillRunningAtEnd = $gameAlive
    gpuTotalIdleMiB = if ($idle) { ($idle | Measure-Object total -Minimum).Minimum } else { $null }
    gameOnly = Get-Stats @($samples | Where-Object { $_.phase -eq "game" })
    runs = @()
}
foreach ($grp in ($rows | Group-Object model, mode, think)) {
    $from = ($grp.Group | ForEach-Object { [datetime]$_.startedAt } | Measure-Object -Minimum).Minimum
    $to = ($grp.Group | ForEach-Object { [datetime]$_.endedAt } | Measure-Object -Maximum).Maximum
    $s = Get-Stats @($samples | Where-Object { $_.time -ge $from -and $_.time -le $to })
    $summary.runs += [pscustomobject]@{ run = $grp.Name; from = $from; to = $to; vram = $s }
}
$summary | ConvertTo-Json -Depth 6 | Set-Content -Path $summaryFile -Encoding UTF8
Remove-Item $phaseFile, "$phaseFile.pid" -ErrorAction SilentlyContinue

Write-Host "eval:    $evalFile"
Write-Host "samples: $sampleFile"
Write-Host "summary: $summaryFile"
$summary | ConvertTo-Json -Depth 6
