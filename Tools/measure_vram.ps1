# Launches the game with given extra args, samples that process's dedicated/shared GPU memory, then closes it.
param(
    [string]$Label,
    [string]$ExtraArgs = "",
    [int]$WarmupSeconds = 45,
    [int]$Samples = 15
)

$exe = "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
$proj = '"C:\Users\c9606\Desktop\unreal\ProjectUnchanged\ProjectUnchanged.uproject"'
$args = "$proj -game -windowed -ResX=1920 -ResY=1080 -nosplash -nosound -log=VRAM_$Label.log $ExtraArgs"

$before = [int](nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits)
$p = Start-Process -FilePath $exe -ArgumentList $args -PassThru
Start-Sleep -Seconds $WarmupSeconds

$ded = @(); $shr = @(); $tot = @()
for ($i = 0; $i -lt $Samples; $i++) {
    $c = Get-Counter -Counter "\GPU Process Memory(pid_$($p.Id)*)\Dedicated Usage", "\GPU Process Memory(pid_$($p.Id)*)\Shared Usage" -ErrorAction SilentlyContinue
    if ($c) {
        $d = ($c.CounterSamples | Where-Object { $_.Path -like "*dedicated usage" } | Measure-Object -Property CookedValue -Sum).Sum
        $s = ($c.CounterSamples | Where-Object { $_.Path -like "*shared usage" } | Measure-Object -Property CookedValue -Sum).Sum
        $ded += [math]::Round($d / 1MB); $shr += [math]::Round($s / 1MB)
    }
    $tot += [int](nvidia-smi --query-gpu=memory.used --format=csv,noheader,nounits)
    Start-Sleep -Seconds 1
}

$alive = -not $p.HasExited
if ($alive) { Stop-Process -Id $p.Id -Force }
Start-Sleep -Seconds 3

$res = [pscustomobject]@{
    Label            = $Label
    StillRunning     = $alive
    DedicatedMiB_Max = ($ded | Measure-Object -Maximum).Maximum
    DedicatedMiB_Avg = [math]::Round(($ded | Measure-Object -Average).Average)
    SharedMiB_Max    = ($shr | Measure-Object -Maximum).Maximum
    GpuTotalBefore   = $before
    GpuTotalMax      = ($tot | Measure-Object -Maximum).Maximum
}
$res | ConvertTo-Json -Compress
