# Records the scripted clear run from a packaged build into Build\clip-v<Version>.mp4 (needs ffmpeg on PATH).
# This is the bot playing, not a person. Keep the game window on top while it runs.

param(
    [string]$Version = "0.1.0"
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Game = Join-Path $Root "Build\v$Version\Windows"
$Exe = Join-Path $Game "ProjectUnchanged.exe"
$Log = Join-Path $Game "ProjectUnchanged\Saved\Logs\clip.log"
$Wav = Join-Path $Game "ProjectUnchanged\Saved\BouncedWavFiles\clip.wav"
$Video = Join-Path $Root "Build\clip-video.mkv"
$Out = Join-Path $Root "Build\clip-v$Version.mp4"

foreach ($File in $Log, $Wav, $Video) { if (Test-Path $File) { Remove-Item $File } }

$Run = Start-Process $Exe -PassThru -ArgumentList "-windowed", "-ResX=1280", "-ResY=720", "-UnchangedAutoPlay=clear", "-UnchangedRecord", "-abslog=`"$Log`""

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
for ($i = 0; $i -lt 300 -and $Window -eq [IntPtr]::Zero; $i++) {
    Start-Sleep -Milliseconds 100
    $Child = Get-Process | Where-Object { $_.MainWindowTitle -match "ProjectUnchanged v" } | Select-Object -First 1
    if ($Child) { $Window = $Child.MainWindowHandle }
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

$FfmpegStart = [DateTimeOffset]::UtcNow.ToUnixTimeMilliseconds()
$Ffmpeg = Start-Process ffmpeg -PassThru -NoNewWindow -ArgumentList `
    "-nostdin -hide_banner -loglevel error -y -f gdigrab -framerate 30 -t 150 -draw_mouse 0 -offset_x $($Corner.X) -offset_y $($Corner.Y) -video_size ${Width}x${Height} -i desktop -c:v libx264 -preset ultrafast -crf 18 -pix_fmt yuv420p `"$Video`""

$Run.WaitForExit()
$Game2 = Get-Process ProjectUnchanged* -ErrorAction SilentlyContinue
if ($Game2) { $Game2 | Wait-Process -Timeout 300 }
# it stops by itself at -t; the mux below cuts everything after the audio ends, so the desktop never reaches the clip
$Ffmpeg.WaitForExit(170000) | Out-Null
if (-not $Ffmpeg.HasExited) { Stop-Process -Id $Ffmpeg.Id }

Select-String -Path $Log -Pattern "AUTOPLAY (PASS|FAIL)" | Select-Object -Last 1 | ForEach-Object { $_.Line }

$Line = Select-String -Path $Log -Pattern "AUTOPLAY RECORD START (\d+)" | Select-Object -First 1
$RecordStart = [int64]$Line.Matches[0].Groups[1].Value
$Offset = ($RecordStart - $FfmpegStart) / 1000.0
"Audio starts {0:n2}s into the video" -f $Offset

$Delay = [int]($Offset * 1000)
& ffmpeg -hide_banner -loglevel error -y -i $Video -i $Wav -filter_complex "[1:a]adelay=${Delay}:all=1[a]" -map 0:v -map "[a]" -c:v libx264 -preset slow -crf 22 -pix_fmt yuv420p -c:a aac -b:a 160k -shortest -movflags +faststart $Out
if ($LASTEXITCODE -ne 0) { throw "mux failed" }
Remove-Item $Video
"{0}  {1:n1} MB" -f $Out, ((Get-Item $Out).Length / 1MB)
