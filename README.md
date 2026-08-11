# Shell3D

A lightweight 3D game engine written in C++ with SDL3 and OpenGL. Shell3D is built around direct control of the render loop, asset loading, camera, collision system, player movement, and low-level engine state rather than a visual editor.

## About

Shell3D was built from scratch as a learning project and as a small engine layer for making simple 3D games. The engine keeps its systems explicit: models are loaded from OBJ files, textures are uploaded from PNG files, rendering is submitted through OpenGL buffers, and collision geometry is generated directly from map triangles.

The current architecture focuses on being understandable and easy to modify. It is not intended to compete with large general-purpose engines. The goal is to expose the engine internals clearly enough that rendering, collision, input, timing, camera movement, and asset loading can be changed directly when the game needs it.

## Features

* C++20 engine core
* SDL3 windowing, events, keyboard input, mouse input, and OpenGL context creation
* OpenGL 3.3 rendering pipeline
* GLSL vertex and fragment shaders
* Perspective third-person camera with rotation and zoom
* Fixed-timestep simulation with frame limiting
* OBJ model and map loading
* PNG texture loading with stb_image
* Runtime vertex buffer and vertex array generation
* Textured map and character rendering
* Triangle-based map collision
* Capsule-style player collision and sliding
* Gravity, jumping, sprinting, and player reset support
* Boundary checks for level interactions
* Full-screen textured interaction prompts

## Project Structure

```text
.
|-- main.cpp                 # Main program entry point and game loop
|-- main2.cpp                # Alternate level/test entry point
|-- engine_3d.cpp/.h         # SDL/OpenGL setup, timing, frame limiting, and cleanup
|-- renderer_handler.cpp/.h  # Shader setup and mesh rendering
|-- models.cpp/.h            # OBJ loading, textures, collision triangles, and GPU buffers
|-- game_logic.cpp/.h        # Input, movement, camera, collision, and boundary checks
|-- math_functions.cpp/.h    # Vector and matrix math
|-- shaders/                 # GLSL shader source
|-- assets/                  # Character models, maps, and textures
|-- external/                # GLAD and stb_image source
|-- include/                 # GLAD/KHR headers
|-- old shit/                # Archived experiments and older code
`-- executables/             # Local generated binaries
```

## Rendering

Rendering uses a single shader program with this shared vertex layout:

```text
position.xyz | normal.xyz | uv.xy
```

OBJ faces are triangulated while loading and expanded into an interleaved vertex buffer. Each model owns a vertex array and vertex buffer, then is drawn with model, view, and projection matrices. The fragment shader combines the bound texture with ambient and directional lighting.

## Models And Assets

Character models live in `assets/characters/`, map models live in `assets/maps/`, and runtime textures live in `assets/textures/`.

Models and textures are identified by their filename stem. For example:

```text
assets/maps/main.obj        -> maps["main"]
assets/maps/scene6.obj      -> maps["scene6"]
assets/textures/main.png    -> textures["main"]
assets/characters/capyaqua.obj -> characters["capyaqua"]
```

The OBJ loader supports positions, normals, texture coordinates, negative indices, and fan triangulation for faces with more than three vertices. Map triangles are also stored with bounding information for player collision checks.

## Collision And Movement

The player uses a vertical capsule-style collision approximation sampled with three spheres. Candidate map triangles are filtered with bounding boxes, then the player is pushed out of intersecting surfaces and movement is projected along collision normals.

Surface normals are used to classify ground, walls, and ceilings. Gravity and jumping are handled in the fixed update loop, and the player is returned to the initial position after falling below the map.

## Controls

| Input | Action |
|---|---|
| `W`, `A`, `S`, `D` | Move relative to the camera |
| Arrow keys | Rotate the camera |
| Mouse wheel | Zoom the camera in or out |
| `Space` | Jump |
| `Shift` | Sprint |
| `R` | Reset the player position |
| `E` | Print the current player position |

Mouse clicks are also used for full-screen interaction prompts when the player enters a configured boundary area.

## Building

The included VS Code task builds the currently active source file and links it with the engine sources:

```text
Terminal > Run Build Task > Build SDL3 Project
```

The task uses `g++` and expects SDL3 and OpenGL to be available:

```bash
g++ main.cpp engine_3d.cpp game_logic.cpp models.cpp math_functions.cpp \
    renderer_handler.cpp external/stb_image.cpp external/glad.c \
    -std=c++20 -Iinclude -I. -Llib -lSDL3 -lopengl32 \
    -o executables/main
```

Development and testing are primarily done on Windows.

## Current State

Shell3D is still experimental. The renderer, OBJ loader, texture loader, camera, movement, collision, fixed timestep, and interaction prompts are functional, but several parts remain intentionally simple and game-specific.

Current limitations include:

* No visual editor
* No formal scene or scripting system
* No package/build system beyond the VS Code task
* Assets are loaded together at startup
* Map, texture, character, spawn, and interaction IDs are currently hardcoded
* Collision is a custom discrete solver rather than a full physics engine
* Windows-first development setup

## Why?

Mostly to learn how the systems inside a 3D game engine fit together.

Building the engine from scratch makes rendering, model loading, transforms, collision, input, timing, and camera behavior easier to reason about because each system is visible in the codebase. New systems can be added when the game actually needs them instead of trying to design a complete engine up front.

## License

License information has not been added yet.
