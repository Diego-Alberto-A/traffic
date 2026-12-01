#include "engine_3d.h"
#include "game_logic.h"
#include <SDL3/SDL_main.h>
#include <iostream>
#include <stdexcept>
#include <string>

int main(int argc, char** argv) {
    window_context window{};
    renderer_resources renderer{};
    models_assets assets;
    mesh_buffers fullscreen_quad{};
    try {
        // A bounded normal run for automated verification. No effect on interactive play.
        int smoke_frames=0;
        if (argc==3 && std::string(argv[1])=="--smoke-test") {
            smoke_frames=std::stoi(argv[2]);
            if (smoke_frames<=0) throw std::runtime_error("Smoke frame count must be positive");
        } else if (argc!=1) throw std::runtime_error("Usage: EXAMPLE [--smoke-test frames]");
        window=init(960,540,"stupid");
        toggle_3d();
        renderer=createRenderer();
        assets=load_assets({"scene6", "dificil"}, {"capyaqua"});
        fullscreen_quad=create_screen_quad();
        timing_context timing=timing_setup(window,60);

        player player;
        camera camera;
        player.intial_position={-4.00116f, 1.45435f, 18.356f};
        player.physical.bind(assets.characters.at("capyaqua"));
        player.physical.world_transform.position=player.intial_position;
        player.physical.world_transform.scaling={0.8f,0.8f,0.8f};
        // A GLB without clips stays in its bind pose. Rigged assets play their first clip.
        if (!player.physical.asset->animations.empty()) player.physical.play_animation(0);
        const model& map=assets.maps.at("scene6");
        model_instance map_object;
        map_object.bind(map);
        map_object.world_transform.update_model_matrix();
        model_instance difficulty_sign;
        difficulty_sign.bind(assets.maps.at("dificil"));
        difficulty_sign.world_transform.position = {-2.14f, 12.1786f, -19.9f};
        difficulty_sign.world_transform.update_model_matrix();

        camera.update_basis();
        move_camera(camera,player,window);
        bool running=true, inside_zone=false, clicked_positively=false, rejected=false;
        int rendered_frames=0;
        while (running) {
            timing.starting_frame=SDL_GetTicksNS();
            camera.yaw=normalize_angle(camera.yaw);
            player.physical.world_transform.yaw=normalize_angle(player.physical.world_transform.yaw);
            event_based_inputs(running,window,inside_zone,clicked_positively,rejected,camera.distance);
            if (!running) break;
            update_frame(timing);
            while (timing.accumulator>=timing.dt) {
                polling_based_inputs(player,camera,timing.dt);
                move_player(player,map,timing.dt);
                move_camera(camera,player,window);
                player.physical.update_animation(timing.dt);
                timing.accumulator-=timing.dt;
            }
            inside_zone=check_boundary(player,{-4.85272f, 0.797047f}, {-22.2412f, -16.9539f});
            if (rejected && !inside_zone) rejected=false;
            if (clicked_positively) running=false;

            glClearColor(0.06f,0.07f,0.09f,1.0f);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            const mat4 view_projection=mult_ma(camera.proj,camera.view);
            player.physical.world_transform.update_model_matrix(); // Explicit M = T * R * S.
            Draw3D(renderer,map_object,view_projection);
            Draw3D(renderer,player.physical,view_projection);
            Draw3D(renderer, difficulty_sign, view_projection);
            if (inside_zone && !rejected) DrawOverlay(renderer,fullscreen_quad,assets.textures.at("mensaje").id);
            if (smoke_frames && glGetError()!=GL_NO_ERROR) throw std::runtime_error("OpenGL error during smoke test");
            SDL_GL_SwapWindow(window.window);
            ++rendered_frames;
            if (smoke_frames && rendered_frames>=smoke_frames) running=false;
            sync_frame(timing);
        }
        if (smoke_frames) std::cout<<"Smoke test passed: "<<rendered_frames<<" frames, "<<map.collision_triangles.size()<<" collision triangles\n";
        CleanUp(fullscreen_quad);
        CleanUp(assets);
        cleanup(renderer,window);
        return 0;
    } catch (const std::exception& error) {
        std::cerr<<error.what()<<"\n";
        if (window.gl_context) {
            CleanUp(fullscreen_quad);
            CleanUp(assets);
            cleanup(renderer,window);
        }
        return 1;
    }
}
