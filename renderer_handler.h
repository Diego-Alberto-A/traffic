#pragma once

#include "models.h"

#include <glad/gl.h>
#include <vector>
#include <string>
#include <unordered_map>

struct renderer_resources {
    GLuint prog;
    GLint u_mvp;
    GLint u_model;
    GLint u_light_dir;
    GLint u_color;
};

renderer_resources createRenderer();

void DrawMesh(const mesh_buffers& m);

void Draw3D(const renderer_resources& r_r, const mat4& model, const mat4& proj, const mat4& view, const mesh_buffers& mesh_buffr);

void CleanUp(renderer_resources& r_r);

