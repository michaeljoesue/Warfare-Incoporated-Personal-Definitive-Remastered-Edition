#requires -Version 7.2
# Import a private R21 atlas set or a legacy R11 pack. Convert the JSON tracks to bounded numeric
# records so the game never needs to resolve paths or run scripts from the pack.
[CmdletBinding()]
param([Parameter(Mandatory)][string]$Source, [string]$IconSource)
$ErrorActionPreference = 'Stop'
$root = (Resolve-Path -LiteralPath $Source).ProviderPath
if (Test-Path -LiteralPath "$root/../512x512/Manifest.json") { $root = Split-Path -Parent $root }
if ($IconSource) { $IconSource = (Resolve-Path -LiteralPath $IconSource).ProviderPath }
if (!(Test-Path -LiteralPath "$root/512x512/Manifest.json") -and !(Test-Path -LiteralPath "$root/Manifest.json") -and (Test-Path -LiteralPath "$root/../Manifest.json")) {
    $root = Split-Path -Parent $root
}
$assets = (Resolve-Path -LiteralPath (Join-Path (Split-Path -Parent $PSScriptRoot) 'assets')).ProviderPath
$prefix = 'structures/generator/'
$inventory = Join-Path $assets 'SHA256SUMS'
$existing = [IO.File]::ReadAllLines($inventory)
$files = [ordered]@{}
$digests = @{}
$rigs = [ordered]@{}
function Read-GeneratorLevel([string]$root, [int]$size, [int]$release) {
    $outPrefix = if ($size -eq 512) { '' } else { "${size}x${size}/" }
    $hashes = @{}
    foreach ($line in [IO.File]::ReadAllLines("$root/SHA256SUMS.txt")) {
        if ($line -notmatch '^([0-9a-f]{64})  (.+)$') { throw 'Malformed source inventory' }
        $hashes.Add(($Matches[2] -creplace '^Generator/',''),$Matches[1])
    }
    $folder = if (Test-Path -LiteralPath "$root/Generator/Lights.json") { "$root/Generator" } else { $root }
    function Read-CheckedAsset([string]$name) {
        $base = if ($name -in 'LICENSE.txt','Manifest.json') { $root } else { $folder }
        $path = Join-Path $base $name
        if (!$IconSource -and $name.StartsWith('Icons/') -and !(Test-Path -LiteralPath $path)) {
            # T38 stores all resolutions' shared icons beside the tier directories.
            $path = Join-Path (Split-Path -Parent $root) $name
        }
        if ($IconSource -and $name.StartsWith('Icons/')) {
            # An explicitly supplied standalone icon set has its own identity.
            # Pin each file before decoding and check it again after staging.
            $path = Join-Path $IconSource $name.Substring(6)
            $hashes[$name] = (Get-FileHash -LiteralPath $path).Hash
        }
        $file = Get-Item -LiteralPath $path
        if (!$file.Length -or $file.Length -gt 16MB -or (Get-FileHash -LiteralPath $path).Hash -ne $hashes[$name]) {
            throw "Missing or changed Generator asset $name"
        }
        $files["$outPrefix$name"] = $path
        $digests["$outPrefix$name"] = $hashes[$name]
        return $path
    }
    function Read-Metadata([string]$name) {
        Get-Content -Raw -LiteralPath (Read-CheckedAsset $name) | ConvertFrom-Json -AsHashtable
    }
    function Read-Picture([string]$name,[int]$type,[int]$side=$size) {
        $raw = [IO.File]::ReadAllBytes((Read-CheckedAsset $name))
        $w = [Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($raw,16))
        $h = [Net.IPAddress]::NetworkToHostOrder([BitConverter]::ToInt32($raw,20))
        if ([Convert]::ToHexString($raw,0,8) -cne '89504E470D0A1A0A' -or $raw[24] -ne 8 -or $raw[25] -ne $type -or
            $w -lt 1 -or $h -lt 1 -or $w -gt 4096 -or $h -gt 4096 -or ($side -and ($w -ne $side -or $h -ne $side))) {
            throw "Bad PNG format in $name"
        }
        if (!$side) { return $w,$h }
    }
    $manifest = Read-Metadata 'Manifest.json'
    $gen = $manifest.buildings.Generator
    if ($manifest.formatVersion -ne 1 -or $manifest.release -ne $release -or $manifest.fps -ne 30 -or
        ($gen.canvas -join ',') -ne "$size,$size" -or ($gen.anchorPx -join ',') -ne "$($size/2),$($size/2)" -or
        $gen.lights -cne 'Lights.json' -or $gen.lampWeights -cne 'LampWeights/Mapping.json') { throw "Invalid Generator R$release ($size)" }
    $null = Read-CheckedAsset 'LICENSE.txt'
    $lights = Read-Metadata 'Lights.json'
    $mapping = Read-Metadata 'LampWeights/Mapping.json'
    if ($lights.blink.gains.Count -ne 30 -or !$lights.blink.nightOnly -or !$lights.blink.independentOfMainPower -or
        $lights.blink.durationSeconds -ne 1 -or $mapping.indexBase -ne 0) { throw 'Unexpected light controls' }
    $rig = [Collections.Generic.List[string]]::new()
    $rig.Add("Generator-R$release")
    $rig.Add(($lights.blink.gains -join ' '))
    if ($release -eq 21) {
        $cool = $lights.cool
        if ($cool.fps -ne 30 -or $cool.frameCount -ne 14 -or $cool.gains.Count -ne 14 -or
            $cool.pulseTicks -ne 6 -or $cool.gapTicks -ne 8 -or !$cool.requiresMainPower -or
            !$cool.synchronous -or ($cool.states -join ',') -cne 'Normal' -or
            ($cool.sides -join ',') -cne 'indicator-L,indicator-R') { throw 'Unexpected entrance light track' }
        for ($i=0; $i -lt 14; $i++) {
            if ($cool.gains[$i] -lt 0 -or $cool.gains[$i] -gt 1 -or
                (($cool.gains[$i] -gt 0) -ne ($i -lt 6))) { throw 'Invalid entrance light pulse' }
        }
        $rig.Add(($cool.gains -join ' '))
    }
    if ($size -eq 512) {
        foreach ($s in 64,128,256) {
            $icon = $gen.icons.variants["$s"]
            if ($icon.rgba -cne "Icons/$s/icon.png" -or $icon.teamColor -cne "Icons/$s/TeamColor.png") { throw 'Unexpected icons' }
            Read-Picture $icon.rgba 6 $s
            Read-Picture $icon.teamColor 0 $s
        }
    }
    $channels = @{ Off=6; Power=2; TeamColor=0; Emissive=0; Beacon=2; BeaconMask=0 }
    if ($release -eq 21) { $channels.Cool = 2; $channels.CoolMask = 0 }
    foreach ($state in 'Normal','Damaged','Ruin') {
        if ($state -ne 'Ruin') {
            if ($mapping.files.$state -cne "$state.png") { throw 'Unexpected weight map' }
            Read-Picture "LampWeights/$state.png" 2
            $lamps = @($mapping.states.$state)
            $signals = @($lights.states.$state | Where-Object circuit -eq 'beacon')
            if ($lamps.Count -ne $(if ($state -eq 'Normal') {9} else {5}) -or $signals.Count -ne 2) { throw 'Lamp count' }
            if ($lamps[-2].id -cne 'foot-L' -or $lamps[-1].id -cne 'foot-R' -or
                $lamps[-2].tint -cne 'amber' -or $lamps[-1].tint -cne 'amber') { throw 'Unexpected Generator foot lamps' }
            foreach ($point in ($lamps + $signals)) {
                $match = @($lights.states.$state | Where-Object id -eq $point.id)
                if ($match.Count -ne 1 -or ($point.centroidPx -join ',') -ne ($match[0].centroidPx -join ',')) { throw 'Lamp position' }
                $rig.Add("$($point.tint) $($point.centroidPx -join ' ')")
            }
        }
        foreach ($time in 'Day','Night') {
            $dir = "$state/$time"
            $variant = $gen.variants[$dir]
            foreach ($layer in $channels.Keys) {
                if ($variant.bases.$layer -cne "$dir/$layer.png") { throw "Unexpected layer $dir/$layer" }
                Read-Picture $variant.bases.$layer $channels[$layer]
            }
            if ($state -eq 'Ruin') {
                if (!$variant.static) { throw 'Expected static ruin' }
                continue
            }
            if ($variant.clips.Rotor.path -cne "$dir/Rotor.json") { throw 'Rotor path' }
            $clip = Read-Metadata "$dir/Rotor.json"
            if ($clip.frames.Count -ne 60 -or $clip.rpm -ne 30 -or $clip.fps -ne 30 -or
                $clip.direction -cne 'clockwise' -or !$clip.loop) { throw "Bad rotor track $dir" }
            foreach ($layer in 'Off','Power','Emissive') {
                $sheet = "$dir/Sheets/Rotor/$layer/0000.png"
                $w,$h = Read-Picture $sheet $channels[$layer] 0
                $first = $clip.frames[0].layers.$layer
                $x,$y = $first.at
                $cw,$ch = $first.size
                if ($x -lt 0 -or $y -lt 0 -or $cw -lt 1 -or $ch -lt 1 -or $x+$cw -gt $size -or $y+$ch -gt $size) { throw 'Patch bounds' }
                $rig.Add("$w $h $x $y $cw $ch")
                for ($i=0; $i -lt 60; $i++) {
                    $f = $clip.frames[$i]
                    $patch = $f.layers.$layer
                    $u,$v,$pw,$ph = $patch.rect
                    if ($f.index -ne $i -or $patch.sheet -cne $sheet -or $patch.op -cne 'replace' -or
                        ($patch.at -join ',') -ne "$x,$y" -or ($patch.size -join ',') -ne "$cw,$ch" -or
                        $pw -ne $cw -or $ph -ne $ch -or $u -lt 0 -or $v -lt 0 -or $u+$cw -gt $w -or $v+$ch -gt $h) {
                        throw "Invalid $dir $layer frame $i"
                    }
                    $rig.Add("$u $v")
                }
            }
        }
    }
    $rigs["${outPrefix}rig.txt"] = $rig
}
if (Test-Path -LiteralPath "$root/512x512/Manifest.json") {
    $version = 21
    foreach ($size in 512,256,128) { Read-GeneratorLevel "$root/${size}x${size}" $size $version }
} else {
    $version = 11
    Read-GeneratorLevel $root 512 $version
}

