#include "renderer_handler.h"
#include "obj_loader.h"
#include "math_functions.h"
#include "ai_helpers.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <glad/gl.h>

#include <iostream>
#include <cmath>

/*#include <vector>
#include <algorithm>
#include <unordered_map>*/

#define pi 3.1415926

// #include <algorithm> // for std::min/std::max

void Draw3D(const renderer_resources& r_r, const mat4& model, const mat4& proj, const mat4& view, const mesh_buffers& mesh_buffr){
    mat4 vp = mult_ma(proj, view);
    mat4 mvp = mult_ma(vp, model);

    glUniformMatrix4fv(r_r.u_model, 1, GL_FALSE, model.m);
    glUniformMatrix4fv(r_r.u_mvp,   1, GL_FALSE, mvp.m);
    glUniform3f(r_r.u_color, 0.60f, 0.62f, 0.66f);

    DrawMesh(mesh_buffr);
}

int main(int argc, char** argv) {
    (void)argc; (void)argv;
  
    std::cerr << "Flag bull\n";

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        std::cerr << "SDL_Init failed: " << SDL_GetError() << "\n";
        return 1;
    }

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    int window_width = 960;
    int window_height = 540;

    SDL_Window* window = SDL_CreateWindow(
        "chelin",
        window_width,
        window_height,
        SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE
    );

    
    std::cout << "Flag apple\n";

    if (!window) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }

    SDL_GLContext gl_context = SDL_GL_CreateContext(window);
    if (!gl_context) {
        std::cerr << "SDL_GL_CreateContext failed: " << SDL_GetError() << "\n";
        SDL_DestroyWindow(window);
        SDL_Quit();
        return 1;
    }
    
    std::cout << "Flag grape\n";

    SDL_GL_MakeCurrent(window, gl_context);

    if (!gladLoadGL((GLADloadfunc)SDL_GL_GetProcAddress)) {
        std::cerr << "Failed to initialize GLAD\n";
        return 1;
    }

    SDL_GetWindowSizeInPixels(window, &window_width, &window_height);
    glViewport(0, 0, window_width, window_height);

    glEnable(GL_DEPTH_TEST);



    renderer_resources r_r = createRenderer();

    std::cout << "Flag melon\n";

    image_texture pink = loadTexture("assets/pink.png");

    image_texture map_texture = loadTexture("assets/map.png");

    image_texture capy_texture = loadTexture("assets/capy_color.png");

    std::cout << "Flag peach\n";

    map_mesh map;
    loadObjMap("assets/map.obj", map);

    map_mesh capy;
    loadObjMap("assets/capy.obj", capy);

    map_mesh collision_mesh;
    loadObjMap("assets/collision.obj", collision_mesh);

    float player_radius = 0.8f;

    std::cout << "Flag strawberry\n";

    mesh_buffers col_gpu = createMesh(collision_mesh.vertices, GL_STATIC_DRAW);

    mesh_buffers map_gpu = createMesh(map.vertices, GL_STATIC_DRAW);

    mesh_buffers capy_gpu = createMesh(capy.vertices, GL_STATIC_DRAW);

    mat4 model;

    /*std::vector<float> cube_vertices;
    buildCube(cube_vertices);
    mesh_buffers cube_gpu = createMesh(cube_vertices, GL_STATIC_DRAW);*/

    vec3f player_pos = v3(8.0f, 2.0f, 0.0f);
    float player_height = 1.0f;

    float camera_yaw = 0.0f; // camera facing
    float player_yaw = 0.0f; // player facing
    float speed = 6.0f;

    Uint64 last_ns = SDL_GetTicksNS();

    bool running = true;
    SDL_Event e;

    std::cout << "Flag banana\n";

    while (running) {

        /*if (camera_yaw > pi) camera_yaw -= (pi * 2);
        if (camera_yaw < -pi) camera_yaw += (pi * 2);

        if (player_yaw > pi) player_yaw -= (pi * 2);
        if (player_yaw < -pi) player_yaw += (pi * 2);*/

        camera_yaw = normalize_angle(camera_yaw);
        player_yaw = normalize_angle(player_yaw);
        

        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_EVENT_QUIT) running = false;

            if (e.type == SDL_EVENT_WINDOW_RESIZED) {
                window_width = e.window.data1;
                window_height = e.window.data2;
                glViewport(0, 0, window_width, window_height);
            }
        }

        const bool* keys = SDL_GetKeyboardState(nullptr);
        if (keys[SDL_SCANCODE_ESCAPE]) running = false;

        Uint64 now_ns = SDL_GetTicksNS();
        float dt = (float)((double)(now_ns - last_ns) / 1000000000.0);
        last_ns = now_ns;

        speed = 6.0f;

        if (keys[SDL_SCANCODE_LEFT])  camera_yaw += 1.8f * dt;
        if (keys[SDL_SCANCODE_RIGHT]) camera_yaw -= 1.8f * dt;

        vec3f fwd = v3(std::sin(camera_yaw), 0.0f, std::cos(camera_yaw));
        vec3f rgt = v3(std::cos(camera_yaw), 0.0f, -std::sin(camera_yaw));

        vec3f move = v3(0,0,0);
        if (keys[SDL_SCANCODE_W]) {
            move = basic_add(move, fwd);
            /*if(player_yaw < camera_yaw) player_yaw += 1.8f * dt;
            if(player_yaw > camera_yaw) player_yaw -= 1.8f * dt;*/
        }

        if (keys[SDL_SCANCODE_S]){
            move = basic_sub(move, fwd);
            /*if(player_yaw < camera_yaw + pi) player_yaw += 1.8f * dt;
            if(player_yaw > camera_yaw + pi) player_yaw -= 1.8f * dt;*/
        }

        if (keys[SDL_SCANCODE_A]) 
        {
            move = basic_add(move, rgt);
            /*if(player_yaw < camera_yaw + (pi/2)) player_yaw += 1.8f * dt;
            if(player_yaw > camera_yaw + (pi/2)) player_yaw -= 1.8f * dt;*/
        }
        if (keys[SDL_SCANCODE_D]) 
        {
            move = basic_sub(move, rgt);
            /*if(player_yaw < camera_yaw - (pi/2)) player_yaw += 1.8f * dt;
            if(player_yaw > camera_yaw - (pi/2)) player_yaw -= 1.8f * dt;*/
        }

        if (move.length() > 0.001f)
        {
            float target = std::atan2f(move.x, move.z);

            /*float delta = target - player_yaw;
            delta = std::fmodf(delta + pi, 2*pi) - pi;   // normalize to [-pi, pi]*/

            float step = pi * dt;

            float delta = normalize_angle(target - player_yaw);
            //player_yaw = normalize_angle(player_yaw + step * (delta > 0 ? 1.0f : -1.0f));

            if (std::fabs(delta) <= step)
                player_yaw = target;
            else
                player_yaw += step * (delta > 0 ? 1.0f : -1.0f);
        }


        if (keys[SDL_SCANCODE_LSHIFT] || keys[SDL_SCANCODE_RSHIFT]) speed = 12.0f;

        if (keys[SDL_SCANCODE_E]) std::cout << "x: " << player_pos.x << " y: " << player_pos.y << std::endl;

        float ml = std::sqrt(std::max(1e-12f, dot_product(move, move)));
        if (ml > 0.0f) move = basic_mult(move, 1.0f / ml);

        /*player_pos.x += move.x * speed * dt;
        player_pos.z += move.z * speed * dt;*/

        /*vec3f desired = player_pos;
        desired.x += move.x * speed * dt;
        desired.z += move.z * speed * dt;

        player_pos = resolveCollisions(desired);*/

        /*float ground_y = 0.0f;
        if (sampleHeightOnMap(map.tris, player_pos.x, player_pos.z, ground_y)) {
            player_pos.y = ground_y + player_height;
        } else {
            player_pos.y = std::max(player_pos.y - 9.0f * dt, player_height);
        }*/

         // --
        // camera follow
         // --

        /*bool collision_bool = true; 
        if(collision_bool){ 
            vec3f new_pos = player_pos; 

            float future_x = player_pos.x + move.x * speed * dt;
            float future_z = player_pos.z + move.z * speed * dt;

            for (const tri& t : collision_mesh.tris) {
                if (future_x >= t.min_x && future_x <= t.max_x && future_z >= t.min_z && future_z <= t.max_z){
                    vec3f normal = normalizado_vector(
                        cross_product(
                            basic_sub(t.b, t.a), 
                            basic_sub(t.c, t.a)));
                

                    vec3f up = v3(0, 1, 0);

                    float alignment = dot_product(normal, up);
                    float wall_threshold = 0.087;   // ~cos(85°);
                    float flat_floor_threshold = 0.999f;

                    if (alignment >= flat_floor_threshold){
                        //this should never happen
                        //running = false;
                        std::cout << "floor\n";
                    }
                    else if (alignment > wall_threshold){
                        std::cout << "slope\n";
                    }
                    else{
                        std::cout << "found\n";
                        player_pos.x -= move.x * speed * dt;
                        player_pos.z -= move.z * speed * dt;
                        std::cout << "x: " << normal.x << " y: "<< normal.y << " z: " << normal.z << "\n";
                        std::cout << "min y: " << t.min_y << " max y: " << t.max_y << "\n";

                        break;
                    }

                    
                }
            }
        }*/

        // --
        // movement + collision
        // MADE WITH AI
        // THIS PART WAS MADE WITH AI
        // --

        vec3f disp = v3(move.x * speed * dt, 0.0f, move.z * speed * dt);

        // gravity hook (default off)
        static float vel_y = 0.0f;
        const float gravity = 0.0f; // set to 20.0f or 9.81f later
        vel_y -= gravity * dt;
        disp.y = vel_y * dt;

        // do proper collision vs triangles (capsule-ish)
        collide_info ci = collide_and_slide_capsuleish(
            player_pos, disp,
            player_radius,
            player_height,
            collision_mesh.tris
        );

        // apply remaining displacement after sliding
        player_pos = basic_add(player_pos, disp);

        // resolve vertical velocity
        if (ci.grounded && vel_y < 0.0f) vel_y = 0.0f;
        if (ci.ceiling  && vel_y > 0.0f) vel_y = 0.0f;
         
        vec3f cam_back = basic_mult(fwd, -8.0f);
        vec3f cam_pos = basic_add(player_pos, basic_add(cam_back, v3(0.0f, 5.0f, 0.0f)));
        vec3f cam_at  = basic_add(player_pos, v3(0.0f, 1.0f, 0.0f));

        float aspect = (window_height > 0) ? (float)window_width / (float)window_height : 1.0f;

        mat4 proj = perspective(60.0f * pi / 180.0f, aspect, 0.1f, 500.0f);
        mat4 view = look_at(cam_pos, cam_at, v3(0,1,0));

        // finishes ai

        // --
        // Render
        // --

        glClearColor(0.06f, 0.07f, 0.09f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(r_r.prog);
        glUniform3f(r_r.u_light_dir, -0.4f, -1.0f, -0.2f);

        glActiveTexture(GL_TEXTURE0);
        //glBindTexture(GL_TEXTURE_2D, map_texture.id);
        
        glUniform1i(glGetUniformLocation(r_r.prog,"uTexture"),0);
        

        // map
        model = identity_matrix();

        /*glBindTexture(GL_TEXTURE_2D, pink.id);
        Draw3D(r_r, model, proj, view, col_gpu);*/

        glBindTexture(GL_TEXTURE_2D, map_texture.id);
        Draw3D(r_r, model, proj, view, map_gpu);


        glBindTexture(GL_TEXTURE_2D, capy_texture.id);
        // mat4 model = mult_ma(translate(player_pos), scale(0.8f));
        model = mult_ma(translate(player_pos), mult_ma(rotate_y(player_yaw), scale(0.8f)));
        Draw3D(r_r, model, proj, view, capy_gpu);

        SDL_GL_SwapWindow(window);
    }

    //CleanUp(cube_gpu);
    CleanUp(col_gpu);
    CleanUp(capy_gpu);
    CleanUp(map_gpu);
    CleanUp(r_r);

    SDL_GL_DestroyContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
