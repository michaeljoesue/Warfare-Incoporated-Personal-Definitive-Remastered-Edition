# Run from the checkout root after the Windows tests. Copies just what the
# player needs, then plays the window test again from an empty folder.
$ErrorActionPreference = 'Stop'
$build = 'build/win-x64'
$license = Get-ChildItem -Path "$env:RUNNER_TEMP/sdl3" -Recurse -Filter LICENSE.txt | Select-Object -First 1
if (-not $license) { throw 'SDL license missing' }
New-Item -ItemType Directory -Path game | Out-Null
Copy-Item -LiteralPath "$build/Release/wi_front.exe","$build/Release/SDL3.dll" -Destination game
Copy-Item -LiteralPath $license.FullName -Destination game/SDL-LICENSE.txt
Copy-Item -LiteralPath docs/sandbox.txt,docs/skirmish.txt -Destination game
$docCheck = @('tools/check_docs.py', '--package', 'game')
if ($env:GITHUB_ACTIONS -eq 'true') { $docCheck += '--ci' }
& python @docCheck
if ($LASTEXITCODE -ne 0) { throw 'Documentation or staged guide check failed' }
Copy-Item -LiteralPath maps/TwinFords.map -Destination game
Copy-Item -LiteralPath maps/DeltaReach.map,maps/GlacierPass.map,maps/EmberBasin.map -Destination game

$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_AUDIO_DRIVER = 'dummy'
$outside = New-Item -ItemType Directory -Path (Join-Path $env:RUNNER_TEMP 'check')
$app = (Resolve-Path game/wi_front.exe).Path
$process = Start-Process -FilePath $app -ArgumentList '--smoke' -WorkingDirectory $outside.FullName -WindowStyle Hidden -PassThru
if (-not $process.WaitForExit(60000)) { throw 'Window test timed out' }
if ($process.ExitCode -ne 0) { throw "Window test returned $($process.ExitCode)" }
$images = @(Get-ChildItem -LiteralPath $outside.FullName -Filter '*.png')
if ($images.Count -ne 22) { throw "Expected 22 screenshots, found $($images.Count)" }
foreach ($image in $images) {
    if ((Get-FileHash -LiteralPath $image.FullName).Hash -ne (Get-FileHash -LiteralPath "$build/$($image.Name)").Hash) {
        throw "$($image.Name) differs from the build"
    }
}
if (@(Get-ChildItem -LiteralPath game -Force).Count -ne 9) { throw 'Unexpected game payload' }
Write-Host 'Game staged and replayed'
