# Packages the game and zips it for handing out.
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Build-Package.ps1
#   -Version 0.1.0  -Config Development|Shipping  -SkipBuild (only re-zip)  -SmokeTest (run autoplay against the package)
#   -SmokeTest walks only the floors touched since -Since <commit> (Tools\ci\Select-Floors.ps1; Jenkins fills it in with the
#   last build that passed). No commit, or -AllFloors: every floor.
# Output: Build\v<Version>\Windows (game), Build\ProjectUnchanged-v<Version>-Win64.zip, .sha256.txt
# Development is the default for playtests: testers can send back the log in ProjectUnchanged\Saved\Logs.

param(
    [string]$Version = "0.1.0",
    [ValidateSet("Development", "Shipping")][string]$Config = "Development",
    [string]$EngineDir = "C:\Program Files\Epic Games\UE_5.8",
    [switch]$SkipBuild,
    [switch]$SmokeTest,
    [string]$Since = $env:GIT_PREVIOUS_SUCCESSFUL_COMMIT,
    [switch]$AllFloors,
    # llama-server (vulkan) and the GGUF the notebook reads with; not in git. Jenkins builds in its own workspace, so the
    # developer's copy on this PC is looked at too
    [string]$LlmDir = $env:UNCHANGED_LLM_DIR,
    [string]$LlmModel = "gemma-4-E4B-it-tuned-run2-Q4_K_M.gguf"
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root "ProjectUnchanged.uproject"
$Archive = Join-Path $Root "Build\v$Version"
$Game = Join-Path $Archive "Windows"
$Zip = Join-Path $Root "Build\ProjectUnchanged-v$Version-Win64.zip"
# Windows tar, not the one Git Bash may put first on PATH
$Tar = Join-Path $env:SystemRoot "System32\tar.exe"
$AppLocal = Join-Path $EngineDir "Engine\Binaries\ThirdParty\AppLocalDependencies"
$VcRuntime = Join-Path $AppLocal "Win64\x64\Microsoft.VC.CRT"
if (-not (Test-Path (Join-Path $VcRuntime "vcruntime140.dll"))) {
    throw "Visual C++ app-local runtime not found: $VcRuntime"
}

if (-not $SkipBuild) {
    # only an editor on this copy locks its files; for one on another checkout, -NoHotReloadFromIDE skips the Live Coding check
    $Open = Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" | Where-Object { $_.CommandLine.Replace('\', '/') -like "*$($Project.Replace('\', '/'))*" }
    if ($Open) { throw "Close the editor on this project first: the cook needs the assets." }

    $Started = Get-Date
    & (Join-Path $EngineDir "Engine\Build\BatchFiles\RunUAT.bat") BuildCookRun `
        "-project=$Project" -noP4 -platform=Win64 "-clientconfig=$Config" `
        -build -cook -stage -pak -iostore -prereqs "-applocaldirectory=$AppLocal" -nodebuginfo -archive "-archivedirectory=$Archive" -utf8output -unattended -ubtargs=-NoHotReloadFromIDE
    if ($LASTEXITCODE -ne 0) { throw "BuildCookRun failed with exit code $LASTEXITCODE" }
    "Build took {0:n1} min" -f ((Get-Date) - $Started).TotalMinutes
}

# Also backfill older staged builds when -SkipBuild is used. The launcher may still request the redistributable.
$GameBinaries = Join-Path $Game "ProjectUnchanged\Binaries\Win64"
if (-not (Test-Path $GameBinaries)) { throw "Game binaries not found: $GameBinaries" }
Copy-Item (Join-Path $VcRuntime "*.dll") $GameBinaries -Force

Copy-Item (Join-Path $PSScriptRoot "package\README.txt") (Join-Path $Game "README.txt") -Force
# CC BY sounds need their credit shipped with the game
Copy-Item (Join-Path $PSScriptRoot "package\CREDITS.txt") (Join-Path $Game "CREDITS.txt") -Force

# the notebook's reader: the game starts LlmServer\llama-server.exe itself (UnchangedLlm.cpp), from beside its content
$LlmFrom = @($LlmDir, (Join-Path $Root "Saved\llm_server"), (Join-Path $env:USERPROFILE "Desktop\unreal\ProjectUnchanged\Saved\llm_server")) |
    Where-Object { $_ -and (Test-Path (Join-Path $_ "vulkan\llama-server.exe")) -and (Test-Path (Join-Path $_ "models\$LlmModel")) } | Select-Object -First 1
if (-not $LlmFrom) { throw "llama-server or $LlmModel not found: set -LlmDir to the folder holding vulkan\ and models\" }
$LlmTo = Join-Path $Game "ProjectUnchanged\LlmServer"
if (Test-Path $LlmTo) { Remove-Item $LlmTo -Recurse -Force }
New-Item -ItemType Directory (Join-Path $LlmTo "models") | Out-Null
Copy-Item (Join-Path $LlmFrom "vulkan\llama-server.exe"), (Join-Path $LlmFrom "vulkan\*.dll"), (Join-Path $LlmFrom "vulkan\LICENSE*") $LlmTo
# llama-server is a separate executable and loads DLLs from its own directory.
Copy-Item (Join-Path $VcRuntime "*.dll") $LlmTo -Force
Copy-Item (Join-Path $LlmFrom "models\$LlmModel") (Join-Path $LlmTo "models")
"LLM: $LlmModel from $LlmFrom"

if (Test-Path $Zip) { Remove-Item $Zip }
# tar handles archives over 2 GB, Compress-Archive on PowerShell 5.1 does not
& $Tar -a -c -f $Zip -C $Game .
if ($LASTEXITCODE -ne 0) { throw "zip failed" }

$Hash = (Get-FileHash $Zip -Algorithm SHA256).Hash
"$Hash  $(Split-Path -Leaf $Zip)" | Set-Content "$Zip.sha256.txt" -Encoding ascii
"{0}  {1:n0} MB  sha256 {2}" -f (Split-Path -Leaf $Zip), ((Get-Item $Zip).Length / 1MB), $Hash

if ($SmokeTest) {
    # unpack the zip somewhere else, the way a player would, and run both scripted routes
    # always the same folder: Windows Firewall remembers its "allow" by the exe's path, and a folder named after the
    # version asked again on every build
    $Test = Join-Path $env:TEMP "ProjectUnchanged-smoke"
    if (Test-Path $Test) { Remove-Item $Test -Recurse -Force }
    New-Item -ItemType Directory $Test | Out-Null
    & $Tar -x -f $Zip -C $Test

    # The clear run walks only the floors that files changed since the last passing build can break, and always the
    # ending; the days of the other floors are skipped. The fail run is short and always whole
    $ClearFloors = ""
    if (-not $AllFloors) {
        $Picked = & (Join-Path $PSScriptRoot "ci\Select-Floors.ps1") -From $Since
        $ClearFloors = if ($Picked) { "$Picked" } else { "none" }
    }

    foreach ($Mode in "clear", "fail") {
        $Log = Join-Path $Test "autoplay-$Mode.log"
        $RunArgs = @("-windowed", "-ResX=1280", "-ResY=720", "-UnchangedAutoPlay=$Mode", "-UnchangedSpeed=2", "-abslog=`"$Log`"")
        if ($Mode -eq "clear" -and $ClearFloors) { $RunArgs += "-UnchangedClearFloors=$ClearFloors" }
        $Run = Start-Process (Join-Path $Test "ProjectUnchanged.exe") -PassThru -ArgumentList $RunArgs
        # both runs go at twice the speed (same steps as 1x, 11-29); the clear run walks all seventeen days when every floor is asked for; a stuck step fails on its own after 40 s, so this only catches a frozen game
        if (-not $Run.WaitForExit(7200000)) { Stop-Process -Id $Run.Id -Force; throw "$Mode run hung" }
        $Result = Select-String -Path $Log -Pattern "AUTOPLAY (PASS|FAIL)" | Select-Object -Last 1
        if (-not $Result -or $Result.Line -notmatch "PASS") { throw "$Mode run did not pass: $Result" }
        "{0}: {1}" -f $Mode, ($Result.Line -replace ".*AUTOPLAY ", "")
    }
}
