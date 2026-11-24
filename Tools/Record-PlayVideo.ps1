# Records every bot run of the play video one after another, each into Build\clip-astra-<name>.mp4 (Record-Clip.ps1 does
# each one). -Only "astra-alleys,astra-floor9" takes just those. Then: python Tools/make_play_video.py joins them.
# The game window has to stay on top the whole time, and the PC needs about 10 GB of memory free.
param([string]$Only = "")

$Root = Split-Path -Parent $PSScriptRoot
$Record = Join-Path $Root "Tools\Record-Clip.ps1"
$Wanted = @($Only -split "," | Where-Object { $_ })
$Queue = @(
    @{ Name = "astra-clear"; Mode = "clear"; Extra = "" },
    @{ Name = "astra-alleys"; Mode = "qaalleys"; Extra = "-UnchangedAlleysWalk" },
    @{ Name = "astra-alleys-break"; Mode = "qaalleys"; Extra = "-UnchangedAlleysBreak" },
    @{ Name = "astra-floor9"; Mode = "qafloor9"; Extra = "-UnchangedFloor9Day=14 -UnchangedFloor9Walk" },
    @{ Name = "astra-floor9-break"; Mode = "qafloor9"; Extra = "-UnchangedFloor9Day=14 -UnchangedFloor9Break" },
    @{ Name = "astra-lamps"; Mode = "qalamps"; Extra = "-UnchangedLampsReal" },
    @{ Name = "astra-shelter"; Mode = "qashelter"; Extra = "" },
    @{ Name = "astra-surgehit"; Mode = "qashelter"; Extra = "-UnchangedNoShelter" },
    @{ Name = "astra-mirror6"; Mode = "qamirror6"; Extra = "" },
    @{ Name = "astra-save"; Mode = "qasave"; Extra = ""; Whole = $true },
    @{ Name = "astra-tablet"; Mode = "qatablet"; Extra = "" },
    @{ Name = "astra-reader"; Mode = "qareader"; Extra = "" },
    @{ Name = "astra-fail"; Mode = "fail"; Extra = "" },
    @{ Name = "astra-hints"; Mode = "qahints"; Extra = "" },
    @{ Name = "astra-settings"; Mode = "qasettings"; Extra = "" },
    @{ Name = "astra-ending"; Mode = "qaending"; Extra = "" }
)

foreach ($Item in $Queue) {
    if ($Wanted.Count -gt 0 -and $Wanted -notcontains $Item.Name) { continue }
    "=== $($Item.Name) ($($Item.Mode)) $(Get-Date -Format HH:mm:ss)"
    try {
        # the whole game takes close to an hour; nothing else comes near the cap
        $Call = @("-NoProfile", "-ExecutionPolicy", "Bypass", "-File", $Record, "-Name", $Item.Name, "-Mode", $Item.Mode, "-Seconds", "5400")
        if ($Item.Extra) { $Call += @("-Extra", $Item.Extra) }
        if ($Item.Whole) { $Call += "-WholePicture" }
        & powershell @Call
        "exit $LASTEXITCODE"
    } catch {
        "FAILED: $_"
    }
    $Log = Join-Path $Root "Saved\Logs\clip.log"
    if (Test-Path $Log) { Copy-Item $Log (Join-Path $Root "Saved\Logs\clip-$($Item.Name).log") -Force }
}
"=== done $(Get-Date -Format HH:mm:ss)"
