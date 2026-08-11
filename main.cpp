#include "engine_3d.h"
#include "renderer_handler.h"
#include "models.h"
#include "math_functions.h"
#include "game_logic.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <glad/gl.h>

#include "engine_3d.h"

#include <iostream>
#include <cmath>
#include <string>

int main(int argc, char** argv) {
    (void)argc; (void)argv;

    window_context window = init(960, 540, "stupid");
    
    toggle_3d();

    renderer_resources r_r = createRenderer();

    player player;
    camera camera;

    std::cout << "Flag melon\n";

    models_assets assets = load_assets();
    std::cout << "Flag strawberry\n";

    timing_context timing = timing_setup(window, 60);

    player.physical.skin = &assets.characters["capyaqua"];

    std::cout << "Flag kiwi\n";

    model map = assets.maps["main"];

    bool running = true;
    bool inside_zone = false;
    bool clicked_positively = false;
    bool rejected = false;
    std::string nivel;

    std::cout << "Flag banana\n";

    std::vector<float> fullscreen_vertices = {
        // pos              // normal        // uv
        -1.0f, -1.0f, 0.0f, 0,0,1,          0.0f, 0.0f,
        1.0f, -1.0f, 0.0f, 0,0,1,          1.0f, 0.0f,
        1.0f,  1.0f, 0.0f, 0,0,1,          1.0f, 1.0f,

        -1.0f, -1.0f, 0.0f, 0,0,1,          0.0f, 0.0f,
        1.0f,  1.0f, 0.0f, 0,0,1,          1.0f, 1.0f,
        -1.0f,  1.0f, 0.0f, 0,0,1,          0.0f, 1.0f
    };

    mesh_buffers fullscreen_buffer = createMesh(fullscreen_vertices, GL_STATIC_DRAW);

    while (running) {

        std::cout << "Flag apple\n";

        timing.starting_frame = SDL_GetTicksNS();

        camera.yaw = normalize_angle(camera.yaw);
        player.yaw = normalize_angle(player.yaw);
        
        event_based_inputs(running, window, inside_zone, clicked_positively, rejected, camera.distance);

        update_frame(timing);

//

        while (timing.accumulator >= timing.dt) {

            std::cout << "Flag guava\n";

            polling_based_inputs(player, camera, timing.dt);

            move_player(player, map, timing.dt);

            move_camera(camera, player, window);

            timing.accumulator -= timing.dt;

        }

        inside_zone = check_boundary(player, {8.57906, 18.37}, {-16.8612, -7.44702});

        if(rejected && !inside_zone) rejected = false;

        if(clicked_positively) running = false;

        // --
        // Render
        // --

        glClearColor(0.06f, 0.07f, 0.09f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(r_r.prog);
        glUniform3f(r_r.u_light_dir, -0.4f, -1.0f, -0.2f);

        std::cout << "shit111\n";

        glActiveTexture(GL_TEXTURE0);
        //glBindTexture(GL_TEXTURE_2D, map_texture.id);
        
        glUniform1i(glGetUniformLocation(r_r.prog,"uTexture"),0);

        std::cout << "shit1\n";
        

        // map
        mat4 model = identity_matrix();

        /*glBindTexture(GL_TEXTURE_2D, pink.id);
        Draw3D(r_r, model, proj, view, col_gpu);*/

        glBindTexture(GL_TEXTURE_2D, assets.textures.at("main")->id);

        std::cout << "shit1234\n";

        Draw3D(r_r, model, camera.proj, camera.view, map.buffer);

        std::cout << "shit133\n";


        glBindTexture(GL_TEXTURE_2D, assets.textures.at("character_atlas")->id);
        // mat4 model = mult_ma(translate(player.physical.position), scale(0.8f));
        model = mult_ma(translate(player.physical.position), mult_ma(rotate_y(player.yaw), scale(0.8f)));
        Draw3D(r_r, model, camera.proj, camera.view, player.physical.skin->buffer);

        std::cout << "shit3421\n";

        if (inside_zone && !rejected) {
            glDisable(GL_DEPTH_TEST);

            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

            glBindTexture(GL_TEXTURE_2D, assets.textures.at("mensaje")->id);

            mat4 screen = identity_matrix();

            Draw3D(
                r_r,
                screen,
                identity_matrix(),
                identity_matrix(),
                fullscreen_buffer
            );

            glDisable(GL_BLEND);

            glEnable(GL_DEPTH_TEST);
        }

        SDL_GL_SwapWindow(window.window);

        sync_frame(timing);
    }

    //CleanUp(cube_gpu);
    /*CleanUp(col_gpu);
    CleanUp(capy_gpu);
    CleanUp(map_gpu);
    CleanUp(r_r);

    cleanup(r_r, window);*/
    return 0;
}