# Stage the entire replacement before switching. Reject edits to the previous
# pack and leave other buildings and user files alone.
$live = Join-Path $assets 'structures/generator'
$parent = Split-Path -Parent $live
$null = [IO.Directory]::CreateDirectory($parent)
foreach ($dir in $assets,$parent,$live) {
    if ((Test-Path -LiteralPath $dir) -and ((Get-Item -LiteralPath $dir).Attributes -band [IO.FileAttributes]::ReparsePoint)) {
        throw "Linked asset path $dir"
    }
}
$previous = @($existing | Where-Object { $_ -match '  structures/generator/' })
$keep = @($existing | Where-Object { $_ -notmatch '  structures/generator/' })
$hadPack = Test-Path -LiteralPath $live
if ($hadPack) {
    $oldFiles = @(Get-ChildItem -File -Force -Recurse -LiteralPath $live)
    if ($oldFiles.Count -ne $previous.Count) { throw 'Untracked Generator files' }
    foreach ($old in $oldFiles) {
        $name = [IO.Path]::GetRelativePath($live,$old.FullName).Replace('\','/')
        if ("$((Get-FileHash -LiteralPath $old.FullName).Hash)  $prefix$name" -notin $previous) {
            throw "Changed Generator asset $name"
        }
    }
}
$id = [guid]::NewGuid().ToString('N')
$stage = "$live-$id"
$backup = "$stage-old"
$rows = foreach ($name in $files.Keys) {
    $dest = Join-Path $stage $name
    $null = [IO.Directory]::CreateDirectory([IO.Path]::GetDirectoryName($dest))
    [IO.File]::Copy($files[$name],$dest)
    $digest = (Get-FileHash -LiteralPath $dest).Hash
    if ($digest -ne $digests[$name]) { throw "Copy failed $name" }
    "$digest  $prefix$name"
}
foreach ($name in $rigs.Keys) {
    $dest = Join-Path $stage $name
    [IO.File]::WriteAllLines($dest,$rigs[$name])
    $rows += "$((Get-FileHash -LiteralPath $dest).Hash)  $prefix$name"
}
[IO.File]::WriteAllLines("$inventory.$id",[string[]]($keep + $rows))
if ($hadPack) { [IO.Directory]::Move($live,$backup) }
try {
    [IO.Directory]::Move($stage,$live)
    [IO.File]::Move("$inventory.$id",$inventory,$true)
} catch {
    if ([IO.Directory]::Exists($live)) { [IO.Directory]::Move($live,$stage) }
    if ($hadPack) { [IO.Directory]::Move($backup,$live) }
    throw
}
if ($hadPack) {
    $resolved = (Resolve-Path -LiteralPath $backup).ProviderPath
    if ($resolved -cne $backup -or !(Split-Path -Parent $resolved).Equals($parent)) { throw 'Backup path' }
    Remove-Item -Recurse -LiteralPath $resolved -Force
}
Write-Output "Generator R$version imported, $($rows.Count) files, $($keep.Count) other assets preserved."
