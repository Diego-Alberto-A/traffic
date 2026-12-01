#include "engine_3d.h"
#include "game_logic.h"
#include <SDL3/SDL_main.h>
#include <iostream>
#include <optional>
#include <stdexcept>
#include <string>
#include "connection.cpp"

namespace {

class TrafficControls {
    static constexpr int width = 410, height = 68, margin = 16;
    static constexpr float first = 115.f, spacing = 65.f;
    static constexpr SDL_FRect button{10, 10, 72, 48};
    static constexpr std::array rates{.5f, 1.f, 2.f, 4.f, 8.f};
    static constexpr std::array labels{"x0.5", "x1", "x2", "x4", "x8"};

    struct Layout {
        int w, h;
        float scale;
    };

    SDL_Surface* surface = nullptr;
    SDL_Renderer* painter = nullptr;
    mesh_buffers quad{};
    GLuint texture = 0;
    int selected = 1;
    bool dragging = false, dirty = true;

    static Layout layout(SDL_Window* window) {
        int w = 0, h = 0;
        SDL_GetWindowSize(window, &w, &h);
        const float scale = std::max(0.f, std::min({1.f, float(w - 2 * margin) / width,
                                                  float(h - 2 * margin) / height}));
        return {w, h, scale};
    }

    void box(SDL_FRect rect, Uint8 r, Uint8 g, Uint8 b) {
        SDL_SetRenderDrawColor(painter, r, g, b, 255);
        SDL_RenderFillRect(painter, &rect);
    }

    void text(float x, float y, const char* word, bool active) {
        SDL_SetRenderDrawColor(painter, active ? 255 : 203, active ? 224 : 212,
                               active ? 151 : 226, 255);
        constexpr float scale = 1.5f;
        SDL_SetRenderScale(painter, scale, scale);
        SDL_RenderDebugText(painter, x / scale, y / scale, word);
        SDL_SetRenderScale(painter, 1, 1);
    }

    void paint() {
        box({0, 0, width, height}, 22, 29, 40);
        box(button, paused ? 91 : 41, paused ? 66 : 54, paused ? 38 : 72);
        text(paused ? 23 : 16, 28, paused ? "Play" : "Pause", paused);
        text(98, 9, "Speed", false);
        box({first, 31, spacing * (rates.size() - 1), 4}, 80, 97, 117);
        box({first, 31, spacing * selected, 4}, 234, 180, 78);
        for (std::size_t i = 0; i < rates.size(); ++i) {
            const float x = first + i * spacing;
            const bool active = static_cast<int>(i) == selected;
            if (active) box({x - 6, 27, 12, 12}, 255, 208, 107);
            else box({x - 2, 29, 4, 8}, 139, 155, 174);
            text(x - 6 * std::char_traits<char>::length(labels[i]), 46, labels[i], active);
        }
        if (!SDL_RenderPresent(painter)) throw std::runtime_error(SDL_GetError());
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, surface->pixels);
        dirty = false;
    }

public:
    bool paused = false;
    float speed() const { return rates[selected]; }

    void load() {
        surface = SDL_CreateSurface(width, height, SDL_PIXELFORMAT_RGBA32);
        if (!surface) throw std::runtime_error(SDL_GetError());
        painter = SDL_CreateSoftwareRenderer(surface);
        if (!painter) throw std::runtime_error(SDL_GetError());
        quad = create_screen_quad(true);
        glGenTextures(1, &texture);
        glBindTexture(GL_TEXTURE_2D, texture);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }

    ~TrafficControls() {
        glDeleteTextures(1, &texture);
        CleanUp(quad);
        if (painter) SDL_DestroyRenderer(painter);
        if (surface) SDL_DestroySurface(surface);
    }

    void handle(const SDL_Event& event, SDL_Window* window) {
        if (event.type == SDL_EVENT_KEY_DOWN && event.key.key == SDLK_SPACE && !event.key.repeat) {
            paused = !paused;
            dirty = true;
            return;
        }
        if (event.type == SDL_EVENT_WINDOW_FOCUS_LOST) dragging = false;
        const bool press = event.type == SDL_EVENT_MOUSE_BUTTON_DOWN && event.button.button == SDL_BUTTON_LEFT;
        const bool release = event.type == SDL_EVENT_MOUSE_BUTTON_UP && event.button.button == SDL_BUTTON_LEFT;
        const bool move = event.type == SDL_EVENT_MOUSE_MOTION;
        if (!press && !(dragging && (move || release))) return;
        const auto panel = layout(window);
        if (panel.scale <= 0) { dragging = false; return; }
        const float x = ((move ? event.motion.x : event.button.x) - margin) / panel.scale;
        const float y = ((move ? event.motion.y : event.button.y) - margin) / panel.scale;
        const SDL_FPoint point{x, y};
        if (press && SDL_PointInRectFloat(&point, &button)) {
            paused = !paused;
            dirty = true;
        } else if (dragging || (press && x >= 89 && x < width && y >= 23 && y < height)) {
            dragging = !release;
            const int rate = static_cast<int>(std::lround((x - first) / spacing));
            selected = std::clamp(rate, 0, static_cast<int>(rates.size()) - 1);
            dirty = true;
        }
    }

