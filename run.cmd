@echo off
setlocal EnableExtensions
pushd "%~dp0" || exit /b 1
if exist "%SystemDrive%\msys64\mingw64\bin\g++.exe" set "PATH=%SystemDrive%\msys64\mingw64\bin;%PATH%"

if not exist "executables\main.exe" (
    if not exist "executables\" mkdir "executables"
    g++ main.cpp engine_3d.cpp game_logic.cpp models.cpp glb_reader.cpp animation.cpp math_functions.cpp renderer_handler.cpp external/stb_image.cpp external/glad.c -std=c++20 -O2 -Wall -Wextra -Iinclude -I. -lSDL3 -lopengl32 -o executables/main.exe
    if errorlevel 1 goto failed
)

"executables\main.exe" %*
if errorlevel 1 goto failed
popd
exit /b 0

:failed
set "exit_code=%errorlevel%"
echo Agent Sim exited with code %exit_code%.
pause
popd
exit /b %exit_code%
