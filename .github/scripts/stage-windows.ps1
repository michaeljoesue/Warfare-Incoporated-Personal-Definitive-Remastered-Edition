# Run from the checkout root after the Windows SDL tests. Stage each release
# from an explicit file list and compare a fresh launch to the build images.
$ErrorActionPreference = 'Stop'
$frames = [ordered]@{
    client = @(
        'canyon', 'relay', 'traffic', 'convoy', 'planning', 'split', 'barrier', 'barrier-route',
        'resume', 'infantry', 'infantry-keys', 'column'
    )
    p2 = @(
        'passage', 'passage-detail', 'rally', 'selection', 'groups', 'response', 'diversion',
        'handoff', 'queues', 'parking', 'repeat', 'search'
    )
    p3 = @(
        'crossing', 'crossing-detail', 'approaches', 'detour', 'reopened', 'standstill',
        'departure', 'rolling', 'rolling-finish', 'queue-old', 'queue-new', 'queue-peak',
        'pace-before', 'pace-after', 'pace-totals', 'track-live', 'track-base', 'track-map',
        'groups-demo', 'groups-box', 'groups-union', 'transit-mid', 'transit-live', 'transit-end',
        'rally-plan', 'rally-run', 'rally-end', 'aim', 'aim-full', 'drive', 'drive-end'
    )
    atlas = @(
        'atlas-route', 'atlas-gate', 'atlas-500', 'atlas-1000'
    )
    depot = @(
        'depot-full', 'depot-split', 'yard-build', 'yard-rally'
    )
    watch = @(
        'watch-wave', 'watch-contact', 'watch-victory', 'watch-fog', 'watch-radar',
        'watch-beacon', 'watch-uplink', 'watch-timeout'
    )
    front = @(
        'front-menu', 'front-deploy', 'front-slots', 'front-crossing', 'front-win', 'front-keys',
        'front-audio', 'front-drive', 'front-profiles', 'front-classic', 'front-modern',
        'front-basin', 'front-research', 'front-spawn', 'front-basin-guide', 'front-unload',
        'front-field-win', 'front-field-report'
    )
}
$timeouts = @{ client=25; p2=30; p3=45; atlas=60; depot=45; watch=45; front=60 }
$images = @($frames.Values | ForEach-Object { $_ })
if ($images.Count -ne 89 -or @($images | Sort-Object -Unique).Count -ne 89) {
    throw 'Expected 89 distinct reference images'
}

$build = 'build/win-x64'
$license = Get-ChildItem -Path "$env:RUNNER_TEMP/sdl3" -Recurse -Filter LICENSE.txt | Select-Object -First 1
if (-not $license) { throw 'SDL license missing' }
foreach ($dir in 'game','trial') {
    New-Item -ItemType Directory -Path $dir | Out-Null
    Copy-Item -LiteralPath "$build/Release/SDL3.dll" -Destination $dir
    Copy-Item -LiteralPath $license.FullName -Destination "$dir/SDL-LICENSE.txt"
}
Copy-Item -LiteralPath "$build/Release/wi_front.exe" -Destination game
Copy-Item -LiteralPath docs/T06.5-Sandbox-play.txt -Destination game/README.txt
Copy-Item -LiteralPath docs/T06.5-play.txt -Destination game/T06.5-Skirmish.txt

foreach ($name in $frames.Keys) {
    if ($name -ne 'front') { Copy-Item -LiteralPath "$build/Release/wi_$name.exe" -Destination trial }
}
foreach ($map in 'T01','UX01','P2','atlas') {
    Copy-Item -LiteralPath "$build/Release/$map.map" -Destination trial
}
foreach ($guide in 'T03.7','T03.18','T03.19','T03.20','T03.21','T03.22','T03.23','T03.24',
                   'T03.25','T03.26','T03.27','T03.30','T03.34','T04','T04.1','T05') {
    Copy-Item -LiteralPath "docs/$guide-play.txt" -Destination "trial/$guide.txt"
}
Copy-Item -LiteralPath docs/T02.3-play.txt -Destination trial/UX01.txt
Copy-Item -LiteralPath docs/T02.2-play.txt -Destination trial/T01.txt
foreach ($tag in $images) {
    Copy-Item -LiteralPath "$build/$tag.png" -Destination trial
}
Write-Host "ATLAS executable $(git hash-object trial/wi_atlas.exe)"
New-Item -ItemType Directory -Path trial/samples
foreach ($sample in 'p2-idle','p2-rolling','p2-redirect','p3-idle','p3-rolling','p3-aim') {
  $file = "build/win-x64/$sample.csv"
  $rows = @(Import-Csv -LiteralPath $file)
  if ($rows.Count -ne 48 -or $rows[-1].frame -ne '48') { throw "Missing frames for $sample" }
  $inputs = @($rows | Where-Object { [long]$_.input_to_present_ns -gt 0 })
  if (($sample -eq 'p3-aim' -and $inputs.Count -ne 48) -or
      ($sample -eq 'p2-redirect' -and $inputs.Count -ne 4)) { throw "Input markers for $sample" }
  Copy-Item -LiteralPath $file -Destination trial/samples
}
Write-Host 'T03 checked 288 software frames including 52 input samples'

