@echo off
setlocal EnableExtensions DisableDelayedExpansion
rem Read only. Look for MSVC outside PATH as well as a Developer Command Prompt.
set "vswhere=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
set "vshome="
set "cmakebin="
set "compiler="
set "sdk="
set "kits=%WindowsSdkDir%"
set "missing=0"
echo === A02 Windows tool inventory ===
ver
echo VS Code
where code.cmd 2>nul || echo Not on PATH
echo Git
where git.exe 2>nul || echo Not on PATH
echo Node
where node.exe 2>nul || echo Not on PATH
echo Python ^(a WindowsApps alias alone does not confirm an interpreter^)
where python.exe 2>nul || echo Not on PATH
where py.exe 2>nul
echo .NET SDK and desktop runtimes ^(editor only^)
where dotnet.exe >nul 2>nul && (
    dotnet --list-sdks
    dotnet --list-runtimes | findstr /i WindowsDesktop
)
if exist "%vswhere%" (
    for /f "usebackq delims=" %%V in (`"%vswhere%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vshome=%%V"
)
for /f "delims=" %%C in ('where cmake.exe 2^>nul') do if not defined cmakebin set "cmakebin=%%C"
if defined vshome (
    echo Visual Studio or Build Tools detected
    if not defined cmakebin if exist "%vshome%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" set "cmakebin=%vshome%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
    for /d %%D in ("%vshome%\VC\Tools\MSVC\*") do if exist "%%D\bin\Hostx64\x64\cl.exe" if exist "%%D\bin\Hostx64\x64\link.exe" set "compiler=%%D\bin\Hostx64\x64\cl.exe"
)
if not defined compiler for /f "delims=" %%C in ('where cl.exe 2^>nul') do if exist "%%~dpClink.exe" set "compiler=%%C"
if not defined kits for /f "tokens=2,*" %%A in ('reg query "HKLM\SOFTWARE\Microsoft\Windows Kits\Installed Roots" /v KitsRoot10 2^>nul') do set "kits=%%B"
if not defined kits set "kits=%ProgramFiles(x86)%\Windows Kits\10"
for /d %%K in ("%kits%\Include\10.*") do (
    if exist "%%K\um\Windows.h" if exist "%%K\ucrt\stdio.h" if exist "%kits%\Lib\%%~nxK\um\x64\kernel32.lib" if exist "%kits%\Lib\%%~nxK\ucrt\x64\ucrt.lib" if exist "%kits%\bin\%%~nxK\x64\rc.exe" set "sdk=%%~nxK"
)
if defined cmakebin (
    echo Found "%cmakebin%"
    "%cmakebin%" --version
) else (
    echo MISSING CMake ^(need 3.21 or newer^)
    set "missing=1"
)
if defined compiler (
    echo Found MSVC with linker "%compiler%"
) else (
    echo MISSING MSVC with linker
    set "missing=1"
)
if defined sdk (
    echo Found Windows SDK x64 with RC "%sdk%"
) else (
    echo MISSING Windows SDK x64 with RC
    set "missing=1"
)
if "%missing%"=="1" (
    echo Incomplete MSVC prerequisites. See docs/phase-a/A02.md.
    exit /b 1
)
echo Tools detected. Confirm versions and generator with CMake configure, build and CTest.
exit /b 0
