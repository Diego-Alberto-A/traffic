param([int]$SmokeFrames = 120)
$ErrorActionPreference = 'Stop'
$projectRoot = Split-Path -Parent $PSScriptRoot
Push-Location $projectRoot
try {
    New-Item -ItemType Directory -Force executables, build | Out-Null
    python tests/make_fixtures.py
    if ($LASTEXITCODE -ne 0) { throw 'Fixture generation failed' }
    $commonSources = @('engine_3d.cpp', 'models.cpp', 'glb_reader.cpp', 'animation.cpp', 'math_functions.cpp', 'renderer_handler.cpp', 'external/stb_image.cpp', 'external/glad.c')
    $compileFlags = @('-std=c++20', '-O2', '-Wall', '-Wextra', '-Iinclude', '-I.')
    foreach ($example in @('main', 'main2')) {
        & g++ "$example.cpp" game_logic.cpp @commonSources @compileFlags -lSDL3 -lopengl32 -o "executables/$example.exe"
        if ($LASTEXITCODE -ne 0) { throw "Build failed: $example" }
    }
    & g++ tests/model_tests.cpp glb_reader.cpp animation.cpp math_functions.cpp external/stb_image.cpp @compileFlags -o executables/model_tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'CPU test build failed' }
    & g++ tests/render_tests.cpp @commonSources @compileFlags -lSDL3 -lopengl32 -o executables/render_tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'GPU test build failed' }
    & ./executables/model_tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'CPU tests failed' }
    & ./executables/render_tests.exe
    if ($LASTEXITCODE -ne 0) { throw 'GPU tests failed' }
    foreach ($example in @('main', 'main2')) {
        & "./executables/$example.exe" --smoke-test $SmokeFrames
        if ($LASTEXITCODE -ne 0) { throw "Smoke test failed: $example" }
    }
} finally {
    Pop-Location
}
