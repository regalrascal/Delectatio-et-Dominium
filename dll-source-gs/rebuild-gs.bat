@echo off
REM Incremental rebuild of SNAnimGS_UI (no clean, no fresh configure). ASCII. (S378)
call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1
set SRC=%~dp0
if "%SRC:~-1%"=="\" set SRC=%SRC:~0,-1%
if exist "%SRC%\overlay\commonlibsse-ng\portfile.cmake" set "VCPKG_OVERLAY_PORTS=%SRC%\overlay"
if exist "%SRC%\overlay\x64-windows-static-md.cmake" set "VCPKG_OVERLAY_TRIPLETS=%SRC%\overlay"
"C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe" --build --preset release
if %ERRORLEVEL% neq 0 ( echo BUILD FAILED & exit /b 1 )
echo BUILD SUCCEEDED
