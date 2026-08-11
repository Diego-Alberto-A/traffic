#include "renderer_handler.h"
#include "obj_loader.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_main.h>
#include <glad/gl.h>

#include <vector>
#include <iostream>
#include <cmath>
#include <algorithm>

struct vec3f { float x,y,z; };
static vec3f v3(float x,float y,float z){ return {x,y,z}; }
static vec3f add(vec3f a, vec3f b){ return {a.x+b.x,a.y+b.y,a.z+b.z}; }
static vec3f sub(vec3f a, vec3f b){ return {a.x-b.x,a.y-b.y,a.z-b.z}; }
static vec3f mul(vec3f a, float s){ return {a.x*s,a.y*s,a.z*s}; }
static float dot(vec3f a, vec3f b){ return a.x*b.x + a.y*b.y + a.z*b.z; }
static vec3f cross(vec3f a, vec3f b){ return {a.y*b.z-a.z*b.y, a.z*b.x-a.x*b.z, a.x*b.y-a.y*b.x}; }
static vec3f norm(vec3f v){
    float l = std::sqrt(std::max(1e-12f, dot(v,v)));
    return {v.x/l, v.y/l, v.z/l};
}

struct mat4 {
    float m[16]; // column-major
};

static mat4 ident() {
    mat4 r{};
    r.m[0]=1; r.m[5]=1; r.m[10]=1; r.m[15]=1;
    return r;
}

static mat4 mulm(mat4 a, mat4 b) {
    mat4 r{};
    for (int c=0;c<4;c++){
        for(int rrow=0;rrow<4;rrow++){
            r.m[c*4+rrow] =
                a.m[0*4+rrow]*b.m[c*4+0] +
                a.m[1*4+rrow]*b.m[c*4+1] +
                a.m[2*4+rrow]*b.m[c*4+2] +
                a.m[3*4+rrow]*b.m[c*4+3];
        }
    }
    return r;
}

static mat4 translate(vec3f t) {
    mat4 r = ident();
    r.m[12]=t.x; r.m[13]=t.y; r.m[14]=t.z;
    return r;
}

static mat4 scale(float s) {
    mat4 r{};
    r.m[0]=s; r.m[5]=s; r.m[10]=s; r.m[15]=1;
    return r;
}

static mat4 rotateY(float a) {
    mat4 r = ident();
    float c = std::cos(a);
    float s = std::sin(a);
    r.m[0]= c; r.m[8]= s;
    r.m[2]=-s; r.m[10]=c;
    return r;
}

static mat4 perspective(float fovy, float aspect, float zn, float zf) {
    mat4 r{};
    float f = 1.0f / std::tan(fovy * 0.5f);
    r.m[0] = f / aspect;
    r.m[5] = f;
    r.m[10] = (zf + zn) / (zn - zf);
    r.m[11] = -1.0f;
    r.m[14] = (2.0f * zf * zn) / (zn - zf);
    return r;
}

static mat4 lookAt(vec3f eye, vec3f at, vec3f up) {
    vec3f f = norm(sub(at, eye));
    vec3f s = norm(cross(f, up));
    vec3f u = cross(s, f);

    mat4 r = ident();
    r.m[0] = s.x; r.m[4] = s.y; r.m[8]  = s.z;
    r.m[1] = u.x; r.m[5] = u.y; r.m[9]  = u.z;
    r.m[2] =-f.x; r.m[6] =-f.y; r.m[10] =-f.z;

    r.m[12] = -dot(s, eye);
    r.m[13] = -dot(u, eye);
    r.m[14] =  dot(f, eye);
    return r;
}

