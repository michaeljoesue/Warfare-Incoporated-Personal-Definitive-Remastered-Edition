#requires -Version 7.2
# Use the private inventory in a local checkout with an unpacked cloud build.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string] $GameDirectory,
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9][A-Za-z0-9._-]*$')][string] $Name
)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$source = (Resolve-Path -LiteralPath $GameDirectory).ProviderPath
$assets = Join-Path $project 'assets'
$out = Join-Path $project "dist/$Name"
$manifest = Join-Path $assets 'SHA256SUMS'
if ((Test-Path -LiteralPath $out) -or (Test-Path -LiteralPath "$out.zip")) {
    throw "Choose a new name. $Name already exists."
}
$items = [Collections.Generic.Dictionary[string,string]]::new([StringComparer]::OrdinalIgnoreCase)
foreach ($line in [IO.File]::ReadLines($manifest)) {
    if ($line -notmatch '^([0-9a-f]{64})  (.+)$') { throw 'Invalid inventory row' }
    $relative = $Matches[2]
    $digest = $Matches[1]
    if ($relative -match '[\\:]|(^|/)\.{0,2}(/|$)' -or [IO.Path]::IsPathRooted($relative)) {
        throw "Invalid asset name $relative"
    }
    # Ignore retired Hostile Takeover scenery even with an older inventory.
    if ($relative -match '^terrain/|\.tc$|/(tree\d*|plant\d*|rocks|desertforbox)\.(png|bmp|act)$') { continue }
    if ($relative -match '/galax(ite)?([1-3][abc])?\.(png|bmp|act)$') { continue }
    if ($relative -match '^(classic/(HQ|HRC|Reactor)\.anir[_.]|hd/(hq|hrc2?|reactor)\.hdp$|icons/(hires/)?(Headquarters|HumanResourceCenter|Reactor)\.png$|sequences/((hq|hrc|reactor)(/|\.amx$)|upgrades/ahrc\.png$))') { continue }
    if ($relative -match '^structures/(generator|yard|barracks)/icons/') { continue }
    $items.Add($relative,$digest)
}
foreach ($pack in @{ generator='Generator-R21'; yard='Yard-T24'; barracks='Barracks-T40' }.GetEnumerator()) {
    $key = "structures/$($pack.Key)/rig.txt"
    if ($items.ContainsKey($key) -and (Get-Content -LiteralPath (Join-Path $assets $key) -TotalCount 1) -cne $pack.Value) {
        throw "Reimport $($pack.Key) using the current structure tools."
    }
}
foreach ($required in 'LICENSE.txt','hd/manifest.txt','all.sfx') {
    if (!$items.ContainsKey($required)) { throw "Incomplete inventory, missing $required" }
}
function Read-GameHash([string]$path) {
    $stream = [IO.File]::OpenRead($path)
    try { [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($stream)) }
    finally { $stream.Dispose() }
}
$files = 'wi_front.exe','SDL3.dll','SDL-LICENSE.txt','missions.txt','sandbox.txt','skirmish.txt','TwinFords.map','FourRivers.map'
foreach ($file in $files) {
    if (![IO.File]::Exists((Join-Path $source $file))) { throw "Missing game file $file" }
}
foreach ($entry in $items.GetEnumerator()) {
    if ((Read-GameHash (Join-Path $assets $entry.Key)) -ne $entry.Value) {
        throw "Changed asset $($entry.Key)"
    }
}
$null = [IO.Directory]::CreateDirectory($out)
foreach ($file in $files) { [IO.File]::Copy((Join-Path $source $file),(Join-Path $out $file)) }
$library = Join-Path $out 'assets'
foreach ($entry in $items.GetEnumerator()) {
    $dest = Join-Path $library $entry.Key
    $null = [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest))
    [IO.File]::Copy((Join-Path $assets $entry.Key),$dest)
    if ((Read-GameHash $dest) -ne $entry.Value) { throw "Copy failed for $($entry.Key)" }
}
$rows = foreach ($entry in $items.GetEnumerator()) { $entry.Value + '  ' + $entry.Key }
[IO.File]::WriteAllLines((Join-Path $library 'SHA256SUMS'),[string[]]$rows)
[IO.Compression.ZipFile]::CreateFromDirectory($out,"$out.zip")
Write-Output "Portable game ready with $($items.Count) verified assets in $out.zip"
