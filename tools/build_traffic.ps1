param([switch]$Run)

$ErrorActionPreference = "Stop"
Push-Location (Split-Path -Parent $PSScriptRoot)
try {
    $pythonInfo = python -c "import json,sys,sysconfig; print(json.dumps(dict(include=sysconfig.get_path('include'), library=sysconfig.get_config_var('LIBDIR'), version=sysconfig.get_config_var('LDVERSION') or f'{sys.version_info.major}.{sys.version_info.minor}')))"
    if ($LASTEXITCODE -ne 0) { throw "Could not locate MinGW Python" }
    $pythonConfig = $pythonInfo | ConvertFrom-Json
    if (-not $pythonConfig.include -or -not $pythonConfig.library -or -not $pythonConfig.version) {
        throw "Python must come from the same MinGW installation as g++"
    }
    if (-not (Test-Path -LiteralPath "glb_reader.cpp")) {
        throw "Use the local Shell3D version with the GLB loader"
    }
    New-Item -ItemType Directory -Force "executables" | Out-Null
    $sources = @(
        'traffic_main.cpp', 'connection.cpp', 'engine_3d.cpp', 'models.cpp',
        'glb_reader.cpp', 'animation.cpp', 'math_functions.cpp', 'renderer_handler.cpp',
        'external/stb_image.cpp', 'external/glad.c'
    )
    & g++ @sources -std=c++20 -O2 -Wall -Wextra -Iinclude -I. "-I$($pythonConfig.include)" "-L$($pythonConfig.library)" "-lpython$($pythonConfig.version)" -lSDL3 -lopengl32 -o executables/traffic.exe
    if ($LASTEXITCODE -ne 0) { throw "Traffic build failed" }
    if ($Run) {
        & ./executables/traffic.exe
        if ($LASTEXITCODE -ne 0) { throw "Traffic viewer failed" }
    }
} finally {
    Pop-Location
}
