# Picks the floors the packaged clear run has to walk, from the files changed since the last build that passed.
#   powershell -NoProfile -ExecutionPolicy Bypass -File Tools\ci\Select-Floors.ps1 -From <commit> [-To <commit>]
# Output: one line for -UnchangedClearFloors, e.g. "2,3,4,5,6" or "5,6"; an empty line when no floor was touched
# (the run then only checks the ending). Why each floor was picked is printed first, a line per changed file.
# Without -To the working tree is compared, uncommitted and untracked files included. Without -From, with a commit
# this clone does not have, or on any error: every floor.
# Which path means which floor is in floor-map.json next to this script. What every floor uses ("shared": common code
# and assets, a path the map does not list) picks no floor: walking them all takes most of the build, so that is done
# only when asked for (ALL_FLOORS in Jenkins, Build-Package.ps1 -AllFloors).

param(
    [string]$From = "",
    [string]$To = ""
)

$ErrorActionPreference = "Stop"
$Root = Split-Path -Parent (Split-Path -Parent $PSScriptRoot)
$SeedPath = "Tools/content_seed/DT_UnchangedEvidence.json"
$All = @()

# Git's output is read as UTF-8 through .NET: PowerShell 5.1 decodes a native command's output with the console's
# code page, and Korean text read that way swallows the characters after it, a line break included.
# The output, or $null when git fails.
function Invoke-Git([string[]]$GitArgs) {
    $Info = New-Object System.Diagnostics.ProcessStartInfo
    $Info.FileName = "git"
    $Info.Arguments = (@("-C", $Root, "-c", "core.quotepath=false") + $GitArgs | ForEach-Object {
        if ($_ -match '[\s"]') { '"' + ($_ -replace '"', '\"') + '"' } else { $_ }
    }) -join " "
    $Info.UseShellExecute = $false
    $Info.CreateNoWindow = $true
    $Info.RedirectStandardOutput = $true
    $Info.StandardOutputEncoding = [Text.Encoding]::UTF8
    $Process = [Diagnostics.Process]::Start($Info)
    $Out = $Process.StandardOutput.ReadToEnd()
    $Process.WaitForExit()
    if ($Process.ExitCode -ne 0) { return $null }
    return $Out
}

function Get-Lines([string]$Text) {
    return @($Text -split "`r?`n" | Where-Object { $_ })
}

# floor-map.json's patterns: ** is any number of folders, * anything inside one name
function ConvertTo-PathRegex([string]$Glob) {
    $Regex = [regex]::Escape($Glob).Replace('\*\*/', '(?:.*/)?').Replace('\*\*', '.*').Replace('\*', '[^/]*')
    return "^$Regex$"
}

# A floor number met in a row or a line: the run's own floors are picked, floor 1 is the lobby everybody crosses,
# and floors above the run's last are not walked at all. "shared", "none" or the number.
function Resolve-Floor([int]$Number) {
    if ($All -contains $Number) { return $Number }
    if ($Number -gt ($All | Measure-Object -Maximum).Maximum) { return "none" }
    return "shared"
}

# What a file split by rows or lines comes to: the floors its changes name, or "shared" when they name none
# and some of them belong to no floor
function Get-SplitResult($Floors, [string]$Shared, [string]$Why) {
    $Floors = @($Floors | Sort-Object -Unique)
    if ($Shared -and $Floors.Count -eq 0) { return @{ Floors = "shared"; Why = $Shared } }
    if ($Shared) { $Why = "$Why; also shared: $Shared" }
    return @{ Floors = $Floors; Why = $Why }
}

