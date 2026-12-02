@echo off
setlocal EnableExtensions
pushd "%~dp0" || exit /b 1
if not exist "executables\main.exe" (
    echo Missing executables\main.exe. Extract the complete application before running.
    set "exit_code=1"
    goto failed
)

set "python_command=python"
where py.exe >nul 2>nul
if not errorlevel 1 set "python_command=py -3"
set "python_dll="
for /f "tokens=1,2,3 delims=|" %%A in ('%python_command% -I -c "import sys, struct; from pathlib import Path; sys.version_info >= (3, 9) and struct.calcsize('P') == 8 or sys.exit('Install 64-bit Python 3.9 or newer.'); root = Path(sys.base_prefix); dll = next((p for p in (root / 'python3.dll', root / 'bin' / 'libpython3.dll') if p.is_file()), None); dll is not None or sys.exit('The Python installation is missing its runtime DLL.'); print(str(dll) + '|' + str(root) + '|' + str(dll.parent))"') do (
    set "python_dll=%%A"
    set "PYTHONHOME=%%B"
    set "python_bin=%%C"
)
if not defined python_dll (
    echo Install 64-bit Python 3.9 or newer with the Python launcher or python on PATH.
    set "exit_code=1"
    goto failed
)

rem The bridge loads this name. Use the shim from the selected Python installation.
copy /y "%python_dll%" "executables\libpython3.dll" >nul
if errorlevel 1 (
    set "exit_code=1"
    goto failed
)
set "PYTHONPATH="
set "PATH=%~dp0executables;%python_bin%;%PATH%"

"executables\main.exe" %*
if errorlevel 1 (
    set "exit_code=%errorlevel%"
    goto failed
)
popd
exit /b 0

:failed
echo Agent Sim exited with code %exit_code%.
pause
popd
exit /b %exit_code%
