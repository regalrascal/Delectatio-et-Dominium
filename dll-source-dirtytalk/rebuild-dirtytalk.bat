@echo off
setlocal

call "C:\Program Files\Microsoft Visual Studio\2022\Community\VC\Auxiliary\Build\vcvars64.bat" >nul 2>&1

REM Incremental DeDDirtyTalk.dll build (no clean): cmake --build reconfigures on a CMakeLists change.

set SRC=%~dp0
if "%SRC:~-1%"=="\" set SRC=%SRC:~0,-1%
set CMAKE=C:\Program Files\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe

if exist "%SRC%\overlay\commonlibsse-ng\portfile.cmake" (
    set "VCPKG_OVERLAY_PORTS=%SRC%\overlay"
)
if exist "%SRC%\overlay\x64-windows-static-md.cmake" (
    set "VCPKG_OVERLAY_TRIPLETS=%SRC%\overlay"
)

"%CMAKE%" --build --preset release

if %ERRORLEVEL% neq 0 ( echo BUILD FAILED & exit /b 1 )

echo BUILD SUCCEEDED
