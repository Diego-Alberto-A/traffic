#pragma once

#include <SDL3/SDL.h>

#include "renderer_handler.h"
#include "math_functions.h"

struct window_context {
    SDL_Window* window;
    SDL_GLContext gl_context;

    int window_width;
    int window_height;

    SDL_Event event;
};

struct timing_context {
    int fps_cap;

    float dt;
    float accumulator;

    Uint64 last_counter;
    Uint64 frequency;

    Uint64 starting_frame;
    Uint64 target_frame;
};

struct camera {
    float yaw = 0.0f; // camera facing
    float pitch = 0.0f;
    float distance = 8.0f;
    vec3f fwd = {0,0,1};
    vec3f rgt = {1,0,0};

    mat4 proj = identity_matrix();
    
    mat4 view = identity_matrix();

    void update_basis() {
        fwd = v3(
            std::sin(yaw) * std::cos(pitch),
            std::sin(pitch),
            std::cos(yaw) * std::cos(pitch)
        );

        rgt = v3(std::cos(yaw), 0.0f, -std::sin(yaw));
    }
};

window_context init(int initial_width, int initial_height, const char* window_title);

timing_context timing_setup(const window_context& context, int desired_fps_cap);

void update_frame(timing_context& timing);

void sync_frame(const timing_context& timing);

void toggle_3d();

void cleanup(renderer_resources& current_renderer, window_context& context);