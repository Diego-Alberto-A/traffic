# Shell3D

A small C++20 engine using SDL3 and OpenGL 3.3. Both examples retain their existing movement, camera, collision solver, lighting, and interaction zones.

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

Both examples play the first clip if their character GLB contains one. The migrated original characters are static, so they remain static. `tests/fixtures/rigged.glb` is an original two-joint, four-clip asset for testing animation.

The renderer deliberately retains the original ambient/directional lighting. Full metallic/roughness PBR, normal maps, morph targets, more than four joint influences, compressed geometry, and required glTF extensions are outside this change. Unsupported geometry/animation features produce explicit errors. Transparent primitives are blended in scene order, without depth sorting.

Map collision is generated from the active scene's static triangles with node transforms applied. The examples keep the map instance's model matrix at identity, as before. Animated/skinned collision and moving map instances are not implemented.

`assets/maps/` and `assets/characters/` contain all 26 migrated GLBs. Maps and `tsuru` embed their textures. Other characters reference the shared `assets/textures/character_atlas.png` to avoid copying the large atlas into every GLB. Keep those relative folders together. Only requested assets are loaded by each example.

## Examples and controls

- `main.cpp`: the current `atl` map and `tsuru` character.
- `main2.cpp`: the existing `scene6` map, `capyaqua` character, and difficulty sign.

WASD moves relative to the camera. Arrow keys rotate the camera, the wheel changes distance, Space jumps, Shift sprints, R resets, and E prints position. Interaction zones and mouse handling remain in `game_logic.cpp`.

## Build

Run from the repository root. The existing VS Code **Build SDL3 Project** task builds the active example and includes the new importer and animation source files. The compiler needs SDL3 headers/libraries on its search paths.

```powershell
g++ main.cpp engine_3d.cpp game_logic.cpp models.cpp glb_reader.cpp animation.cpp math_functions.cpp renderer_handler.cpp external/stb_image.cpp external/glad.c -std=c++20 -O2 -Wall -Wextra -Iinclude -I. -lSDL3 -lopengl32 -o executables/main.exe
./executables/main.exe
```

Replace `main.cpp`/`main.exe` with `main2.cpp`/`main2.exe` for the second example. On Windows, SDL3 and the MinGW runtime DLLs must be on PATH, as in the existing development setup. `tools/build_and_test.ps1` builds both examples and runs the regression checks.

## Verification

```powershell
./tools/build_and_test.ps1
```

This regenerates the deterministic GLB fixtures, builds both examples and the tests, imports every migrated asset, tests transforms and animation interpolation, and checks malformed files. A real OpenGL test compares GPU skinning against independently deformed CPU geometry and checks that animation changes the rendered pixels. Both example executables then render 120 frames and close normally with OpenGL error checking enabled.

```powershell
./executables/main.exe --smoke-test 120
./executables/main2.exe --smoke-test 120
```

Screenshots from the skinning regression are written to ignored `build/rig_bind_pose.ppm` and `build/rig_animated.ppm`. The offline migration helper in `tools/convert_obj_to_glb.py` can convert copies of the former asset layout. It is not used by the engine.

## Source layout

| File | Responsibility |
| --- | --- |
| `main.cpp`, `main2.cpp` | Existing examples and simulation/render loops |
| `math_functions.cpp/.h` | Vector/matrix math and explicit object transforms |
| `glb_reader.cpp`, `glb_json.h` | GLB 2.0 parsing, validation, and CPU asset loading |
| `models.cpp/.h` | Asset/instance structures, GPU upload, and cleanup |
| `animation.cpp` | Clip sampling, node poses, and joint matrices |
| `renderer_handler.cpp/.h`, `shaders/` | Indexed rendering, GPU skinning, and overlay |
| `engine_3d.cpp/.h` | SDL/OpenGL setup and timing |
| `game_logic.cpp/.h` | Existing input, player collision, and camera behavior |
| `tests/`, `tools/` | Regression checks, fixtures, build and migration helpers |
