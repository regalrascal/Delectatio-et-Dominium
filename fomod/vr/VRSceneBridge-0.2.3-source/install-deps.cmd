@echo off
setlocal
pushd \\wsl.localhost\Ubuntu-22.04\home\denna7\vr-scene-bridge
C:\vcpkg\vcpkg.exe install spdlog rapidcsv directxmath --triplet x64-windows-static-md --x-install-root=%CD%\vendor\installed --x-buildtrees-root=%CD%\vendor\buildtrees --x-packages-root=%CD%\vendor\packages > logs\dependencies.log 2>&1
set result=%ERRORLEVEL%
popd
exit /b %result%