    void draw(const renderer_resources& renderer, const window_context& window) {
        const auto panel = layout(window.window);
        if (panel.scale <= 0 || window.window_width <= 0 || window.window_height <= 0) return;
        if (dirty) paint();
        const float sx = float(window.window_width) / panel.w, sy = float(window.window_height) / panel.h;
        const int w = static_cast<int>(std::lround(width * panel.scale * sx));
        const int h = static_cast<int>(std::lround(height * panel.scale * sy));
        glViewport(std::lround(margin * sx), window.window_height - h - std::lround(margin * sy), w, h);
        glUseProgram(renderer.prog);
        glUniform3f(renderer.u_light_dir, 0, 0, -1);
        DrawOverlay(renderer, quad, texture);
        glUniform3f(renderer.u_light_dir, -.4f, -1.f, -.2f);
        glViewport(0, 0, window.window_width, window.window_height);
    }
};

} // namespace

int main(int argc, char** argv) {
    window_context window{};
    renderer_resources renderer{};
    models_assets assets;
    mesh_buffers fullscreen_quad{};
    try {
        const bool demo=argc==2 && std::string(argv[1])=="--demo";
        if (argc!=1 && !demo) throw std::runtime_error("Usage: main [--demo]");
        window=init(960,540,demo?"Shell3D":"Agent Sim Traffic");
        toggle_3d();
        renderer=createRenderer();
        std::optional<connection::Scene> traffic;
        std::optional<TrafficControls> controls;
        player player;
        camera camera;
        model_instance map_object;
        if (demo) {
            assets=load_assets({"atl"}, {"tsuru"});
            fullscreen_quad=create_screen_quad(true);
            player.intial_position={8.0f, 12.0f, 0.0f};
            player.physical.bind(assets.characters.at("tsuru"));
            player.physical.world_transform.position=player.intial_position;
            player.physical.world_transform.scaling={0.8f,0.8f,0.8f};
            if (!player.physical.asset->animations.empty()) player.physical.play_animation(0);
            map_object.bind(assets.maps.at("atl"));
            map_object.world_transform.update_model_matrix();
            camera.update_basis();
            move_camera(camera,player,window);
        } else {
            traffic.emplace();
            traffic->load();
            controls.emplace();
            controls->load();
        }

        timing_context timing=timing_setup(window,60);
        bool running=true, inside_zone=false, clicked_positively=false, rejected=false;
        while (running) {
            timing.starting_frame=SDL_GetTicksNS();
            if (traffic) {
                while (SDL_PollEvent(&window.event)) {
                    if (window.event.type==SDL_EVENT_QUIT ||
                        (window.event.type==SDL_EVENT_KEY_DOWN && window.event.key.key==SDLK_ESCAPE))
                        running=false;
                    if (window.event.type==SDL_EVENT_MOUSE_WHEEL) traffic->wheel(window.event.wheel.y);
                    controls->handle(window.event,window.window);
                }
                SDL_GetWindowSizeInPixels(window.window,&window.window_width,&window.window_height);
                glViewport(0,0,window.window_width,window.window_height);
            } else {
                camera.yaw=normalize_angle(camera.yaw);
                player.physical.world_transform.yaw=normalize_angle(player.physical.world_transform.yaw);
                event_based_inputs(running,window,inside_zone,clicked_positively,rejected,camera.distance);
            }
            if (!running) break;
            update_frame(timing);
            glClearColor(0.06f,0.07f,0.09f,1.0f);
            glClear(GL_COLOR_BUFFER_BIT|GL_DEPTH_BUFFER_BIT);
            if (traffic) {
                traffic->move_camera(SDL_GetKeyboardState(nullptr),timing.accumulator);
                if (!controls->paused) traffic->step(timing.accumulator,controls->speed());
                timing.accumulator=0;
                traffic->draw(renderer,window);
                controls->draw(renderer,window);
            } else {
                while (timing.accumulator>=timing.dt) {
                    polling_based_inputs(player,camera,timing.dt);
                    move_player(player,*map_object.asset,timing.dt);
                    move_camera(camera,player,window);
                    player.physical.update_animation(timing.dt);
                    timing.accumulator-=timing.dt;
                }
                inside_zone=check_boundary(player,{8.57906f, 18.37f}, {-16.8612f, -7.44702f});
                if (rejected && !inside_zone) rejected=false;
                if (clicked_positively) running=false;
                const mat4 view_projection=mult_ma(camera.proj,camera.view);
                player.physical.world_transform.update_model_matrix();
                Draw3D(renderer,map_object,view_projection);
                Draw3D(renderer,player.physical,view_projection);
                if (inside_zone && !rejected) DrawOverlay(renderer,fullscreen_quad,assets.characters.at("tsuru").images.at(0).id);
            }
            SDL_GL_SwapWindow(window.window);
            sync_frame(timing);
        }
        controls.reset();
        traffic.reset();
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