# The records table's seed: only rows whose text or placement changed count, each for its own floor.
# DesignNote never reaches the game (UnchangedDemoContent.cpp, LoadEvidence).
function Get-EvidenceFloors {
    $OldText = Invoke-Git @("show", "${From}:$SeedPath")
    $NewText = if ($To) { Invoke-Git @("show", "${To}:$SeedPath") } else { [IO.File]::ReadAllText((Join-Path $Root $SeedPath), [Text.Encoding]::UTF8) }
    if (-not $OldText -or -not $NewText) { return @{ Floors = "shared"; Why = "the seed is new or gone" } }

    $Tables = @()
    foreach ($Text in $OldText, $NewText) {
        $Rows = [ordered]@{}
        # into a variable first: PowerShell 5.1 hands the parsed array down a pipeline as one object
        $Parsed = ConvertFrom-Json $Text
        foreach ($Row in $Parsed) {
            if (-not $Row.Name -or $Row.Name -isnot [string]) { throw "a row of $SeedPath has no Name" }
            $Fields = $Row.PSObject.Properties | Where-Object { $_.Name -ne "DesignNote" } | Sort-Object Name | ForEach-Object { "$($_.Name)=$($_.Value)" }
            $Rows[[string]$Row.Name] = @{ Text = $Fields -join "`n"; Floor = [string]$Row.AppliesToFloor }
        }
        if ($Rows.Count -eq 0) { throw "$SeedPath has no rows" }
        $Tables += , $Rows
    }
    $Old, $New = $Tables

    # the order of the rows is the order of the list on the tablet
    $OldOrder = @($Old.Keys | Where-Object { $New.Contains($_) }) -join ","
    $NewOrder = @($New.Keys | Where-Object { $Old.Contains($_) }) -join ","
    if ($OldOrder -ne $NewOrder) { return @{ Floors = "shared"; Why = "rows changed places" } }

    $Changed = @(@($Old.Keys) + @($New.Keys) | Sort-Object -Unique | Where-Object { -not $Old.Contains($_) -or -not $New.Contains($_) -or $Old[$_].Text -ne $New[$_].Text })
    if ($Changed.Count -eq 0) { return @{ Floors = "none"; Why = "no row's text or place changed" } }

    $Floors = @()
    $Shared = ""
    foreach ($Name in $Changed) {
        foreach ($Side in $Old, $New) {
            if (-not $Side.Contains($Name)) { continue }
            $Floor = if ($Side[$Name].Floor -match '^F(\d+)$') { Resolve-Floor ([int]$Matches[1]) }
                elseif ($Name -match '^EV-(\d+)-') { Resolve-Floor ([int]$Matches[1]) }
                else { "shared" }
            if ($Floor -eq "shared") { $Shared = "row $Name belongs to the whole building" }
            elseif ($Floor -ne "none") { $Floors += $Floor }
        }
    }
    return Get-SplitResult $Floors $Shared ("rows " + ($Changed -join ", "))
}

# A source file with one block per floor: every changed line has to name its floor (floor-map.json, lineTokens).
# Comment lines and blank lines change nothing. A changed line that names no floor is shared.
function Get-LineFloors([string]$File, [string[]]$Range, $Patterns) {
    $Diff = Invoke-Git (@("diff", "-U0", "--no-renames") + $Range + @("--", $File))
    if (-not $Diff) { return @{ Floors = "shared"; Why = "no diff to read" } }

    $Floors = @()
    $Shared = ""
    $Count = 0
    foreach ($Line in Get-Lines $Diff) {
        if ($Line -notmatch '^[+-]' -or $Line -match '^(\+\+\+|---) ') { continue }
        $Code = $Line.Substring(1).Trim()
        if (-not $Code -or $Code.StartsWith("//")) { continue }
        ++$Count

        $Numbers = @()
        foreach ($Pattern in $Patterns) {
            # case matters here: F5_ is a floor, f5_ is not
            $Numbers += [regex]::Matches($Code, $Pattern) | ForEach-Object { [int]$_.Groups[1].Value }
        }
        $Excerpt = $Code.Substring(0, [Math]::Min(60, $Code.Length))
        if ($Numbers.Count -eq 0) { $Shared = "a changed line names no floor: $Excerpt" }
        foreach ($Number in $Numbers) {
            $Floor = Resolve-Floor $Number
            if ($Floor -eq "shared") { $Shared = "a changed line names floor ${Number}: $Excerpt" }
            elseif ($Floor -ne "none") { $Floors += $Floor }
        }
    }
    if ($Count -eq 0) { return @{ Floors = "none"; Why = "only comments changed" } }
    return Get-SplitResult $Floors $Shared "$Count changed lines"
}

