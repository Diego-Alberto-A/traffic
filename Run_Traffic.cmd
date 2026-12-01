@echo off
setlocal EnableExtensions
pushd "%~dp0" || exit /b 1

if exist "%SystemDrive%\msys64\mingw64\bin\g++.exe" set "PATH=%SystemDrive%\msys64\mingw64\bin;%PATH%"
if not exist "executables\traffic.exe" (
    if not exist "tools\build_traffic.ps1" (
        echo Missing tools\build_traffic.ps1.
        pause
        popd
        exit /b 1
    )
    powershell.exe -NoLogo -NoProfile -ExecutionPolicy Bypass -File "tools\build_traffic.ps1"
    if errorlevel 1 goto failed
    if not exist "executables\traffic.exe" (
        echo The build did not produce executables\traffic.exe.
        pause
        popd
        exit /b 1
    )
)

"executables\traffic.exe" %*
if errorlevel 1 goto failed
popd
exit /b 0

:failed
set "traffic_exit=%errorlevel%"
echo Traffic simulator exited with code %traffic_exit%.
pause
popd
exit /b %traffic_exit%
