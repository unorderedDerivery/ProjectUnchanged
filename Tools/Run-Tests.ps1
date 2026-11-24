# Builds the editor target and runs the ProjectUnchanged automation tests. Exits non-zero on any failure.
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools\Run-Tests.ps1

param(
    [string]$EngineDir = "C:\Program Files\Epic Games\UE_5.8"
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root "ProjectUnchanged.uproject"
$Log = Join-Path $Root "Saved\Logs\ci-tests.log"

# only an editor on this copy locks its files; for one on another checkout, -NoHotReloadFromIDE skips the Live Coding check
$Open = Get-CimInstance Win32_Process -Filter "Name='UnrealEditor.exe'" | Where-Object { $_.CommandLine.Replace('\', '/') -like "*$($Project.Replace('\', '/'))*" }
if ($Open) { throw "Close the editor on this project first: it locks the editor binaries." }

& (Join-Path $EngineDir "Engine\Build\BatchFiles\Build.bat") ProjectUnchangedEditor Win64 Development "-project=$Project" -waitmutex -NoHotReloadFromIDE
if ($LASTEXITCODE -ne 0) { throw "Editor build failed with exit code $LASTEXITCODE" }

New-Item -ItemType Directory -Force (Split-Path -Parent $Log) | Out-Null
$Run = Start-Process (Join-Path $EngineDir "Engine\Binaries\Win64\UnrealEditor-Cmd.exe") -Wait -PassThru -NoNewWindow -ArgumentList `
    "`"$Project`"", "`"-ExecCmds=Automation RunTests ProjectUnchanged;Quit`"", "-unattended", "-nullrhi", "-nosplash", "-abslog=`"$Log`""

$Results = Select-String -Path $Log -Pattern "Test Completed\. Result=\{(\w+)\}.*Path=\{([^}]+)\}"
$Failed = @($Results | Where-Object { $_.Matches[0].Groups[1].Value -ne "Success" })
$Results | ForEach-Object { "{0,-8} {1}" -f $_.Matches[0].Groups[1].Value, $_.Matches[0].Groups[2].Value }
"{0} tests, {1} failed, editor exit code {2}" -f @($Results).Count, $Failed.Count, $Run.ExitCode

if (@($Results).Count -eq 0) { throw "No test results in $Log" }
if ($Failed.Count -gt 0) { throw "$($Failed.Count) tests failed" }
