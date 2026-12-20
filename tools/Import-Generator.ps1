#requires -Version 7.2
# Import only the runtime subset. The working art and the private library stay local.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Source)
$ErrorActionPreference = 'Stop'
$sourceRoot = (Resolve-Path -LiteralPath $Source).ProviderPath
$assets = Join-Path (Split-Path -Parent $PSScriptRoot) 'assets'
$prefix = 'structures/generator/'
$inventory = Join-Path $assets 'SHA256SUMS'
$existing = [IO.File]::ReadAllLines($inventory)
$cfg = Get-Content -LiteralPath (Join-Path $sourceRoot 'Animation.json') -Raw | ConvertFrom-Json
if ($cfg.asset -cne 'Generator' -or $cfg.artVersion -cne 'R10 v4' -or $cfg.schemaVersion -ne 1 -or
    ($cfg.canvas -join ',') -ne '512,512' -or ($cfg.anchor -join ',') -ne '256,256' -or
    $cfg.clocks.rotor.frames -ne 120 -or $cfg.clocks.beacon.frames -ne 60) { throw 'Expected Generator R10 v4' }
$files = [ordered]@{'Animation.json'=''; 'LICENSE.txt'=''; 'icon.png'='128,128'}
foreach ($state in 'Normal','Damaged','Ruin') {
    $files["Shadow/$state.png"] = '512,512'
    foreach ($light in 'Day','Night') {
        $files["Base/$light/$state/Body.png"] = '512,512'
        if ($state -eq 'Ruin') { continue }
        $track = $cfg.states.$state.$light.rotor
        if (($track.offset -join ',') -ne '163,67' -or ($track.grid -join ',') -ne '10,12' -or
            ($track.cell -join ',') -ne '192,144') { throw 'Unexpected rotor geometry' }
        $files["Sheets/$light/$state/Rotor.png"] = '1920,1728'
    }
    if ($state -ne 'Ruin') {
        $parts = $cfg.states.$state.Night.beacon.parts
        if (($parts[0].offset -join ',') -ne '78,130' -or ($parts[1].offset -join ',') -ne '362,130') {
            throw 'Unexpected beacon geometry'
        }
        $files["Base/Night/$state/BodyUnlit.png"] = '512,512'
        $files["Sheets/Night/$state/Beacon.png"] = '864,720'
    }
}
$rows = foreach ($name in $files.Keys) {
    $file = Join-Path $sourceRoot $name
    $raw = [IO.File]::ReadAllBytes($file)
    if (!$raw.Length -or $raw.Length -gt 16MB) { throw "Bad size for $name" }
    if ($files[$name]) {
        $w = [Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($raw,16))
        $h = [Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($raw,20))
        if ([Convert]::ToHexString($raw,0,8) -cne '89504E470D0A1A0A' -or "$w,$h" -ne $files[$name]) {
            throw "Bad PNG geometry in $name"
        }
    }
    [Convert]::ToHexString([Security.Cryptography.SHA256]::HashData($raw)) + "  $prefix$name"
}
foreach ($name in $files.Keys) {
    $to = Join-Path $assets "$prefix$name"
    $null = [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($to))
    [IO.File]::Copy((Join-Path $sourceRoot $name),$to,$true)
}
$keep = @($existing | Where-Object { $_ -notmatch '  structures/generator/' })
[IO.File]::WriteAllLines("$inventory.new",[string[]]($keep + $rows))
[IO.File]::Move("$inventory.new",$inventory,$true)
Write-Output "Generator R10 v4 imported, $($rows.Count) files, $($keep.Count) previous assets preserved."
