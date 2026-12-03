# Records a bot run from the built editor (-game) into Build\clip-<Name>.mp4 (needs ffmpeg on PATH). Packages come from Jenkins only.
# 2560x1440 with anti-aliasing on, so a vertical crop needs almost no upscaling. Close the editor first.
# This is the bot playing, not a person. Keep the game window on top while it runs.

param(
    [string]$Name = "tour",
    [ValidateSet("clear", "notebook", "model", "tour", "tourpages", "tourfloor4", "qawater", "qalamps", "qamirror", "qamirror6", "qawave", "qamaze", "qasigns", "qastairs", "qashelter", "qawing", "qaalleys", "qafloor9", "qafloor10", "qaending", "qatablet", "qahints", "qasave", "qareader", "fail", "qaflower", "qafloor1", "qafloor2", "qafloor3", "qafloors49", "qasides", "qasettings", "qadust", "shorts13", "map", "qabuilt")][string]$Mode = "tour",
    # extra command line for the game, e.g. a trial switch
    [string]$Extra = "",
    # the longest the capture may run. A whole clear run takes about 40 minutes: -Seconds 3000
    [int]$Seconds = 150,
    # The picture is kept to the moment the game closes, with silence after the sound ends. For a run that opens the
    # level twice (qasave): the sound is only recorded until the first level goes, and the clip used to end there
    [switch]$WholePicture
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root "ProjectUnchanged.uproject"
$Exe = "C:\Program Files\Epic Games\UE_5.8\Engine\Binaries\Win64\UnrealEditor.exe"
$Log = Join-Path $Root "Saved\Logs\clip.log"
$Wav = Join-Path $Root "Saved\BouncedWavFiles\clip.wav"
$Video = Join-Path $Root "Build\clip-video.mkv"
$Out = Join-Path $Root "Build\clip-$Name.mp4"

foreach ($File in $Log, $Wav, $Video) { if (Test-Path $File) { Remove-Item $File } }

$GameArgs = @("`"$Project`"", "-game", "-windowed", "-ResX=1707", "-ResY=960", "`"-ExecCmds=r.AntiAliasingMethod 4`"", "-UnchangedAutoPlay=$Mode", "-UnchangedRecord", "-abslog=`"$Log`"")
if ($Extra) { $GameArgs += $Extra -split " " }
# floors 7 and 8 are not part of a run yet: their days are played only when asked for
if ($Mode -eq "qaalleys" -or $Mode -eq "qasides") { $GameArgs += "-UnchangedLastDay=12" }
if ($Mode -eq "qafloor9" -or $Mode -eq "qafloors49") { $GameArgs += "-UnchangedLastDay=14" }
if ($Mode -eq "qadust" -or $Mode -eq "qabuilt" -or $Mode -eq "qafloor10") { $GameArgs += "-UnchangedLastDay=16" }
$Run = Start-Process $Exe -PassThru -ArgumentList $GameArgs

Add-Type -TypeDefinition @"
using System;
using System.Runtime.InteropServices;
public struct UnchangedPoint { public int X, Y; }
public struct UnchangedRect { public int Left, Top, Right, Bottom; }
public static class UnchangedWin32 {
    [DllImport("user32.dll")] public static extern bool SetProcessDPIAware();
    [DllImport("user32.dll")] public static extern bool SetWindowPos(IntPtr h, IntPtr after, int x, int y, int cx, int cy, uint flags);
    [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out UnchangedRect r);
    [DllImport("user32.dll")] public static extern bool ClientToScreen(IntPtr h, ref UnchangedPoint p);
}
"@
[UnchangedWin32]::SetProcessDPIAware() | Out-Null

# ffmpeg has to see the window before the run gets far, so poll for it
$Window = [IntPtr]::Zero
for ($i = 0; $i -lt 1200 -and $Window -eq [IntPtr]::Zero; $i++) {
    Start-Sleep -Milliseconds 100
    $Child = Get-Process | Where-Object { $_.Id -eq $Run.Id -and $_.MainWindowHandle -ne 0 } | Select-Object -First 1
    if ($Child) { $Probe = New-Object UnchangedRect; [UnchangedWin32]::GetClientRect($Child.MainWindowHandle, [ref]$Probe) | Out-Null; if ($Probe.Right -ge 2500) { $Window = $Child.MainWindowHandle } }
}
if ($Window -eq [IntPtr]::Zero) { throw "game window not found" }

# grabbing the window itself returns stale desktop pixels with D3D12, so keep it on top and grab that part of the desktop
$TopMost = [IntPtr]::new(-1)
[UnchangedWin32]::SetWindowPos($Window, $TopMost, 0, 0, 0, 0, 0x0003) | Out-Null
$Rect = New-Object UnchangedRect
[UnchangedWin32]::GetClientRect($Window, [ref]$Rect) | Out-Null
$Corner = New-Object UnchangedPoint
[UnchangedWin32]::ClientToScreen($Window, [ref]$Corner) | Out-Null
$Width = $Rect.Right - ($Rect.Right % 2)
$Height = $Rect.Bottom - ($Rect.Bottom % 2)
"Capturing ${Width}x${Height} at $($Corner.X),$($Corner.Y)"

# a long run is kept smaller on disk and encoded faster afterwards
$Long = $Seconds -gt 300
$CaptureCrf = if ($Long) { 18 } else { 12 }
$FfmpegStart = [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
$Ffmpeg = Start-Process ffmpeg -PassThru -NoNewWindow -ArgumentList `
    "-nostdin -hide_banner -loglevel error -y -f gdigrab -framerate 30 -t $Seconds -draw_mouse 0 -offset_x $($Corner.X) -offset_y $($Corner.Y) -video_size ${Width}x${Height} -i desktop -c:v libx264 -preset ultrafast -crf $CaptureCrf -pix_fmt yuv420p `"$Video`""

$Run.WaitForExit()
$GameSeconds = ([DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds() - $FfmpegStart) / 1000.0
$Game2 = $null
if ($Game2) { $Game2 | Wait-Process -Timeout 300 }
# it stops by itself at -t; the mux below cuts everything after the audio ends, so the desktop never reaches the clip
# (a long capture is cut off a moment after the game closes: the mkv survives that)
if ($Long) { Start-Sleep -Seconds 3 } else { $Ffmpeg.WaitForExit(($Seconds + 20) * 1000) | Out-Null }
if (-not $Ffmpeg.HasExited) { Stop-Process -Id $Ffmpeg.Id }

Select-String -Path $Log -Pattern "AUTOPLAY (PASS|FAIL)" | Select-Object -Last 1 | ForEach-Object { $_.Line }

$Line = Select-String -Path $Log -Pattern "AUTOPLAY RECORD START (\d+)" | Select-Object -First 1
$RecordStart = [int64]$Line.Matches[0].Groups[1].Value
$Offset = ($RecordStart - $FfmpegStart) / 1000.0
"Audio starts {0:n2}s into the video" -f $Offset

$Delay = [int]($Offset * 1000)
# A capture cut off after the game closed ends mid-file, and ffmpeg says so on stderr. That is a remark, not a failure:
# with errors set to stop, and the caller reading stderr, it used to end the script while the clip was still being written
$ErrorActionPreference = "Continue"
if ($WholePicture) {
    # up to a second before the window went, so the desktop behind it never reaches the clip
    $Keep = [math]::Max(1.0, $GameSeconds - 1.0)
    & ffmpeg -hide_banner -loglevel error -y -i $Video -i $Wav -filter_complex "[1:a]adelay=${Delay}:all=1,apad[a]" -map 0:v -map "[a]" -t $Keep -c:v libx264 -preset $(if ($Long) { "medium" } else { "slow" }) -crf $(if ($Long) { 19 } else { 14 }) -pix_fmt yuv420p -c:a aac -b:a 160k -movflags +faststart $Out
} else {
    & ffmpeg -hide_banner -loglevel error -y -i $Video -i $Wav -filter_complex "[1:a]adelay=${Delay}:all=1[a]" -map 0:v -map "[a]" -c:v libx264 -preset $(if ($Long) { "medium" } else { "slow" }) -crf $(if ($Long) { 19 } else { 14 }) -pix_fmt yuv420p -c:a aac -b:a 160k -shortest -movflags +faststart $Out
}
if ($LASTEXITCODE -ne 0) { throw "mux failed" }
Remove-Item $Video
"{0}  {1:n1} MB" -f $Out, ((Get-Item $Out).Length / 1MB)
