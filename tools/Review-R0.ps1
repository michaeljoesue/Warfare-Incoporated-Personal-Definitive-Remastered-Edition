#requires -Version 7.2
# T07-R0. Run shipped game checks without opening the player's profile.
[CmdletBinding()]
param(
    [Parameter(Mandatory)][string]$GameDirectory,
    [Parameter(Mandatory)][string]$OutputDirectory,
    [ValidateSet('Library','Field','GPU','CPU','LightsGPU','LightsCPU','Smoke','TerrainGPU','TerrainCPU')][string[]]$Cases = @('Library','Field','GPU'),
    [ValidateRange(1,10)][int]$Repeat = 1,
    [string]$ExpectedExeHash,
    [string]$ExpectedAssetHash
)
$ErrorActionPreference = 'Stop'
$bin = (Resolve-Path -LiteralPath $GameDirectory).ProviderPath
$exe = Join-Path $bin 'wi_front.exe'
$inventory = Join-Path $bin 'assets/SHA256SUMS'
$exeHash = (Get-FileHash -LiteralPath $exe).Hash
if ($ExpectedExeHash -and $exeHash -ne $ExpectedExeHash) {throw 'Unexpected game executable'}
$assetHash = (Get-FileHash -LiteralPath $inventory).Hash
if ($ExpectedAssetHash -and $assetHash -ne $ExpectedAssetHash) {throw 'Unexpected asset inventory'}
$root = [IO.Path]::GetFullPath($OutputDirectory, (Get-Location).ProviderPath)
if ($root.TrimEnd([IO.Path]::DirectorySeparatorChar) -eq $bin -or $root.StartsWith($bin + [IO.Path]::DirectorySeparatorChar,[StringComparison]::OrdinalIgnoreCase)) {
    throw 'Use an output directory outside the game.'
}
if (Test-Path -LiteralPath $root) {throw 'Select an unused output directory to preserve prior runs.'}
$null = New-Item -ItemType Directory -Path $root
$map = @{Library='--check-library';Field='--review-library';GPU='--review-gpu';CPU='--review-software';LightsGPU='--t07-gpu';LightsCPU='--t07-software';Smoke='--smoke';TerrainGPU='--terrain-gpu';TerrainCPU='--terrain-software'}
$prior = @{}
foreach ($key in 'APPDATA','LOCALAPPDATA','SDL_AUDIO_DRIVER','SDL_VIDEODRIVER') {
    $prior[$key] = [Environment]::GetEnvironmentVariable($key)
}
try {
    for ($i=1; $i -le $Repeat; $i++) {
        foreach ($name in $Cases) {
            $dir = Join-Path $root "$name-$i"
            $null = New-Item -ItemType Directory -Path $dir
            $env:APPDATA=$dir
            $env:LOCALAPPDATA=$dir
            $env:SDL_AUDIO_DRIVER='dummy'
            $env:SDL_VIDEODRIVER=if ($name -in 'GPU','LightsGPU','TerrainGPU') {$null} else {'dummy'}
            $out = Join-Path $dir 'result.txt'
            $err = Join-Path $dir 'err.txt'
            $timer = [Diagnostics.Stopwatch]::StartNew()
            $proc = Start-Process -FilePath $exe -ArgumentList $map[$name] -WorkingDirectory $dir -WindowStyle Hidden -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
            $peak = 0L
            while (!$proc.WaitForExit(200)) {
                $proc.Refresh()
                $peak = [Math]::Max($peak,$proc.PeakWorkingSet64)
                if ($timer.Elapsed.TotalMinutes -gt 12) {
                    if (!$proc.HasExited) {$proc.Kill(); $proc.WaitForExit()}
                    throw "Timeout in $name"
                }
            }
            $proc.WaitForExit()
            $timer.Stop()
            $photos = @(Get-ChildItem -LiteralPath $dir -Filter '*.png' -File -Recurse)
            $summary = [ordered]@{
                command=$map[$name];exe=$exeHash;inventory=$assetHash;round=$i
                exit=$proc.ExitCode;screens=$photos.Count;seconds=[math]::Round($timer.Elapsed.TotalSeconds,2)
                peakWorkingSetBytes=$peak;logSha256=(Get-FileHash -LiteralPath $out).Hash
            }
            $summary | ConvertTo-Json | Set-Content -LiteralPath (Join-Path $dir 'run.json') -Encoding utf8
            Write-Output "$name-$i exit=$($proc.ExitCode) screenshots=$($photos.Count) seconds=$($summary.seconds)"
            if ($proc.ExitCode -ne 0) {
                Get-Content -LiteralPath $err -Tail 5
                throw "Failed game check $name"
            }
            $log = Get-Content -LiteralPath $out -Raw
            if ($name -in 'Library','Field' -and $log -notmatch 'missing=0 rejected=0 failed=0') {throw 'Incomplete library'}
            if ($name -eq 'Smoke' -and $log -notmatch 'MENU keys=ok') {throw 'Missing smoke results'}
            if ($name -notin 'Library','Smoke' -and !$photos.Count) {throw 'Missing visual output'}
            if ($name -in 'CPU','GPU' -and $log -notmatch 'RENDER complete') {throw 'Incomplete rendering review'}
            if ($name -in 'TerrainGPU','TerrainCPU') {
                $driver = [int]($name -eq 'TerrainGPU')
                foreach ($surface in 'GRASSLAND','SNOW','DESERT') {
                    if ($log -notmatch "(?m)^GROUND $surface gpu=$driver ") {throw "Missing $surface renderer"}
                    foreach ($zoom in 100,150,300) {
                        if ($log -notmatch "(?m)^GROUND PERF $surface zoom=$zoom ") {throw "Missing $surface $zoom"}
                    }
                }
            }
            if ($name -in 'LightsGPU','LightsCPU' -and $log -notmatch 'PAIR pair-270-resumed') {throw 'Missing directional lighting samples'}
        }
    }
} finally {
    foreach ($key in $prior.Keys) {[Environment]::SetEnvironmentVariable($key,$prior[$key])}
}
