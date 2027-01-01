#requires -Version 7.2
[CmdletBinding()]
param([Parameter(Mandatory)][string]$GameDirectory,
      [Parameter(Mandatory)][string]$OutputDirectory,
      [ValidateSet('GPU','CPU','Film','Reject')][string[]]$Cases=@('Reject','GPU'),
      [ValidateRange(1,10)][int]$Repeat=1,
      [switch]$MeasureMemory)
$ErrorActionPreference='Stop'
$bin=(Resolve-Path -LiteralPath $GameDirectory).ProviderPath
$exe=Join-Path $bin 'wi_front.exe'
$root=[IO.Path]::GetFullPath($OutputDirectory,(Get-Location).ProviderPath)
if (Test-Path -LiteralPath $root) {throw 'Select a fresh output directory'}
if ($root.StartsWith("$bin\",[StringComparison]::OrdinalIgnoreCase)) {throw 'Keep evidence outside the game'}
$null=New-Item -ItemType Directory -Path $root
$prefix='--r1c-sites-'
# Match the active yard selected by the engine, even if files from
# another generation also exist. The loader still validates all digests.
$versions=switch ((Get-FileHash -LiteralPath "$bin/assets/r1b/yard.r1a").Hash) {
    'ccf2bce9dfffb20ba213d6089c6b600b3cc81b8870e68c0e25fa727be912600f' {'T10','T10','T10'}
    'bf94788c35252da60ea2c607b582e9f979ec6247232001e183d1a23ace34c12b' {'T06','T06','T06'}
    '652aa1ad463a2d97d4653a09cdfd6739e029050b3ce89e105e269803811946de' {'T04','T04','T04'}
    '34dbffd32ec7c67c0ccc6b26bc11cc84f8a11ef79876bab5731723ae52d685bd' {'T01','T01','T01'}
    '0063d5dbf084f7e031ac07e009fa7c1bc2b1ab0274f315f768532be97a2a0335' {'T69','T65','T34'}
    default {throw 'Unrecognized four-site yard'}
}
$generator="Generator-$($versions[0]).r1a"
$barracks="Barracks-$($versions[1]).r1a"
$prior=@{}
foreach ($key in 'APPDATA','LOCALAPPDATA','SDL_AUDIO_DRIVER','SDL_VIDEODRIVER','WI_SITES_FILM') {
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
    $competing=0
    $peak=0L
    $dedicated=$null
    $shared=$null
    $last=-1
    while (!$proc.WaitForExit(150)) {
        $proc.Refresh()
        if(Get-Process -Name blender -ErrorAction SilentlyContinue){$competing++}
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
        option=$arg;exit=$proc.ExitCode;seconds=$timer.Elapsed.TotalSeconds;workingBytes=$peak;concurrent=$competing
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
    $result|Where-Object {$_ -match 'STATIONS|SITE night |SITE .*release '}
    foreach ($asset in "Generator-$($versions[0])","Barracks-$($versions[1])","WarFactory-$($versions[2])") {
        if (!($result -match "^R1-C loaded $asset 0 Normal ")) {throw "Missing $asset evidence"}
    }
    if ($versions[0] -in 'T04','T06','T10' -and !($result -match "^$($versions[0]) production, cancel, damage and emergency circuits OK")) {
        throw "Missing $($versions[0]) circuit checks"
    }
    if (!($result -match '^STATIONS verified ')) {throw 'Missing live queue checks'}
    if ($arg.EndsWith('-gpu') -and !$env:WI_SITES_FILM -and @($result|Where-Object {$_ -match '^STATIONS zoom='}).Count -ne 3){throw 'Missing timings'}
}
try {
    foreach ($case in $Cases) {
        $env:WI_SITES_FILM=if($case -eq 'Film'){'1'}else{$null}
        if ($case -eq 'Reject') {
            foreach ($bad in 'missing','version','channel') {
                $dest=Join-Path $root $bad
                $null=New-Item -ItemType Directory -Path "$dest/assets/r1b"
                Copy-Item -LiteralPath $exe,"$bin/SDL3.dll" -Destination $dest
                Copy-Item -LiteralPath "$bin/assets/r1b/yard.r1a" -Destination "$dest/assets/r1b"
                $target="$dest/assets/r1b/$generator"
                if($bad -eq 'version') {Copy-Item -LiteralPath "$bin/assets/r1b/$barracks" -Destination $target}
                if($bad -eq 'channel') {
                    $content=[IO.File]::ReadAllBytes("$bin/assets/r1b/$generator")
                    $content[130]=$content[130] -bxor 1
                    [IO.File]::WriteAllBytes($target,$content)
                }
                $patterns=@{missing='missing Generator';version='wrong size or version';channel='corrupt channels'}
                Invoke-YardReview $dest "$dest/wi_front.exe" ($prefix+'software') $patterns[$bad]
            }
            continue
        }
        for ($i=1;$i -le $Repeat;$i++) {
            $dir=Join-Path $root "$case-$i"
            $null=New-Item -ItemType Directory -Path $dir
            $flags=@{GPU=($prefix+'gpu');CPU=($prefix+'software');Film=($prefix+'gpu')}
            Invoke-YardReview $dir $exe $flags[$case] ''
        }
    }
} finally {
    foreach ($key in $prior.Keys) {[Environment]::SetEnvironmentVariable($key,$prior[$key])}
}
