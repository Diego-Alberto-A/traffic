#include "game_logic.h"
#include "engine_3d.h"

#include <SDL3/SDL.h>
#include <iostream>

#define pi 3.1415926

void event_based_inputs(bool& running, window_context& context, bool& active, bool& clicked_positively, bool& rejected, float& camera_distance){
    while (SDL_PollEvent(&context.event)){
        if (context.event.type == SDL_EVENT_QUIT) running = false;

        if (context.event.type == SDL_EVENT_WINDOW_RESIZED){
            context.window_width = context.event.window.data1;
            context.window_height = context.event.window.data2;
            glViewport(0, 0, context.window_width, context.window_height);
        }

        if (active && context.event.type == SDL_EVENT_MOUSE_BUTTON_DOWN){
            float x = context.event.button.x;
            float y = context.event.button.y;

            float min_x = context.window_width * 0.17f;
            float max_x = context.window_width * 0.83f;

            float min_y = context.window_height * 0.18f;
            float max_y = context.window_height * 0.82f;

            if (x >= min_x && x <= max_x &&
                y >= min_y && y <= max_y)
            {
                clicked_positively = true;
            }
            else
            {
                rejected = true;
            }
        }

        if (context.event.type == SDL_EVENT_MOUSE_WHEEL)
        {
            camera_distance -= context.event.wheel.y;

            if (camera_distance < 2.0f)
                camera_distance = 2.0f;

            if (camera_distance > 20.0f)
                camera_distance = 20.0f;
        }
    }
}

void polling_based_inputs(player& player, camera& camera, float dt)
{
    const bool* keys = SDL_GetKeyboardState(nullptr);

    // camera rotation

    if (keys[SDL_SCANCODE_LEFT])
        camera.yaw += 1.8f * dt;

    if (keys[SDL_SCANCODE_RIGHT])
        camera.yaw -= 1.8f * dt;

    if (keys[SDL_SCANCODE_UP])
        camera.pitch += 1.8f * dt;

    if (keys[SDL_SCANCODE_DOWN])
        camera.pitch -= 1.8f * dt;

    camera.pitch = std::clamp(camera.pitch, -1.2f, 1.2f);

    camera.update_basis();

    // movement intent

    player.move = v3(0.0f, 0.0f, 0.0f);

    if (keys[SDL_SCANCODE_W])
        player.move = basic_add(player.move, camera.fwd);

    if (keys[SDL_SCANCODE_S])
        player.move = basic_sub(player.move, camera.fwd);

    if (keys[SDL_SCANCODE_A])
        player.move = basic_add(player.move, camera.rgt);

    if (keys[SDL_SCANCODE_D])
        player.move = basic_sub(player.move, camera.rgt);

    if(keys[SDL_SCANCODE_SPACE])
        if(player.ci.grounded)
            player.vel_y = player.jump_force;

    // sprint

    if (keys[SDL_SCANCODE_LSHIFT] ||
        keys[SDL_SCANCODE_RSHIFT])
    {
        player.speed = 12.0f;
    }
    else
    {
        player.speed = 6.0f;
    }

    // debug

    if(keys[SDL_SCANCODE_R]) player.physical.world_transform.position = player.intial_position;

    if (keys[SDL_SCANCODE_E])
    {
        std::cout
            << "x: " << player.physical.world_transform.position.x
            << " y: " << player.physical.world_transform.position.y
            << " z: " << player.physical.world_transform.position.z
            << "\n";
    }
}