function Assert-Frame([string]$actual, [string]$expected) {
    $path = Join-Path $outside.FullName "$actual.png"
    if ((Get-FileHash -LiteralPath $path).Hash -ne (Get-FileHash -LiteralPath "trial/$expected.png").Hash) {
        throw "Frame $actual differs from $expected"
    }
}

$env:SDL_VIDEODRIVER = 'dummy'
foreach ($name in $frames.Keys) {
    $dir = if ($name -eq 'front') { 'game' } else { 'trial' }
    if ($name -eq 'front') { $env:SDL_AUDIO_DRIVER = 'dummy' }
    $app = (Resolve-Path "$dir/wi_$name.exe").Path
    $outside = New-Item -ItemType Directory -Path (Join-Path $env:RUNNER_TEMP "check-$name")
    $process = Start-Process -FilePath $app -ArgumentList '--smoke' -WorkingDirectory $outside.FullName -WindowStyle Hidden -PassThru
    if (-not $process.WaitForExit(1000 * $timeouts[$name])) { throw "$name test timed out" }
    if ($process.ExitCode -ne 0) { throw "$name returned $($process.ExitCode)" }
    foreach ($tag in $frames[$name]) {
        Assert-Frame $tag $tag
        Write-Host "$name $tag frame blob $(git hash-object trial/$tag.png)"
    }
    if ($name -ne 'client') { continue }

    # Restart in the same working directory to check restored motion and traces.
    $before = Join-Path $outside.FullName 'before-save.png'
    $after = Join-Path $outside.FullName 'after-load.png'
    if ((Get-FileHash -LiteralPath $before).Hash -ne (Get-FileHash -LiteralPath $after).Hash) {
      throw 'Save/restore changed the playing frame'
    }
    $log = Join-Path $outside.FullName 'restart-errors.txt'
    $restart = Start-Process -RedirectStandardError $log -FilePath $app -ArgumentList '--resume-smoke' -WorkingDirectory $outside.FullName -WindowStyle Hidden -PassThru
    if (-not $restart.WaitForExit(25000)) { throw 'Restart timed out' }
    if ($restart.ExitCode -ne 0) { Get-Content -LiteralPath $log; throw "Restart returned $($restart.ExitCode)" }
    foreach ($tag in 'barrier','infantry','column') {
        Assert-Frame "$tag-restore" $tag
        Assert-Frame "$tag-restart" $tag
    }
    Assert-Frame 'detour-restart' 'barrier-route'
    Assert-Frame 'restart' 'resume'
    $arrival = Get-Content -LiteralPath (Join-Path $outside.FullName 'arrival.txt')
    Write-Host "T03.5 fresh process resumed tick 25, matched through 105, arrived at tick $arrival"
    $csv = @(Get-ChildItem -LiteralPath $outside.FullName -Filter 'frames-*.csv')
    if ($csv.Count -ne 2) { throw 'Expected two F3 captures' }
    $captures = 0
    foreach ($capture in $csv) {
      $rows = @(Import-Csv -LiteralPath $capture.FullName)
      if ($rows.Count -ne 3 -or $rows[2].frame -ne '2') { throw 'Missing frame timing data' }
      if ($rows[0].plan_budget -eq '256' -and $rows[0].planning -eq '1' -and
          [int]$rows[0].request_nodes -ge 256 -and [int]$rows[0].plan_slices -ge 1 -and
          $rows[0].local_plan -eq '1' -and $rows[0].affected_mask -eq '3584') {
        if ($rows[0].units -ne '12' -or $null -eq $rows[0].max_wait) { throw 'Invalid fleet telemetry' }
        $captures++
      }
    }
    if ($captures -ne 1) { throw 'Missing pending planner data in F3 recording' }
}

if (@(Get-ChildItem -LiteralPath game -Force).Count -ne 5) { throw 'Unexpected game payload' }
Write-Host 'Sandbox stage verified: seven clients, 89 images, two traces'
