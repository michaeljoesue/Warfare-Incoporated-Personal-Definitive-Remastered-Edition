#requires -Version 7.2
[CmdletBinding()]
param([Parameter(Mandatory)][string]$GameDirectory,
      [Parameter(Mandatory)][string]$OutputDirectory,
      [ValidateSet('GPU','CPU','Legacy','Reject')][string[]]$Cases=@('Reject','GPU'),
      [ValidateRange(1,10)][int]$Repeat=1,
      [switch]$MeasureMemory,
      [switch]$R1C)
$ErrorActionPreference='Stop'
$bin=(Resolve-Path -LiteralPath $GameDirectory).ProviderPath
$exe=Join-Path $bin 'wi_front.exe'
$root=[IO.Path]::GetFullPath($OutputDirectory,(Get-Location).ProviderPath)
if (Test-Path -LiteralPath $root) {throw 'Select a fresh output directory'}
if ($root.StartsWith("$bin\",[StringComparison]::OrdinalIgnoreCase)) {throw 'Keep evidence outside the game'}
$null=New-Item -ItemType Directory -Path $root
$prefix=if ($R1C) {'--r1c-'} else {'--r1b-'}
$prior=@{}
foreach ($key in 'APPDATA','LOCALAPPDATA','SDL_AUDIO_DRIVER','SDL_VIDEODRIVER') {
    $prior[$key]=[Environment]::GetEnvironmentVariable($key)
}
function Invoke-YardReview([string]$dir,[string]$file,[string]$arg,[string]$expected) {
    $env:APPDATA=$dir
    $env:LOCALAPPDATA=$dir
    $env:SDL_AUDIO_DRIVER='dummy'
    $env:SDL_VIDEODRIVER=if ($arg.EndsWith('-gpu')) {$null} else {'dummy'}
    $out=Join-Path $dir 'result.txt'
    $err=Join-Path $dir 'err.txt'
    $timer=[Diagnostics.Stopwatch]::StartNew()
    $proc=Start-Process -FilePath $file -ArgumentList $arg -WorkingDirectory $dir -WindowStyle Hidden -PassThru -RedirectStandardOutput $out -RedirectStandardError $err
    $peak=0L
    $dedicated=$null
    $shared=$null
    $last=-1
    while (!$proc.WaitForExit(150)) {
        $proc.Refresh()
        $peak=[Math]::Max($peak,$proc.PeakWorkingSet64)
        if ($MeasureMemory -and $timer.Elapsed.TotalSeconds-$last -ge 1) {
            $last=$timer.Elapsed.TotalSeconds
            $pages=Get-CimInstance -ClassName Win32_PerfFormattedData_GPUPerformanceCounters_GPUProcessMemory -ErrorAction SilentlyContinue |
                Where-Object { $_.Name -like "pid_$($proc.Id)_*" }
            if ($pages) {
                $dedicated=[Math]::Max([long]$dedicated,[long]($pages|Measure-Object DedicatedUsage -Sum).Sum)
                $shared=[Math]::Max([long]$shared,[long]($pages|Measure-Object SharedUsage -Sum).Sum)
            }
        }
        if ($timer.Elapsed.TotalMinutes -gt 12) {
            if (!$proc.HasExited) {$proc.Kill();$proc.WaitForExit()}
            throw "Timeout in $arg"
        }
    }
    $proc.WaitForExit()
    $summary=[ordered]@{
        option=$arg;exit=$proc.ExitCode;seconds=$timer.Elapsed.TotalSeconds;workingBytes=$peak
        dedicatedBytes=$dedicated;sharedBytes=$shared;exe=(Get-FileHash -LiteralPath $file).Hash
        pictures=@(Get-ChildItem -LiteralPath $dir -Filter '*.png' -Recurse -File).Count
    }
    $summary|ConvertTo-Json|Set-Content -LiteralPath (Join-Path $dir 'run.json') -Encoding utf8
    $summary|ConvertTo-Json -Compress
    $stderr=Get-Content -LiteralPath $err -Raw
    if ($expected) {
        if ($proc.ExitCode -ne 1 -or $stderr -notmatch $expected) {throw "Expected rejection $expected"}
        Write-Output $stderr
        return
    }
    Get-Content -LiteralPath $err -Tail 6
    if ($proc.ExitCode) {Get-Content -LiteralPath $out -Tail 6;throw "Failed $arg"}
    $result=Get-Content -LiteralPath $out
    $result|Where-Object {$_ -match 'loaded|PERF|driver=|tail '}
    $count=if ($arg.StartsWith('--r1c-')) {3} else {6}
    if (@($result|Where-Object {$_ -match '^R1 PERF '}).Count -ne $count) {throw 'Missing benchmark'}
    if ($arg.StartsWith($prefix)) {
        $loaded=[regex]::Match(($result -join " "),'loaded ConstructionYard-(T(?:01|04|06|69|71)) 0 Normal ')
        $version=$loaded.Groups[1].Value
        if (!$loaded.Success -or !($result -match "^$version hybrid motion-477 .*explicit=0 ")) {throw 'Missing yard evidence'}
        if ($R1C) {
            foreach ($sample in @{'no-funds'=1;resumed=2;outage=2}.GetEnumerator()) {
                if (!($result -match "^R1 hybrid $($sample.Key) .*yards=2 arcs=$($sample.Value) ")) {
                    throw "Unexpected weld count during $($sample.Key)"
                }
            }
        }
    }
}
try {
    foreach ($case in $Cases) {
        if ($case -eq 'Reject') {
            foreach ($bad in 'missing','version','channel') {
                $dest=Join-Path $root $bad
                $null=New-Item -ItemType Directory -Path "$dest/assets/r1b"
                Copy-Item -LiteralPath $exe,"$bin/SDL3.dll" -Destination $dest
                $target="$dest/assets/r1b/yard.r1a"
                if ($bad -eq 'version') {Set-Content -LiteralPath $target -Value 'unsupported'}
                if ($bad -eq 'channel') {
                    $content=[IO.File]::ReadAllBytes("$bin/assets/r1b/yard.r1a")
                    $content[130]=$content[130] -bxor 1
                    [IO.File]::WriteAllBytes($target,$content)
                }
                $pattern=@{missing='missing assets';version='wrong size or version';channel='corrupt channels'}
                Invoke-YardReview $dest "$dest/wi_front.exe" ($prefix+'software') $pattern[$bad]
            }
            continue
        }
        for ($i=1;$i -le $Repeat;$i++) {
            $dir=Join-Path $root "$case-$i"
            $null=New-Item -ItemType Directory -Path $dir
            $flags=@{GPU=($prefix+'gpu');CPU=($prefix+'software');Legacy='--r1-gpu'}
            Invoke-YardReview $dir $exe $flags[$case] ''
        }
    }
} finally {
    foreach ($key in $prior.Keys) {[Environment]::SetEnvironmentVariable($key,$prior[$key])}
}
