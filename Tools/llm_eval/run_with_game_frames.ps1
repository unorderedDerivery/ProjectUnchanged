# What the LLM costs the game: runs the game's bench mode, starts reading sentences in a loop partway through, and
# compares frame times before and after in the same run. Reads back to back, which is harder than a player ever pushes it.
# Each run is the same "model|think|layers|threads" as run_eval_slots.ps1. Close the editor first.
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools\llm_eval\run_with_game_frames.ps1 -Runs "gemma4:e4b-it-q4_K_M|off|30"
param(
    [string[]]$Runs = @("gemma4:e4b-it-q4_K_M|off"),
    [string]$OutDir = "$env:TEMP\unchanged_frames",
    [int]$IdleSeconds = 45,
    [string]$EngineDir = "C:\Program Files\Epic Games\UE_5.8"
)

$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$Project = Join-Path $Root "ProjectUnchanged.uproject"
$Eval = Join-Path $PSScriptRoot "run_eval_slots.ps1"
New-Item -ItemType Directory -Force $OutDir | Out-Null
$Runs = @($Runs | ForEach-Object { $_ -split "," } | Where-Object { $_ })

function Get-GpuMb { [int](nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits).Trim() }

function Stop-Model([string]$Model) {
    $body = @{ model = $Model; keep_alive = 0 } | ConvertTo-Json -Compress
    try { Invoke-RestMethod http://localhost:11434/api/generate -Method Post -Body $body -ContentType "application/json" -TimeoutSec 60 | Out-Null } catch {}
    Start-Sleep -Seconds 4
}

function Get-FrameLines([string]$Log) {
    if (-not (Test-Path $Log)) { return @() }
    @(Get-Content $Log -Encoding UTF8 | Where-Object { $_ -match "AUTOPLAY frames: count (\d+), median ([\d.]+) ms, 1% worst ([\d.]+) ms, max ([\d.]+) ms" } | ForEach-Object {
        [pscustomobject]@{ Count = [int]$Matches[1]; Median = [double]$Matches[2]; P99 = [double]$Matches[3]; Max = [double]$Matches[4] }
    })
}

function Get-Middle([double[]]$Values) {
    if ($Values.Count -eq 0) { return 0 }
    return ($Values | Sort-Object)[[int]($Values.Count / 2)]
}

foreach ($run in $Runs) {
    $model = $run.Split("|")[0]
    Stop-Model $model

    $tag = ($run -replace "[^A-Za-z0-9]", "_")
    $log = Join-Path $OutDir "game_$tag.log"
    $reads = Join-Path $OutDir "reads_$tag.json"
    Remove-Item $log, $reads -ErrorAction SilentlyContinue
    $baseGpu = Get-GpuMb

    $game = Start-Process (Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor.exe") -PassThru -ArgumentList "`"$Project`"", "-game", "-windowed", "-ResX=1920", "-ResY=1080",
        "-UnchangedAutoPlay=bench", "`"-ExecCmds=Unchanged.Llm.Enabled 0;r.VSync 0;r.DontLimitOnBattery 1;t.MaxFPS 1000`"", "-abslog=`"$log`""

    # the first windows hold shader and level loading, so idle is counted from the middle of the wait
    $start = (Get-Date).AddMinutes(3)
    while ((Get-FrameLines $log).Count -lt 2 -and (Get-Date) -lt $start -and -not $game.HasExited) { Start-Sleep -Seconds 1 }
    Start-Sleep -Seconds $IdleSeconds
    $idleEnd = (Get-FrameLines $log).Count
    $idleGpu = Get-GpuMb

    $reader = Start-Process powershell -PassThru -WindowStyle Hidden -ArgumentList "-NoProfile", "-ExecutionPolicy", "Bypass", "-File", "`"$Eval`"",
        "-Runs", "`"$run`"", "-Groups", "player,new", "-Seeds", "1,2,3,4,5,6,7,8", "-OutFile", "`"$reads`""

    $peak = 0
    while (-not $game.HasExited) {
        $peak = [math]::Max($peak, (Get-GpuMb))
        Start-Sleep -Seconds 2
    }
    if (-not $reader.HasExited) { Stop-Process -Id $reader.Id -Force }

    $frames = Get-FrameLines $log
    $idle = @($frames | Select-Object -First $idleEnd | Select-Object -Skip 3)
    # skip the windows where the model is still loading
    $busy = @($frames | Select-Object -Skip ($idleEnd + 4))
    $sec = @()
    if (Test-Path $reads) { $sec = @((Get-Content $reads -Raw -Encoding UTF8 | ConvertFrom-Json) | Where-Object { -not $_.error }) }

    Write-Output $run
    # a run with no finished reads only measured the idle game
    if ($sec.Count -eq 0) { Write-Output "  INVALID: no sentence was read" }
    Write-Output ("  before game: GPU {0} MiB" -f $baseGpu)
    Write-Output ("  idle:    median {0} ms, 1% worst {1} ms, worst max {2} ms ({3} windows), GPU {4} MiB" -f (Get-Middle $idle.Median), (Get-Middle $idle.P99), (($idle.Max | Measure-Object -Maximum).Maximum), $idle.Count, $idleGpu)
    Write-Output ("  reading: median {0} ms, 1% worst {1} ms, worst max {2} ms ({3} windows), peak GPU {4} MiB" -f (Get-Middle $busy.Median), (Get-Middle $busy.P99), (($busy.Max | Measure-Object -Maximum).Maximum), $busy.Count, $peak)
    Write-Output ("  reads:   {0} done, {1} perfect, median {2} s" -f $sec.Count, @($sec | Where-Object { $_.ok }).Count, (Get-Middle ($sec | ForEach-Object { $_.sec })))
    Stop-Model $model
}
