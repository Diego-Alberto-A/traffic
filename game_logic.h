#pragma once 

#include "math_functions.h"
#include "models.h"
#include "engine_3d.h"

#include <string>

struct entity {
    vec3f position = v3(8.0f, 12.0f, 0.0f);
    model* skin;
};

struct collide_info {
    bool hit = false;
    bool grounded = false;
    bool ceiling = false;
    vec3f hit_normal = {0,0,0};
};

struct player {
    entity physical;
    
    vec3f intial_position;
    vec3f move = v3(0,0,0);

    collide_info ci;

    float yaw = 0.0f;
    float speed = 6.0f;
    float radius = 0.8f;
    float height = 1.0f;
    float vel_y = 0.0f;
    float jump_force = 6.0f;
};

void event_based_inputs(bool& running, window_context& context, bool& active, bool& clicked_positively, bool& rejected, float& camera_distance);

void polling_based_inputs(player& player, camera& camera, float dt);

void move_player(player& player, const model& map, float dt);

void move_camera(camera& camera, const player& player, const window_context& window);

bool check_boundary(player& player, const std::pair<float, float>& x_range, const std::pair<float, float>& z_range);