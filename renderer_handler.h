#pragma once
#include "models.h"

struct renderer_resources {
    GLuint prog=0, joint_buffer=0, joint_texture=0, white_texture=0;
    GLint u_view_projection=-1, u_model=-1, u_light_dir=-1;
    GLint u_skinned=-1, u_base_color=-1, u_alpha_cutoff=-1;
    GLint max_joint_texels=0;
};
renderer_resources createRenderer();
// The model matrix is object -> world. view_projection is world -> clip space.
void Draw3D(const renderer_resources& renderer, const model_instance& object, const mat4& view_projection);
void DrawOverlay(const renderer_resources& renderer, const mesh_buffers& quad, GLuint texture);
mesh_buffers create_screen_quad(bool gltf_texture=false);
void CleanUp(renderer_resources& renderer);
