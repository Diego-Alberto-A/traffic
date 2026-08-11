#include "engine_3d.h"

#include <glad/gl.h>
#include <SDL3/SDL.h>

#include "renderer_handler.h"

#include <iostream>

window_context init(int initial_width, int initial_height, const char* window_title) {
    window_context context;

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    context.window_width = initial_width;
    context.window_height = initial_height;

    context.window = SDL_CreateWindow(
        window_title,
        context.window_width,
        context.window_height,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE
    );

    if (!context.window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        SDL_Quit();
    }

    context.gl_context = SDL_GL_CreateContext(context.window);

    if (!context.gl_context) {
        std::cerr << "SDL_GL_CreateContext failed: " << SDL_GetError() << "\n";

        SDL_DestroyWindow(context.window);
        SDL_Quit();

        specific_cleanup();
    }

    if (!SDL_GL_MakeCurrent(context.window, context.gl_context)) {
        std::cerr << "MakeCurrent failed: " << SDL_GetError() << "\n";

        specific_cleanup();
    }

    if (!gladLoadGL((GLADloadfunc)SDL_GL_GetProcAddress)) {
        std::cerr << "GLAD initialize failed.\n";

        specific_cleanup();
    }

    // try disabling vsync so our FPS limiter is in control
    if (!SDL_GL_SetSwapInterval(0)) {
        std::cerr << "SDL_GL_SetSwapInterval failed: " << SDL_GetError() << "\n";
    }

    SDL_GetWindowSizeInPixels(
        context.window,
        &context.window_width,
        &context.window_height
    );

    glViewport(
        0,
        0,
        context.window_width,
        context.window_height
    );

    return context;
}

void toggle_3d() {

    glDisable(GL_BLEND);

    glEnable(GL_DEPTH_TEST);
}

timing_context timing_setup(const window_context& context, int desired_fps_cap){
    timing_context timing;

    // read display refresh rate
    SDL_DisplayID display = SDL_GetDisplayForWindow(context.window);
    const char* displayName = SDL_GetDisplayName(display);

    const SDL_DisplayMode* mode = SDL_GetCurrentDisplayMode(display);

    float system_hz = 0.0f;
    if (mode) {
        system_hz = mode->refresh_rate;
        if (system_hz <= 0.0f && mode->refresh_rate_denominator != 0) {
            system_hz = (float)mode->refresh_rate_numerator / (float)mode->refresh_rate_denominator;
        }
    }

    int system_max_fps = 0;
    if (system_hz > 0.0f) system_max_fps = (int)std::lround(system_hz);

    std::cout << "Display: " << (displayName ? displayName : "(unknown)")
              << " | refresh_rate: " << system_max_fps << "\n";

    // IF the maximum is lower than manual cap, go to the maximum. If not, just manual cap
    if (system_max_fps > 0 && system_max_fps < desired_fps_cap) timing.fps_cap = system_max_fps;
    else timing.fps_cap = desired_fps_cap;

    std::cout << "FPS cap set to: " << timing.fps_cap << "\n";

    timing.dt = 1.0f / (float)timing.fps_cap; // fixed timestep at cap rate
    timing.accumulator = 0.0f;

    timing.last_counter = SDL_GetPerformanceCounter();
    timing.frequency = SDL_GetPerformanceFrequency();

    // frame limiter target (nanoseconds)
    timing.target_frame = (Uint64)(1000000000.0 / (double)timing.fps_cap);

    return timing;
}

void update_frame(timing_context& timing) {
    Uint64 now = SDL_GetPerformanceCounter();

    float frame_time =
        (now - timing.last_counter) / (float)timing.frequency;

    timing.last_counter = now;

    timing.accumulator += frame_time;
}

void sync_frame(const timing_context& timing){
    Uint64 ending_frame = SDL_GetTicksNS();
    Uint64 elapsed_time = ending_frame - timing.starting_frame;

    if (elapsed_time < timing.target_frame) {
        SDL_DelayPrecise(timing.target_frame - elapsed_time);
    }
}

void specific_cleanup(){
    std::cout << "fuckass\n";
}

void cleanup(renderer_resources& current_renderer, window_context& context){
    CleanUp(current_renderer);
    std::cout << "fix this\n";

    SDL_GL_DestroyContext(context.gl_context);
    SDL_DestroyWindow(context.window);
    SDL_Quit();

    std::cout<< "cleanup done";
}
