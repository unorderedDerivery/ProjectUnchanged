# Packages the game and zips it for handing out.
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Build-Package.ps1
#   -Version 0.1.0  -Config Development|Shipping  -SkipBuild (only re-zip)  -SmokeTest (run autoplay against the package)
# Output: Build\v<Version>\Windows (game), Build\ProjectUnchanged-v<Version>-Win64.zip, .sha256.txt
# Development is the default for playtests: testers can send back the log in ProjectUnchanged\Saved\Logs.

param(
    [string]$Version = "0.1.0",
    [ValidateSet("Development", "Shipping")][string]$Config = "Development",
    [string]$EngineDir = "C:\Program Files\Epic Games\UE_5.8",
    [switch]$SkipBuild,
    [switch]$SmokeTest
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root "ProjectUnchanged.uproject"
$Archive = Join-Path $Root "Build\v$Version"
$Game = Join-Path $Archive "Windows"
$Zip = Join-Path $Root "Build\ProjectUnchanged-v$Version-Win64.zip"
# Windows tar, not the one Git Bash may put first on PATH
$Tar = Join-Path $env:SystemRoot "System32\tar.exe"

if (-not $SkipBuild) {
    if (Get-Process UnrealEditor -ErrorAction SilentlyContinue) { throw "Close the editor first: the cook needs the assets." }

    $Started = Get-Date
    & (Join-Path $EngineDir "Engine\Build\BatchFiles\RunUAT.bat") BuildCookRun `
        "-project=$Project" -noP4 -platform=Win64 "-clientconfig=$Config" `
        -build -cook -stage -pak -iostore -prereqs -nodebuginfo -archive "-archivedirectory=$Archive" -utf8output -unattended
    if ($LASTEXITCODE -ne 0) { throw "BuildCookRun failed with exit code $LASTEXITCODE" }
    "Build took {0:n1} min" -f ((Get-Date) - $Started).TotalMinutes
}

Copy-Item (Join-Path $PSScriptRoot "package\README.txt") (Join-Path $Game "README.txt") -Force

if (Test-Path $Zip) { Remove-Item $Zip }
# tar handles archives over 2 GB, Compress-Archive on PowerShell 5.1 does not
& $Tar -a -c -f $Zip -C $Game .
if ($LASTEXITCODE -ne 0) { throw "zip failed" }

$Hash = (Get-FileHash $Zip -Algorithm SHA256).Hash
"$Hash  $(Split-Path -Leaf $Zip)" | Set-Content "$Zip.sha256.txt" -Encoding ascii
"{0}  {1:n0} MB  sha256 {2}" -f (Split-Path -Leaf $Zip), ((Get-Item $Zip).Length / 1MB), $Hash

if ($SmokeTest) {
    # unpack the zip somewhere else, the way a player would, and run both scripted routes
    $Test = Join-Path $env:TEMP "ProjectUnchanged-smoke-$Version"
    if (Test-Path $Test) { Remove-Item $Test -Recurse -Force }
    New-Item -ItemType Directory $Test | Out-Null
    & $Tar -x -f $Zip -C $Test

    foreach ($Mode in "clear", "fail") {
        $Log = Join-Path $Test "autoplay-$Mode.log"
        $Run = Start-Process (Join-Path $Test "ProjectUnchanged.exe") -PassThru `
            -ArgumentList "-windowed", "-ResX=1280", "-ResY=720", "-UnchangedAutoPlay=$Mode", "-abslog=`"$Log`""
        if (-not $Run.WaitForExit(300000)) { Stop-Process -Id $Run.Id -Force; throw "$Mode run hung" }
        $Result = Select-String -Path $Log -Pattern "AUTOPLAY (PASS|FAIL)" | Select-Object -Last 1
        if (-not $Result -or $Result.Line -notmatch "PASS") { throw "$Mode run did not pass: $Result" }
        "{0}: {1}" -f $Mode, ($Result.Line -replace ".*AUTOPLAY ", "")
    }
}
