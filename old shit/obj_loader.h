#pragma once

#include "math_functions.h"

#include <vector>

struct vec2ff { 
    float x,y; 
};

struct tri {
    vec3f a,b,c;
    float min_x, max_x;
    float min_z, max_z;
    float min_y, max_y;
};

struct map_mesh {
    std::vector<float> vertices; // pos3 normal3
    std::vector<tri> tris;        // para "caminar" con raycast
};

bool loadObjMap(const char* path, map_mesh& out);

// bool sampleHeightOnMap(const std::vector<tri>& tris, float x, float z, float& out_y);
