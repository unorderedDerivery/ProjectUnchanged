# How much of a 16 GB PC the game takes with the notebook's local AI and a browser beside it.
# Runs the packaged game (newest Jenkins package unless -Exe is given) with a bot day, keeps the Ollama model loaded,
# and samples every two seconds: the game's and Ollama's working sets, the browsers' total, the whole PC's RAM in use
# and commit, and the card's memory. Writes Saved/ram_<Label>.json and prints the peaks.
#   powershell -File Tools\measure_ram.ps1 [-Label floor10] [-BotArgs "..."] [-Exe <ProjectUnchanged.exe>]
param(
    [string]$Label = "floor10",
    [string]$BotArgs = "-UnchangedAutoPlay=qafloor10 -UnchangedFloor10Day=17",
    [string]$Exe = "",
    [int]$MaxMinutes = 30
)
$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
if (-not $Exe) {
    # Jenkins keeps the package only as a zip in the build's archive: unpack the newest into Saved/ram_package
    $Zip = Get-ChildItem "$env:USERPROFILE\Jenkins\home\jobs\ProjectUnchanged\builds\*\archive\Build\*-Win64.zip" -ErrorAction SilentlyContinue |
        Sort-Object LastWriteTime -Descending | Select-Object -First 1
    if ($Zip) {
        $Dir = "$Root\Saved\ram_package\$($Zip.BaseName)"
        if (-not (Test-Path $Dir)) { Expand-Archive -Path $Zip.FullName -DestinationPath $Dir }
        $Exe = (Get-ChildItem $Dir -Recurse -Filter ProjectUnchanged.exe | Select-Object -First 1).FullName
    }
}
if (-not $Exe -or -not (Test-Path $Exe)) { throw "no packaged game found" }

function Get-WorkingSetMB([string[]]$Names) {
    $ws = (Get-Process -Name $Names -ErrorAction SilentlyContinue | Measure-Object WorkingSet64 -Sum).Sum
    [math]::Round($ws / 1MB)
}
function Get-Pc {
    $os = Get-CimInstance Win32_OperatingSystem
    @{ UsedMB = [math]::Round(($os.TotalVisibleMemorySize - $os.FreePhysicalMemory) / 1KB);
       CommitMB = [math]::Round(($os.TotalVirtualMemorySize - $os.FreeVirtualMemory) / 1KB) }
}
function Get-GpuMB { [int](nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits) }

# the notebook's model, loaded the way the game keeps it
$Body = '{"model":"gemma4:e4b-it-q4_K_M","messages":[{"role":"user","content":"ok"}],"stream":false,"keep_alive":"30m","options":{"num_ctx":4096}}'
Invoke-RestMethod -Uri http://127.0.0.1:11434/api/chat -Method Post -Body $Body -ContentType "application/json" | Out-Null
$Idle = Get-Pc

$Log = "$Root\Saved\Logs\ram_$Label.log"
$P = Start-Process $Exe -PassThru -ArgumentList (@("-windowed", "-ResX=1920", "-ResY=1080", "-abslog=`"$Log`"") + ($BotArgs -split " "))
$Rows = @()
$Deadline = (Get-Date).AddMinutes($MaxMinutes)
while (-not $P.HasExited -and (Get-Date) -lt $Deadline) {
    $Pc = Get-Pc
    $Rows += [pscustomobject]@{
        t = [math]::Round(((Get-Date) - $P.StartTime).TotalSeconds)
        gameMB = Get-WorkingSetMB @("ProjectUnchanged", "ProjectUnchanged-Win64-Shipping")
        ollamaMB = Get-WorkingSetMB @("ollama", "ollama_llama_server", "llama-server")
        browserMB = Get-WorkingSetMB @("chrome", "msedge", "firefox", "whale")
        pcUsedMB = $Pc.UsedMB; pcCommitMB = $Pc.CommitMB; gpuMB = Get-GpuMB
    }
    Start-Sleep 2
}
if (-not $P.HasExited) { Stop-Process -Id $P.Id -Force }
$Result = Select-String -Path $Log -Pattern "AUTOPLAY (PASS|FAIL)" -ErrorAction SilentlyContinue | Select-Object -Last 1

$Peak = @{}
foreach ($k in "gameMB", "ollamaMB", "browserMB", "pcUsedMB", "pcCommitMB", "gpuMB") { $Peak[$k] = ($Rows | Measure-Object $k -Maximum).Maximum }
$Summary = [pscustomobject]@{
    label = $Label; exe = $Exe; bot = $BotArgs; samples = $Rows.Count; seconds = ($Rows | Select-Object -Last 1).t
    idlePcUsedMB = $Idle.UsedMB; idlePcCommitMB = $Idle.CommitMB; peak = $Peak
    result = $(if ($Result) { $Result.Line.Substring($Result.Line.IndexOf("AUTOPLAY")) } else { "" })
    measuredAt = (Get-Date -Format "yyyy-MM-dd HH:mm:ss")
}
[pscustomobject]@{ summary = $Summary; rows = $Rows } | ConvertTo-Json -Depth 4 | Out-File "$Root\Saved\ram_$Label.json" -Encoding utf8
$Summary | ConvertTo-Json -Depth 3
