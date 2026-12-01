# Shell3D

A C++20 engine using SDL3 and OpenGL 3.3, with a 50-agent Python traffic simulation.

## Explicit model matrices

Every `model_instance` owns `world_transform`. Its position, yaw, scale, and resulting `model_matrix` are visible together in `math_functions.h`:

```cpp
model_instance object;
object.bind(assets.characters.at("tsuru"));
object.world_transform.position = {8, 12, 0};
object.world_transform.yaw = 0;
object.world_transform.scaling = {0.8f, 0.8f, 0.8f};
object.world_transform.update_model_matrix(); // M = translation * rotation * scale

const mat4 view_projection = mult_ma(camera.proj, camera.view);
Draw3D(renderer, object, view_projection);
```

Matrices use column-major storage and column vectors. The vertex path is:

`clip_position = projection * view * instance_model * node_world * skin * local_position`

Call `update_model_matrix()` after changing an instance transform and before drawing it. The glTF node hierarchy is evaluated separately, so embedded node transforms and skeleton animation do not overwrite the object's world transform.

## GLB assets, skeletons, and animation

Runtime geometry loading uses binary glTF 2.0 (`.glb`), not OBJ. `glb_reader.cpp` handles CPU import and validation, `models.cpp` uploads indexed meshes and textures, and `animation.cpp` evaluates animation poses. No additional libraries are required beyond SDL3 and the existing GLAD/stb_image files.

Supported:

- Indexed and nonindexed triangle meshes, multiple primitives, active scenes, and nested matrix/TRS nodes.
- Interleaved and sparse accessors, normalized integer attributes, and generated normals when missing.
- Embedded PNG/JPEG textures and local external image paths, base-color factors/textures, sampler settings, and alpha masks/blending.
- Skeleton node hierarchies, inverse bind matrices, and four joint influences per vertex.
- GPU skinning through an OpenGL 3.3 texture buffer. Joint count is checked against the GPU's buffer limit rather than a fixed-size uniform array.
- Translation, quaternion rotation, and scale clips using STEP, LINEAR, or CUBICSPLINE interpolation. Quaternion LINEAR uses shortest-path SLERP.
- Independent playback for instances of the same asset, looping, playback speed, reverse playback, pause (`playing = false`), and reset to bind pose.

```cpp
object.bind(asset);                         // Bind pose, no clip selected.
if (!asset.animations.empty())
    object.play_animation(0, true);         // Clip index, loop enabled.
object.update_animation(dt);               // Once per simulation step.
object.playing = false;                    // Pause at current pose.
object.stop_animation();                   // Restore bind pose.
```

The engine demo plays the first clip if its model contains one.

The renderer deliberately retains the original ambient/directional lighting. Full metallic/roughness PBR, normal maps, morph targets, more than four joint influences, compressed geometry, and required glTF extensions are outside this change. Unsupported geometry/animation features produce explicit errors. Transparent primitives are blended in scene order, without depth sorting.

Map collision is generated from the active scene's static triangles with node transforms applied. The examples keep the map instance's model matrix at identity, as before. Animated/skinned collision and moving map instances are not implemented.

The traffic simulation uses the supplied street map, seven car models and the traffic-light model.

## Examples and controls

- `main.exe` runs the traffic simulation. Use WASD to pan, the arrow keys to orbit, and the mouse wheel to zoom. Click the slider to change the simulation speed. Use Space or the Pause button to pause and resume.
- `main.exe --demo` opens the `atl` map and `tsuru` character.

WASD moves relative to the camera. Arrow keys rotate the camera, the wheel changes distance, Space jumps, Shift sprints, R resets, and E prints position. Interaction zones and mouse handling remain in `game_logic.cpp`.

## Build

Double-click `run.cmd` to start the simulator. It builds `main.exe` the first time. The existing VS Code **Build SDL3 Project** task can also build `main.cpp`.

```powershell
g++ main.cpp engine_3d.cpp game_logic.cpp models.cpp glb_reader.cpp animation.cpp math_functions.cpp renderer_handler.cpp external/stb_image.cpp external/glad.c -std=c++20 -O2 -Wall -Wextra -Iinclude -I. -lSDL3 -lopengl32 -o executables/main.exe
./executables/main.exe
```

On Windows, put SDL3, the MinGW runtime, and the MinGW Python runtime (`libpython3.dll`) on PATH. The launcher also searches the default MinGW64 installation.

## Source layout

| File | Responsibility |
| --- | --- |
| `main.cpp` | Application entry point and render loop |
| `connection.cpp`, `traffic_simulation.py` | Python bridge, traffic scene and agent simulation |
| `math_functions.cpp/.h` | Vector/matrix math and explicit object transforms |
| `glb_reader.cpp`, `glb_json.h` | GLB 2.0 parsing, validation, and CPU asset loading |
| `models.cpp/.h` | Asset/instance structures, GPU upload, and cleanup |
| `animation.cpp` | Clip sampling, node poses, and joint matrices |
| `renderer_handler.cpp/.h`, `shaders/` | Indexed rendering, GPU skinning, and overlay |
| `engine_3d.cpp/.h` | SDL/OpenGL setup and timing |
| `game_logic.cpp/.h` | Existing input, player collision, and camera behavior |