function Select-Floors {
    $Map = Get-Content (Join-Path $PSScriptRoot "floor-map.json") -Raw -Encoding UTF8 | ConvertFrom-Json
    $script:All = @($Map.floors | ForEach-Object { [int]$_ })
    $Everything = $All -join ","

    if (-not $From) {
        Write-Host "every floor: no commit to compare with (no earlier build passed, or run by hand without -From)"
        return $Everything
    }
    foreach ($Commit in @($From, $To) | Where-Object { $_ }) {
        if ($null -eq (Invoke-Git @("rev-parse", "--verify", "--quiet", "$Commit^{commit}"))) {
            Write-Host "every floor: commit $Commit is not in this clone"
            return $Everything
        }
    }

    $Range = @($From, $To) | Where-Object { $_ }
    $Names = Invoke-Git (@("diff", "--name-only", "--no-renames") + $Range)
    if ($null -eq $Names) {
        Write-Host "every floor: git diff failed"
        return $Everything
    }
    $Files = Get-Lines $Names
    if (-not $To) {
        # the package is built from the working tree, so what is not committed yet counts too
        $Files += Get-Lines (Invoke-Git @("ls-files", "--others", "--exclude-standard"))
    }
    $Files = @($Files | Sort-Object -Unique)
    $Since = if ($To) { "$From..$To" } else { "$From..working tree" }
    Write-Host "$($Files.Count) files changed in $Since"

    $Picked = @()
    $bAll = $false
    $SharedCount = 0
    foreach ($File in $Files) {
        $Rule = $Map.rules | Where-Object { $File -match (ConvertTo-PathRegex $_.match) } | Select-Object -First 1
        $Found = if (-not $Rule) { @{ Floors = "shared"; Why = "not in floor-map.json" } }
            elseif ($Rule.split -eq "evidence-rows") { Get-EvidenceFloors }
            elseif ($Rule.split -eq "with-seed") {
                if ($Files -contains $SeedPath) { @{ Floors = "none"; Why = "its seed decides" } } else { @{ Floors = "shared"; Why = "changed without its seed" } }
            }
            elseif ($Rule.split -eq "lines") { Get-LineFloors $File $Range $Map.lineTokens.patterns }
            elseif ($Rule.split) { @{ Floors = "shared"; Why = "floor-map.json asks for a split this script does not know" } }
            else { @{ Floors = $Rule.floors; Why = $Rule.why } }

        $Floors = $Found.Floors
        if ($Floors -is [string] -and $Floors -eq "all") {
            # no rule says this any more, but a rule may: a file that has to have every floor walked
            $bAll = $true
            $Label = "all"
        }
        elseif ($Floors -is [string] -and $Floors -eq "shared") {
            ++$SharedCount
            $Label = "shared"
        }
        elseif ($Floors -is [string] -or @($Floors).Count -eq 0) {
            $Label = "-"
        }
        else {
            $Picked += @($Floors | ForEach-Object { [int]$_ })
            $Label = @($Floors) -join ","
        }
        Write-Host ("  {0,-9} <- {1}  ({2})" -f $Label, $File, $Found.Why)
    }

    $Result = if ($bAll) { $Everything } else { @($Picked | Sort-Object -Unique) -join "," }
    Write-Host ("floors to walk: {0}" -f $(if ($Result) { $Result } else { "none (only the ending is checked)" }))
    if ($SharedCount -gt 0 -and -not $bAll) {
        Write-Host "$SharedCount shared files changed and picked no floor: ALL_FLOORS (-AllFloors) walks every floor"
    }
    return $Result
}

try {
    $Result = Select-Floors
}
catch {
    # a floor too many costs minutes, a floor too few lets a broken floor through
    Write-Host "every floor: $($_.Exception.Message)"
    $Result = if ($All.Count -gt 0) { $All -join "," } else { "all" }
}
[string]$Result