static void buildCube(std::vector<float>& v) {
    // 12 tris, expandido, pos3 normal3
    v.clear();

    auto push = [&](float x,float y,float z, float nx,float ny,float nz){
        v.insert(v.end(), {x,y,z,nx,ny,nz});
    };

    // +Y
    push(-0.5f, 0.5f,-0.5f, 0,1,0); push( 0.5f, 0.5f,-0.5f, 0,1,0); push( 0.5f, 0.5f, 0.5f, 0,1,0);
    push(-0.5f, 0.5f,-0.5f, 0,1,0); push( 0.5f, 0.5f, 0.5f, 0,1,0); push(-0.5f, 0.5f, 0.5f, 0,1,0);

    // -Y
    push(-0.5f,-0.5f, 0.5f, 0,-1,0); push( 0.5f,-0.5f, 0.5f, 0,-1,0); push( 0.5f,-0.5f,-0.5f, 0,-1,0);
    push(-0.5f,-0.5f, 0.5f, 0,-1,0); push( 0.5f,-0.5f,-0.5f, 0,-1,0); push(-0.5f,-0.5f,-0.5f, 0,-1,0);

    // +X
    push(0.5f,-0.5f,-0.5f, 1,0,0); push(0.5f,-0.5f, 0.5f, 1,0,0); push(0.5f, 0.5f, 0.5f, 1,0,0);
    push(0.5f,-0.5f,-0.5f, 1,0,0); push(0.5f, 0.5f, 0.5f, 1,0,0); push(0.5f, 0.5f,-0.5f, 1,0,0);

    // -X
    push(-0.5f,-0.5f, 0.5f, -1,0,0); push(-0.5f,-0.5f,-0.5f, -1,0,0); push(-0.5f, 0.5f,-0.5f, -1,0,0);
    push(-0.5f,-0.5f, 0.5f, -1,0,0); push(-0.5f, 0.5f,-0.5f, -1,0,0); push(-0.5f, 0.5f, 0.5f, -1,0,0);

    // +Z
    push(-0.5f,-0.5f,0.5f, 0,0,1); push( 0.5f,-0.5f,0.5f, 0,0,1); push( 0.5f, 0.5f,0.5f, 0,0,1);
    push(-0.5f,-0.5f,0.5f, 0,0,1); push( 0.5f, 0.5f,0.5f, 0,0,1); push(-0.5f, 0.5f,0.5f, 0,0,1);

    // -Z
    push( 0.5f,-0.5f,-0.5f, 0,0,-1); push(-0.5f,-0.5f,-0.5f, 0,0,-1); push(-0.5f, 0.5f,-0.5f, 0,0,-1);
    push( 0.5f,-0.5f,-0.5f, 0,0,-1); push(-0.5f, 0.5f,-0.5f, 0,0,-1); push( 0.5f, 0.5f,-0.5f, 0,0,-1);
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

    map_mesh map;
    if (!loadObjMap("assets/map.obj", map)) {
        buildFallbackPlane(map, 25.0f, 0.0f);
    }

    
    std::cout << "Flag strawberry\n";

    mesh_buffers map_gpu = createMesh(map.vertices, GL_STATIC_DRAW);

    std::vector<float> cube_vertices;
    buildCube(cube_vertices);
    mesh_buffers cube_gpu = createMesh(cube_vertices, GL_STATIC_DRAW);

    vec3f player_pos = v3(0.0f, 2.0f, 0.0f);
    float player_height = 1.0f;

    float yaw = 0.0f; // camera/player facing
    float speed = 6.0f;

    Uint64 last_ns = SDL_GetTicksNS();

    bool running = true;
    SDL_Event e;

    std::cout << "Flag banana\n";

    while (running) {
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

        if (keys[SDL_SCANCODE_LEFT])  yaw += 1.8f * dt;
        if (keys[SDL_SCANCODE_RIGHT]) yaw -= 1.8f * dt;

        vec3f fwd = v3(std::sin(yaw), 0.0f, std::cos(yaw));
        vec3f rgt = v3(std::cos(yaw), 0.0f, -std::sin(yaw));

        vec3f move = v3(0,0,0);
        if (keys[SDL_SCANCODE_W]) move = add(move, fwd);
        if (keys[SDL_SCANCODE_S]) move = sub(move, fwd);
        if (keys[SDL_SCANCODE_A]) move = add(move, rgt);
        if (keys[SDL_SCANCODE_D]) move = sub(move, rgt);

        float ml = std::sqrt(std::max(1e-12f, dot(move, move)));
        if (ml > 0.0f) move = mul(move, 1.0f / ml);

        player_pos.x += move.x * speed * dt;
        player_pos.z += move.z * speed * dt;

        float ground_y = 0.0f;
        if (sampleHeightOnMap(map.tris, player_pos.x, player_pos.z, ground_y)) {
            player_pos.y = ground_y + player_height;
        } else {
            player_pos.y = std::max(player_pos.y - 9.0f * dt, player_height);
        }

        // camera follow
        vec3f cam_back = mul(fwd, -8.0f);
        vec3f cam_pos = add(player_pos, add(cam_back, v3(0.0f, 5.0f, 0.0f)));
        vec3f cam_at  = add(player_pos, v3(0.0f, 1.0f, 0.0f));

        float aspect = (window_height > 0) ? (float)window_width / (float)window_height : 1.0f;

        mat4 proj = perspective(60.0f * 3.1415926f / 180.0f, aspect, 0.1f, 500.0f);
        mat4 view = lookAt(cam_pos, cam_at, v3(0,1,0));

        glClearColor(0.06f, 0.07f, 0.09f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(r_r.prog);

        glUniform3f(r_r.u_light_dir, -0.4f, -1.0f, -0.2f);

        // map
        {
            mat4 model = ident();
            mat4 vp = mulm(proj, view);
            mat4 mvp = mulm(vp, model);

            glUniformMatrix4fv(r_r.u_model, 1, GL_FALSE, model.m);
            glUniformMatrix4fv(r_r.u_mvp,   1, GL_FALSE, mvp.m);
            glUniform3f(r_r.u_color, 0.60f, 0.62f, 0.66f);

            DrawMesh(map_gpu);
        }

        // player cube
        {
            mat4 model = mulm(translate(player_pos), scale(0.8f));
            mat4 vp = mulm(proj, view);
            mat4 mvp = mulm(vp, model);

            glUniformMatrix4fv(r_r.u_model, 1, GL_FALSE, model.m);
            glUniformMatrix4fv(r_r.u_mvp,   1, GL_FALSE, mvp.m);
            glUniform3f(r_r.u_color, 0.95f, 0.30f, 0.22f);

            DrawMesh(cube_gpu);
        }

        SDL_GL_SwapWindow(window);
    }

    CleanUp(cube_gpu);
    CleanUp(map_gpu);
    CleanUp(r_r);

    SDL_GL_DestroyContext(gl_context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return 0;
}
