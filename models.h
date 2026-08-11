#pragma once
#include <glad/gl.h>

#include "math_functions.h"

#include <vector>
#include <string>
#include <unordered_map>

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

struct mesh_buffers {
    GLuint vao;
    GLuint vbo;
    GLsizei vert_count;
};

struct image_texture {
    GLuint id;
    int width;
    int height;
    int channels;
};

struct model {
    std::string model_id;
    map_mesh mesh;
    mesh_buffers buffer;
};

struct models_assets {
    std::unordered_map<std::string, image_texture*> textures;
    std::unordered_map<std::string, model> characters;
    std::unordered_map<std::string, model> maps;
};

models_assets load_assets();

mesh_buffers createMesh(const std::vector<float>& vertices, GLenum usage);

void updateMesh(mesh_buffers& m, const std::vector<float>& vertices, GLenum usage);

void CleanUp(mesh_buffers& m);