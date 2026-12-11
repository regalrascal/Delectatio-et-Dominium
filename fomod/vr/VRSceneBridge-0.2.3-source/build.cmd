@echo off
setlocal
call "C:\Program Files\Microsoft Visual Studio\18\Community\VC\Auxiliary\Build\vcvars64.bat" >nul
pushd \\wsl.localhost\Ubuntu-22.04\home\denna7\vr-scene-bridge
set "PATH=C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;C:\Program Files\Microsoft Visual Studio\18\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%"
set "BRIDGE_BUILD=%LOCALAPPDATA%\Temp\VRSceneBridgeBuild"
cmake -S . -B "%BRIDGE_BUILD%" -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=%CD%/vendor/installed/x64-windows-static-md > logs\configure.log 2>&1
if errorlevel 1 goto failed
cmake --build "%BRIDGE_BUILD%" --parallel 8 > logs\build.log 2>&1
if errorlevel 1 goto failed
ctest --test-dir "%BRIDGE_BUILD%" --output-on-failure > logs\tests.log 2>&1
set result=%ERRORLEVEL%
if %result% EQU 0 copy /Y "%BRIDGE_BUILD%\VRSceneBridge.dll" "dist\VRSceneBridge.dll" >nul
popd
exit /b %result%
:failed
popd
exit /b 1
