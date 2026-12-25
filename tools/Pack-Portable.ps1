#requires -Version 7.2
# Use the private inventory in a local checkout with an unpacked cloud build.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string] $GameDirectory,
    [string] $RelightBanks,
    [Parameter(Mandatory)][ValidatePattern('^[A-Za-z0-9][A-Za-z0-9._-]*$')][string] $Name
)
$ErrorActionPreference = 'Stop'
$project = Split-Path -Parent $PSScriptRoot
$source = (Resolve-Path -LiteralPath $GameDirectory).ProviderPath
$assets = Join-Path $project 'assets'
if (!$RelightBanks) { $RelightBanks = Join-Path $project 'local-data/relight/runtime' }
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
    if ($relative -match '^structures/(generator/|yard/|barracks/icons/)') { continue }
    # Runtime-only selection. Leave the import inventory and artist sources intact.
    if ($relative -match '^(levels/|fonts/|ui/|hd/(radar|ccenter|research)\.hdp$|classic/(radar|research)\.anir|icons/(hires/)?(Andy|Fox|Radar|ResearchCenter|CommandCenter|Replicator|Activator)\.png$|sequences/((andy|andyshot|radar|research|replicator|activator|upgrades)(/|\.amx$)|cutscenebitmaps/|rawbitmaps/|shellraw))') { continue }
    # Strip art lives in each sequence's own folder. Only these standalone
    # status and scorch bitmaps are opened directly by the game.
    if ($relative -match '^sequences/bitmaps/' -and $relative -notmatch '/(needs_(power|credits)_symbol|repairing_symbol|scorch_(8x8|16x16|32x16|48x48))\.bmp$') { continue }
    if ($relative -match '^icons/(hires/|RocketArtifact\.png$|Wall(0[1-9]|1[0-5])\.png$)') { continue }
    $items.Add($relative,$digest)
}
foreach ($pack in @{ barracks='Barracks-T40' }.GetEnumerator()) {
    $key = "structures/$($pack.Key)/rig.txt"
    if (!$items.ContainsKey($key) -or (Get-Content -LiteralPath (Join-Path $assets $key) -TotalCount 1) -cne $pack.Value) {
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
$files = 'wi_front.exe','SDL3.dll','SDL-LICENSE.txt','sandbox.txt','skirmish.txt','TwinFords.map','DeltaReach.map','GlacierPass.map','EmberBasin.map'
foreach ($file in $files) {
    if (![IO.File]::Exists((Join-Path $source $file))) { throw "Missing game file $file" }
}
foreach ($entry in $items.GetEnumerator()) {
    if ((Read-GameHash (Join-Path $assets $entry.Key)) -ne $entry.Value) {
        throw "Changed asset $($entry.Key)"
    }
}
# Keep imported WI7B frames as the editable originals. A bank can replace
# them only while it matches the exact validated source inventory.
$packed = @{}
foreach ($slot in 'generator','yard') {
    $folder = Join-Path $RelightBanks $slot
    if (!(Test-Path -LiteralPath $folder)) { continue }
    if ([IO.File]::ReadAllText((Join-Path $folder 'inventory.sha256')) -ne (Read-GameHash $manifest)) {
        throw "Stale $slot runtime bank. Refresh it with Prepare-Relight.py."
    }
    $sources = Join-Path $folder 'sources.json'
    if (Test-Path -LiteralPath $sources) {
        # Private offline motion dependencies, never copied to the package.
        $inputs = Get-Content -LiteralPath $sources -Raw | ConvertFrom-Json -AsHashtable
        foreach ($entry in $inputs.GetEnumerator()) {
            if ((Read-GameHash $entry.Key) -ne $entry.Value) {
                throw "Changed geometry or converter for $slot. Refresh the motion bank."
            }
        }
    }
    foreach ($path in @($items.Keys)) {
        if ($path.StartsWith("relight/$slot/")) { $null = $items.Remove($path) }
    }
    foreach ($leaf in 'frames.idx','frames.wi7c') {
        $key = "relight/$slot/$leaf"
        $packed[$key] = Join-Path $folder $leaf
        $items.Add($key,(Read-GameHash $packed[$key]).ToLowerInvariant())
    }
}
# All.sfx is made of six-line records. Several events can share a wave.
# Derive the closure from retained events before filtering the audio folder.
$bank = [IO.File]::ReadAllLines((Join-Path $assets 'all.sfx'))
$used = [Collections.Generic.HashSet[string]]::new([StringComparer]::OrdinalIgnoreCase)
$events = 0
$kept = for ($i=0; $i -lt $bank.Length; $i+=6) {
    if ($i+5 -ge $bank.Length -or $bank[$i] -ne 'checked' -or $bank[$i+1] -notmatch '^ksfx') { throw "Invalid sound record at $i" }
    if ($bank[$i+1] -match '^ksfx(Andy|Fox|Replicator|Activator|Radar|ResearchCenter|HappyEnding)') { continue }
    $wave = $bank[$i+2]
    if ($wave -match '\.wav$') {
        if (!$items.ContainsKey("sounds/$wave")) { throw "Missing sound $wave" }
        $null = $used.Add("sounds/$wave")
        $events++
    }
    $bank[$i..($i+5)]
}
if ($events -ne 151) { throw "Unexpected sound bank size $events" }
foreach ($path in @($items.Keys)) {
    if ($path -match '^sounds/' -and !$used.Contains($path)) { $null = $items.Remove($path) }
}
$hd = [IO.File]::ReadAllLines((Join-Path $assets 'hd/manifest.txt')) -notmatch '^strip\s+(CommandCenter|Radar|Research|upgrades)\.anir\s'
foreach ($line in $hd) {
    if ($line -match '^strip\s.*\bpics=([^/]+)/' -and !$items.ContainsKey("hd/$($Matches[1]).hdp")) { throw "Missing HD pack for $line" }
}
$null = [IO.Directory]::CreateDirectory($out)
foreach ($file in $files) { [IO.File]::Copy((Join-Path $source $file),(Join-Path $out $file)) }
$library = Join-Path $out 'assets'
foreach ($entry in $items.GetEnumerator()) {
    $dest = Join-Path $library $entry.Key
    $null = [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest))
    $origin = $packed[$entry.Key] ?? (Join-Path $assets $entry.Key)
    [IO.File]::Copy($origin,$dest)
    if ((Read-GameHash $dest) -ne $entry.Value) { throw "Copy failed for $($entry.Key)" }
}
foreach ($doc in @{'hd/manifest.txt'=$hd; 'all.sfx'=$kept}.GetEnumerator()) {
    $dest = Join-Path $library $doc.Key
    [IO.File]::WriteAllLines($dest,[string[]]$doc.Value)
    $items[$doc.Key] = (Read-GameHash $dest).ToLowerInvariant()
}
$rows = foreach ($entry in $items.GetEnumerator()) { $entry.Value + '  ' + $entry.Key }
[IO.File]::WriteAllLines((Join-Path $library 'SHA256SUMS'),[string[]]$rows)
[IO.Compression.ZipFile]::CreateFromDirectory($out,"$out.zip")
Write-Output "Portable game ready with $($items.Count) verified assets in $out.zip"
