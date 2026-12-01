#pragma once
#include <glad/gl.h>
#include "math_functions.h"
#include <array>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>

struct tri {
    vec3f a,b,c;
    float min_x, max_x, min_z, max_z, min_y, max_y;
};
struct vertex {
    vec3f position{};
    vec3f normal{0,1,0};
    vec2 uv{};
    std::array<float,4> joints{};
    std::array<float,4> weights{};
};
struct mesh_buffers {
    GLuint vao=0, vbo=0, ebo=0;
    GLsizei index_count=0;
};
struct image_texture {
    GLuint id=0;
    int width=0, height=0;
    std::vector<unsigned char> rgba;
};
struct material {
    int image=-1;
    std::array<float,4> base_color{1,1,1,1};
    int min_filter=GL_LINEAR_MIPMAP_LINEAR, mag_filter=GL_LINEAR;
    int wrap_s=GL_REPEAT, wrap_t=GL_REPEAT;
    bool blend=false, mask=false;
    float alpha_cutoff=0.5f;
};
struct mesh_primitive {
    std::vector<vertex> vertices;
    std::vector<std::uint32_t> indices;
    mesh_buffers buffer;
    int material_index=-1;
    bool skinned=false;
};
struct model_node {
    std::string name;
    int parent=-1, mesh=-1, skin=-1;
    vec3f translation{0,0,0}, scaling{1,1,1};
    std::array<float,4> rotation{0,0,0,1};
    mat4 local_matrix=identity_matrix();
    bool has_matrix=false, active=false;
};
struct skeleton {
    std::string name;
    std::vector<int> joints; // Indices into the model's node hierarchy.
    std::vector<mat4> inverse_bind_matrices;
};
enum class animation_path { translation, rotation, scale };
enum class interpolation { step, linear, cubic_spline };
struct animation_channel {
    int node=-1;
    animation_path path=animation_path::translation;
    interpolation mode=interpolation::linear;
    std::vector<float> times;
    std::vector<std::array<float,4>> values; // CUBICSPLINE: in tangent, value, out tangent.
};
struct animation_clip {
    std::string name;
    float duration=0;
    std::vector<animation_channel> channels;
};
// Shared asset: geometry, materials, bind pose, skeletons, and animation clips.
struct model {
    std::string model_id;
    std::vector<std::vector<mesh_primitive>> meshes;
    std::vector<model_node> nodes;
    std::vector<int> node_order; // Parents precede children.
    std::vector<skeleton> skeletons;
    std::vector<animation_clip> animations;
    std::vector<image_texture> images;
    std::vector<material> materials;
    std::vector<tri> collision_triangles; // Static scene in asset space, including node transforms.
};
// Per-object state. Instances share an asset but have independent transforms and playback.
struct model_instance {
    const model* asset=nullptr;
    transform world_transform;
    std::vector<mat4> node_world_matrices;
    int animation_index=-1;
    float animation_time=0, playback_speed=1;
    bool playing=false, loop=true;

    void bind(const model& source);
    void play_animation(std::size_t index, bool repeat=true);
    void stop_animation();
    void update_animation(float dt);
    void evaluate_pose();
    std::vector<mat4> joint_matrices(std::size_t mesh_node) const;
};
struct models_assets {
    std::unordered_map<std::string, model> characters, maps;
    std::unordered_map<std::string, image_texture> textures; // Standalone UI textures.
};
model load_glb(const std::string& path, bool build_collision=false); // CPU only, no GL context needed.
void upload_model(model& asset);
image_texture load_texture(const std::string& path, bool flip_vertically=false);
void upload_texture(image_texture& image);
models_assets load_assets(const std::vector<std::string>& map_ids, const std::vector<std::string>& character_ids);
mesh_buffers create_mesh(const std::vector<vertex>& vertices, const std::vector<std::uint32_t>& indices);
void CleanUp(mesh_buffers& buffers);
void CleanUp(model& asset);
void CleanUp(models_assets& assets);
