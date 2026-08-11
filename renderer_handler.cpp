#include "renderer_handler.h"

#include "models.h"

#include <string>
#include <fstream>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <unordered_map>

static std::string loadFile(const char* path, const char* name) {
    std::ifstream file(path);
    if (!file) {
        std::cout << name << "\n";
        throw std::runtime_error("Failed to open the file");
    }
    std::stringstream buffer;
    buffer << file.rdbuf();
    return buffer.str();
}

static GLuint compileShader(GLenum type, const char* src) {
    GLuint shader = glCreateShader(type);
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint ok = 0;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        std::cerr << "Shader compile failed:\n" << log << "\n";
    }
    return shader;
}

static GLuint linkProgram(GLuint vs, GLuint fs) {
    GLuint prog = glCreateProgram();
    glAttachShader(prog, vs);
    glAttachShader(prog, fs);
    glLinkProgram(prog);

    GLint ok = 0;
    glGetProgramiv(prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        char log[1024];
        glGetProgramInfoLog(prog, sizeof(log), nullptr, log);
        std::cerr << "Program link failed:\n" << log << "\n";
    }
    return prog;
}

renderer_resources createRenderer() {
    std::string vertSrc = loadFile("shaders/basic.vert", "vertex file");
    std::string fragSrc = loadFile("shaders/basic.frag", "fragment file");

    GLuint vs = compileShader(GL_VERTEX_SHADER, vertSrc.c_str());
    GLuint fs = compileShader(GL_FRAGMENT_SHADER, fragSrc.c_str());
    GLuint prog = linkProgram(vs, fs);

    glDeleteShader(vs);
    glDeleteShader(fs);

    GLint u_mvp       = glGetUniformLocation(prog, "uMVP");
    GLint u_model     = glGetUniformLocation(prog, "uModel");
    GLint u_light_dir = glGetUniformLocation(prog, "uLightDir");
    GLint u_color     = glGetUniformLocation(prog, "uColor");

    return { prog, u_mvp, u_model, u_light_dir, u_color };
}

void DrawMesh(const mesh_buffers& m) {
    glBindVertexArray(m.vao);
    glDrawArrays(GL_TRIANGLES, 0, m.vert_count);
    glBindVertexArray(0);
}

void Draw3D(const renderer_resources& r_r, const mat4& model, const mat4& proj, const mat4& view, const mesh_buffers& mesh_buffr){
    mat4 vp = mult_ma(proj, view);
    mat4 mvp = mult_ma(vp, model);

    glUniformMatrix4fv(r_r.u_model, 1, GL_FALSE, model.m);
    glUniformMatrix4fv(r_r.u_mvp,   1, GL_FALSE, mvp.m);
    glUniform3f(r_r.u_color, 0.60f, 0.62f, 0.66f);

    DrawMesh(mesh_buffr);
}

void CleanUp(renderer_resources& r_r) {
    glDeleteProgram(r_r.prog);
    r_r.prog = 0;
    r_r.u_mvp = r_r.u_model = r_r.u_light_dir = r_r.u_color = -1;
}