collide_info collide_and_slide_capsuleish(
    vec3f& pos,          // in/out: player feet position
    vec3f& disp,         // in/out: frame displacement (gets slid)
    float radius,
    float height,
    const std::vector<tri>& tris
){
    const vec3f up = v3(0,1,0);

    const float max_slope_deg = 85.0f;
    const float walkable = std::cos(max_slope_deg * pi / 180.0f); // ~0.087
    const float skin = 0.0015f;

    // clamp height so spheres make sense
    float h = std::max(height, radius*2.0f + 1e-3f);

    // broadphase aabb for the whole capsule (swept aabb: current->target)
    vec3f target = basic_add(pos, disp);

    float min_x = std::min(pos.x, target.x) - radius;
    float max_x = std::max(pos.x, target.x) + radius;
    float min_z = std::min(pos.z, target.z) - radius;
    float max_z = std::max(pos.z, target.z) + radius;
    float min_y = std::min(pos.y, target.y) - radius;
    float max_y = std::max(pos.y + h, target.y + h) + radius;

    // move first (discrete), then push out + slide (iterative)
    pos = target;

    collide_info info;

    // a few solver iterations is enough for "good enough" kinematic feel
    for (int iter = 0; iter < 6; ++iter)
    {
        float best_pen = 0.0f;
        vec3f best_n = {0,0,0};

        // sample 3 spheres along vertical body
        float y0 = pos.y + radius;
        float y1 = pos.y + h - radius;
        float ym = 0.5f * (y0 + y1);

        vec3f samples[3] = {
            v3(pos.x, y0, pos.z),
            v3(pos.x, ym, pos.z),
            v3(pos.x, y1, pos.z)
        };

        bool found_pen = false;

        for (const tri& t : tris)
        {
            // broadphase: tri aabb vs swept capsule aabb
            if (t.max_x < min_x || t.min_x > max_x) continue;
            if (t.max_z < min_z || t.min_z > max_z) continue;
            if (t.max_y < min_y || t.min_y > max_y) continue;

            // skip degenerate triangles
            vec3f tri_n = cross_product(basic_sub(t.b, t.a), basic_sub(t.c, t.a));
            if (tri_n.sqr_length() < 1e-10f) continue;

            for (int si = 0; si < 3; ++si)
            {
                vec3f s = samples[si];
                vec3f cp = closest_point_on_triangle(s, t.a, t.b, t.c);
                vec3f d  = basic_sub(s, cp);
                float d2 = d.sqr_length();

                if (d2 < radius*radius)
                {
                    float dist = std::sqrt(std::max(1e-12f, d2));
                    float pen  = radius - dist;

                    vec3f n;
                    if (dist > 1e-6f) n = basic_mult(d, 1.0f / dist);
                    else {
                        // fallback: use tri normal, but orient opposite motion
                        vec3f nn = normalizado_vector(tri_n);
                        if (dot_product(nn, disp) > 0.0f) nn = basic_mult(nn, -1.0f);
                        n = nn;
                    }

                    if (pen > best_pen) {
                        best_pen = pen;
                        best_n = n;
                        found_pen = true;
                    }
                }
            }
        }

        if (!found_pen) break;

        info.hit = true;
        info.hit_normal = best_n;

        // classify
        float align = dot_product(best_n, up);
        if (align >= walkable) info.grounded = true;
        if (align <= -0.5f)    info.ceiling  = true;

        // push out
        pos = basic_add(pos, basic_mult(best_n, best_pen + skin));

        // slide: only remove component that goes into the surface
        float into = dot_product(disp, best_n);
        if (into < 0.0f) {
            disp = basic_sub(disp, basic_mult(best_n, into));
        }

        // update swept aabb after correction (keeps broadphase sane)
        target = basic_add(pos, disp);
        min_x = std::min(pos.x, target.x) - radius;
        max_x = std::max(pos.x, target.x) + radius;
        min_z = std::min(pos.z, target.z) - radius;
        max_z = std::max(pos.z, target.z) + radius;
        min_y = std::min(pos.y, target.y) - radius;
        max_y = std::max(pos.y + h, target.y + h) + radius;
    }

    return info;
}

void move_player(player& player, const model& map, float dt)
{
    if (player.move.length() > 0.001f)
    {
        float target = std::atan2f(player.move.x, player.move.z);

        float step = pi * dt;

        float delta = normalize_angle(target - player.physical.world_transform.yaw);

        if (std::fabs(delta) <= step)
            player.physical.world_transform.yaw = target;
        else
            player.physical.world_transform.yaw += step * (delta > 0 ? 1.0f : -1.0f);
    }

    player.move = normalizado_vector(player.move);

    vec3f disp = v3(player.move.x * player.speed * dt, 0.0f, player.move.z * player.speed * dt);

    const float gravity = 10.0f;

    player.vel_y -= gravity * dt;

    disp.y = player.vel_y * dt;

    player.ci = collide_and_slide_capsuleish(
        player.physical.world_transform.position,
        disp,
        player.radius,
        player.height,
        map.collision_triangles
    );

    if (player.ci.grounded && player.vel_y < 0.0f) player.vel_y = 0.0f;
    if (player.ci.ceiling && player.vel_y > 0.0f) player.vel_y = 0.0f;

    if(player.physical.world_transform.position.y < -100) player.physical.world_transform.position = player.intial_position;
}

void move_camera(camera& camera, const player& player, const window_context& window)
{
    vec3f cam_back = basic_mult(camera.fwd, -camera.distance);

    vec3f cam_pos = basic_add(player.physical.world_transform.position, basic_add(cam_back, v3(0.0f, 5.0f, 0.0f)));

    vec3f cam_at = basic_add(player.physical.world_transform.position, v3(0.0f, 1.0f, 0.0f));

    float aspect = (window.window_height > 0) ? (float)window.window_width / (float)window.window_height : 1.0f;

    camera.proj = perspective(60.0f * pi / 180.0f, aspect, 0.1f, 500.0f);

    camera.view = look_at(cam_pos, cam_at, v3(0, 1, 0));
}

bool check_boundary(
    player& player,
    const std::pair<float, float>& x_range,
    const std::pair<float, float>& z_range)
{
    float x_min = std::min(x_range.first, x_range.second);
    float x_max = std::max(x_range.first, x_range.second);

    float z_min = std::min(z_range.first, z_range.second);
    float z_max = std::max(z_range.first, z_range.second);

    return player.physical.world_transform.position.x >= x_min &&
           player.physical.world_transform.position.x <= x_max &&
           player.physical.world_transform.position.z >= z_min &&
           player.physical.world_transform.position.z <= z_max;
}
