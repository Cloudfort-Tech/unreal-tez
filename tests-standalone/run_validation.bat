@echo off
rem Validates TezAbi.h standalone with MSVC (no Unreal Engine required).
rem Run from any directory: run_validation.bat [path\to\tez_client.dll]
setlocal enabledelayedexpansion

set "VCVARS=C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat"
if not exist "%VCVARS%" (
  echo vcvars64.bat not found - adjust VCVARS in this script.
  exit /b 3
)
call "%VCVARS%" > vcvars_log.txt 2>&1
if not defined LIB (
  echo vcvars64 failed to initialize ^(see vcvars_log.txt^).
  exit /b 3
)

rem Workaround for this machine's incomplete SDK registration: the
rem HKLM\...\Microsoft SDKs\Windows\v10.0 key is missing, so vcvars builds LIB
rem without the um\x64 import libs (kernel32.lib etc). Add any that exist.
for /d %%d in ("C:\Program Files (x86)\Windows Kits\10\Lib\10.0.*") do (
  if exist "%%d\um\x64\kernel32.Lib" set "LIB=!LIB!;%%d\um\x64"
)
for /d %%d in ("C:\Program Files (x86)\Windows Kits\10\Include\10.0.*") do (
  if exist "%%d\um\Windows.h" (
    set "INCLUDE=!INCLUDE!;%%d\um;%%d\shared"
  )
)

cd /d "%~dp0"
if not exist build mkdir build

echo === 1^) C++17 layout test ^(compile + run^) ===
cl /nologo /EHsc /W4 /std:c++17 /I "..\com.tez.client\Source\TezClient\Public" TezAbiLayoutTest.cpp /Fe:build\TezAbiLayoutTest.exe /Fo:build\ || exit /b 1
build\TezAbiLayoutTest.exe || exit /b 1

echo.
echo === 2^) Pure C11 smoke compile ===
cl /nologo /W4 /std:c11 /I "..\com.tez.client\Source\TezClient\Public" TezAbiLayoutTest.c /Fe:build\TezAbiLayoutTestC.exe /Fo:build\ || exit /b 1
build\TezAbiLayoutTestC.exe || exit /b 1

echo.
echo === 3^) Runtime export resolution ^(needs built cdylib; skips if absent^) ===
cl /nologo /EHsc /W4 /std:c++17 TezLibraryLoadTest.cpp /Fe:build\TezLibraryLoadTest.exe /Fo:build\ || exit /b 1
build\TezLibraryLoadTest.exe %1
set "LOADRC=%ERRORLEVEL%"
if "%LOADRC%"=="2" echo SKIPPED - build the cdylib later and re-run.
if "%LOADRC%"=="1" exit /b 1

echo.
echo ALL VALIDATIONS PASSED ^(or export test skipped by design^).
endlocal
