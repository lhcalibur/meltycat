@echo off
setlocal
pushd "%~dp0"

if /i "%VSCMD_ARG_TGT_ARCH%"=="x64" goto compile

set "MELTYCAT_VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%MELTYCAT_VSWHERE%" goto missing
for /f "usebackq delims=" %%I in (`"%MELTYCAT_VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "MELTYCAT_VS=%%I"
if not defined MELTYCAT_VS goto missing
call "%MELTYCAT_VS%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto failed

:compile
rem MSVC 14.51 and later reject the legacy coroutine header selected by C++/WinRT in C++17.
set "MELTYCAT_COROUTINES="
for /f "tokens=1,2 delims=." %%A in ("%VCToolsVersion%") do (
    if %%A GTR 14 set "MELTYCAT_COROUTINES=/await:strict"
    if %%A EQU 14 if %%B GEQ 51 set "MELTYCAT_COROUTINES=/await:strict"
)
if not exist build mkdir build
powershell.exe -NoProfile -NonInteractive -Command ^
   "$ErrorActionPreference = 'Stop'; $version = $env:MELTYCAT_VERSION; if (-not $version) { $version = '0.0.0' };" ^
   "$match = [regex]::Match($version, '^([0-9]+(?:\.[0-9]+){0,3})(?:[-+][A-Za-z0-9.+-]+)?$');" ^
   "if (-not $match.Success) { throw 'MELTYCAT_VERSION must start with up to four numeric version parts.' };" ^
   "$parts = $match.Groups[1].Value.Split('.');" ^
   "$numbers = for ($i = 0; $i -lt 4; $i++) { if ($i -lt $parts.Count) { [uint16]$parts[$i] } else { 0 } }" ^
   "$quoted = [char]34 + $version + [char]34;" ^
   "Set-Content -LiteralPath 'build\meltycat-version.h' -Encoding ascii -Value ('#define MELTYCAT_VERSION ' + $quoted), ('#define MELTYCAT_VERSION_PARTS ' + ($numbers -join ','))"
if errorlevel 1 goto failed
rc /nologo /i build /fo build\meltycat.res src\meltycat.rc
if errorlevel 1 goto failed
cl /nologo /c /TC /std:c11 /O2 /MT /Gy /Gw /W3 /wd4244 /wd4305 /D_USE_MATH_DEFINES /Fo:build\ ^
   third_party\btt\src\BTT.c third_party\btt\src\DFT.c third_party\btt\src\Filter.c ^
   third_party\btt\src\STFT.c third_party\btt\src\Statistics.c third_party\btt\src\fastsin.c
if errorlevel 1 goto failed
lib /nologo /OUT:build\btt.lib build\BTT.obj build\DFT.obj build\Filter.obj build\STFT.obj build\Statistics.obj build\fastsin.obj
if errorlevel 1 goto failed
set "MELTYCAT_CXXFLAGS=/nologo /std:c++17 %MELTYCAT_COROUTINES% /O2 /MT /EHsc /W4 /WX /utf-8 /Ibuild /DUNICODE /D_UNICODE /DNOMINMAX /D_WIN32_WINNT=0x0A00"
cl %MELTYCAT_CXXFLAGS% ^
   /Fo:build\ /Fe:build\meltycat.exe src\main.cpp src\cat.cpp src\animation.cpp src\tray_menu.cpp ^
   src\skin_spec.cpp src\skin_library.cpp src\skin_window.cpp src\settings_window.cpp src\poof.cpp src\updates.cpp src\music.cpp build\btt.lib ^
   src\encounters.cpp src\scripted.cpp src\encounter_library.cpp src\encounter_stage.cpp src\encounters_window.cpp src\crab_scene.cpp src\crab_renderer.cpp build\meltycat.res ^
   /link /MACHINE:X64 /SUBSYSTEM:WINDOWS /MANIFEST:EMBED /MANIFESTINPUT:src\meltycat.manifest ^
   user32.lib gdi32.lib gdiplus.lib dwmapi.lib shell32.lib shcore.lib ole32.lib comdlg32.lib comctl32.lib advapi32.lib windowsapp.lib winhttp.lib wtsapi32.lib uuid.lib mmdevapi.lib
if errorlevel 1 goto failed
echo Built "%CD%\build\meltycat.exe"
cl %MELTYCAT_CXXFLAGS% /Fo:build\codex-adapter.obj /Fe:build\meltycat-signal.exe ^
   encounters\adapters\codex\windows.cpp /link /MACHINE:X64 /SUBSYSTEM:WINDOWS shell32.lib ole32.lib windowsapp.lib
if errorlevel 1 goto failed
echo Built "%CD%\build\meltycat-signal.exe"
if /i "%~1"=="--test" (
    cl %MELTYCAT_CXXFLAGS% /Fo:build\ /Fe:build\windows-accessories.exe tests\windows-accessories.cpp ^
       build\cat.obj build\skin_spec.obj /link /MACHINE:X64 /SUBSYSTEM:CONSOLE gdiplus.lib windowsapp.lib
    if errorlevel 1 goto failed
    build\windows-accessories.exe || goto failed
    cl %MELTYCAT_CXXFLAGS% /Fo:build\ /Fe:build\windows-tripod-paws.exe tests\windows-tripod-paws.cpp ^
       build\cat.obj build\skin_spec.obj build\skin_library.obj build\meltycat.res ^
       /link /MACHINE:X64 /SUBSYSTEM:CONSOLE gdiplus.lib shell32.lib ole32.lib advapi32.lib windowsapp.lib
    if errorlevel 1 goto failed
    build\windows-tripod-paws.exe
    if errorlevel 1 goto failed
    cl %MELTYCAT_CXXFLAGS% /Fo:build\ /Fe:build\windows-poof-modes.exe tests\windows-poof-modes.cpp ^
       build\poof.obj /link /MACHINE:X64 /SUBSYSTEM:CONSOLE gdiplus.lib
    if errorlevel 1 goto failed
    build\windows-poof-modes.exe
    if errorlevel 1 goto failed
    cl %MELTYCAT_CXXFLAGS% /Fo:build\ /Fe:build\windows-update-check.exe tests\windows-update-check.cpp ^
       build\updates.obj /link /MACHINE:X64 /SUBSYSTEM:CONSOLE windowsapp.lib winhttp.lib
    if errorlevel 1 goto failed
    build\windows-update-check.exe
    if errorlevel 1 goto failed
    cl %MELTYCAT_CXXFLAGS% /Fo:build\ /Fe:build\windows-encounters-core.exe tests\windows-encounters-core.cpp ^
       build\animation.obj /link /MACHINE:X64 /SUBSYSTEM:CONSOLE
    if errorlevel 1 goto failed
    build\windows-encounters-core.exe
    if errorlevel 1 goto failed
    cl %MELTYCAT_CXXFLAGS% /Fo:build\ /Fe:build\windows-encounters-step2.exe tests\windows-encounters-step2.cpp ^
       build\encounters.obj build\skin_spec.obj build\crab_scene.obj build\crab_renderer.obj build\animation.obj build\meltycat.res ^
       /link /MACHINE:X64 /SUBSYSTEM:CONSOLE shell32.lib ole32.lib windowsapp.lib gdiplus.lib
    if errorlevel 1 goto failed
    build\windows-encounters-step2.exe
    if errorlevel 1 goto failed
    cl %MELTYCAT_CXXFLAGS% /Fo:build\ /Fe:build\windows-encounter-files.exe tests\windows-encounter-files.cpp ^
       build\cat.obj build\animation.obj build\tray_menu.obj build\skin_spec.obj build\skin_library.obj ^
       build\skin_window.obj build\settings_window.obj build\poof.obj build\updates.obj build\encounters.obj build\scripted.obj build\music.obj build\btt.lib ^
       build\encounter_library.obj build\encounter_stage.obj build\encounters_window.obj ^
       build\crab_scene.obj build\crab_renderer.obj build\meltycat.res ^
       /link /MACHINE:X64 /SUBSYSTEM:CONSOLE /MANIFEST:EMBED /MANIFESTINPUT:src\meltycat.manifest ^
       user32.lib gdi32.lib gdiplus.lib dwmapi.lib shell32.lib shcore.lib ole32.lib comdlg32.lib comctl32.lib advapi32.lib windowsapp.lib winhttp.lib wtsapi32.lib uuid.lib mmdevapi.lib
    if errorlevel 1 goto failed
    build\windows-encounter-files.exe || goto failed
    cl %MELTYCAT_CXXFLAGS% /Fo:build\ /Fe:build\windows-music.exe tests\windows-music.cpp ^
       build\btt.lib /link /MACHINE:X64 /SUBSYSTEM:CONSOLE mmdevapi.lib ole32.lib
    if errorlevel 1 goto failed
    build\windows-music.exe || goto failed
    cl %MELTYCAT_CXXFLAGS% /DMELTYCAT_ADAPTER_TEST /Fo:build\codex-adapter-test.obj /Fe:build\codex-adapter-test.exe ^
       encounters\adapters\codex\windows.cpp /link /MACHINE:X64 /SUBSYSTEM:WINDOWS shell32.lib ole32.lib windowsapp.lib
    if errorlevel 1 goto failed
    powershell.exe -NoProfile -NonInteractive -File tests\windows-codex-adapter.ps1 build\codex-adapter-test.exe
    if errorlevel 1 goto failed
)
popd
exit /b 0

:missing
echo MSVC C++ Build Tools and a Windows SDK are required to rebuild meltycat. 1>&2
:failed
popd
exit /b 1
