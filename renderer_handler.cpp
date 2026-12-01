#include "renderer_handler.h"
#include <fstream>
#include <sstream>
#include <stdexcept>

namespace {
std::string load_file(const char* path) {
    std::ifstream file(path);
    if (!file) throw std::runtime_error(std::string("Cannot open shader: ")+path);
    std::ostringstream content; content<<file.rdbuf(); return content.str();
}
GLuint compile_shader(GLenum type, const std::string& source) {
    GLuint shader=glCreateShader(type);
    const char* text=source.c_str(); glShaderSource(shader,1,&text,nullptr); glCompileShader(shader);
    GLint okay=0; glGetShaderiv(shader,GL_COMPILE_STATUS,&okay);
    if (!okay) {
        char log[4096]; glGetShaderInfoLog(shader,sizeof(log),nullptr,log); glDeleteShader(shader);
        throw std::runtime_error(std::string("Shader compile failed: ")+log);
    }
    return shader;
}
void draw_mesh(const mesh_buffers& buffers) {
    glBindVertexArray(buffers.vao);
    glDrawElements(GL_TRIANGLES,buffers.index_count,GL_UNSIGNED_INT,nullptr);
    glBindVertexArray(0);
}
void set_material(const renderer_resources& r, const model& asset, int index) {
    material fallback;
    const auto& m=index<0?fallback:asset.materials.at(index);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D,m.image<0?r.white_texture:asset.images.at(m.image).id);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,m.min_filter);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,m.mag_filter);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,m.wrap_s);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,m.wrap_t);
    glUniform4fv(r.u_base_color,1,m.base_color.data());
    glUniform1f(r.u_alpha_cutoff,m.mask?m.alpha_cutoff:-1.0f);
    if (m.blend) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
    else { glDisable(GL_BLEND); glDepthMask(GL_TRUE); }
}
}

renderer_resources createRenderer() {
    renderer_resources r;
    GLuint vertex_shader=0,fragment_shader=0;
    try {
        vertex_shader=compile_shader(GL_VERTEX_SHADER,load_file("shaders/basic.vert"));
        fragment_shader=compile_shader(GL_FRAGMENT_SHADER,load_file("shaders/basic.frag"));
        r.prog=glCreateProgram();
        glAttachShader(r.prog,vertex_shader); glAttachShader(r.prog,fragment_shader); glLinkProgram(r.prog);
        GLint okay=0; glGetProgramiv(r.prog,GL_LINK_STATUS,&okay);
        if (!okay) { char log[4096]; glGetProgramInfoLog(r.prog,sizeof(log),nullptr,log); throw std::runtime_error(std::string("Shader link failed: ")+log); }
        glDeleteShader(vertex_shader); vertex_shader=0; glDeleteShader(fragment_shader); fragment_shader=0;
        r.u_view_projection=glGetUniformLocation(r.prog,"uViewProjection");
        r.u_model=glGetUniformLocation(r.prog,"uModel");
        r.u_light_dir=glGetUniformLocation(r.prog,"uLightDir");
        r.u_skinned=glGetUniformLocation(r.prog,"uSkinned");
        r.u_base_color=glGetUniformLocation(r.prog,"uBaseColor");
        r.u_alpha_cutoff=glGetUniformLocation(r.prog,"uAlphaCutoff");
        glUseProgram(r.prog);
        glUniform1i(glGetUniformLocation(r.prog,"uTexture"),0);
        glUniform1i(glGetUniformLocation(r.prog,"uJointMatrices"),1);
        glUniform3f(r.u_light_dir,-0.4f,-1.0f,-0.2f);
        glGenBuffers(1,&r.joint_buffer);
        glBindBuffer(GL_TEXTURE_BUFFER,r.joint_buffer);
        const mat4 identity=identity_matrix();
        glBufferData(GL_TEXTURE_BUFFER,sizeof(mat4),identity.m,GL_STREAM_DRAW);
        glGenTextures(1,&r.joint_texture);
        glActiveTexture(GL_TEXTURE1);
        glBindTexture(GL_TEXTURE_BUFFER,r.joint_texture);
        glTexBuffer(GL_TEXTURE_BUFFER,GL_RGBA32F,r.joint_buffer);
        glGetIntegerv(GL_MAX_TEXTURE_BUFFER_SIZE,&r.max_joint_texels);
        glActiveTexture(GL_TEXTURE0);
        glGenTextures(1,&r.white_texture);
        glBindTexture(GL_TEXTURE_2D,r.white_texture);
        const unsigned char white[]={255,255,255,255};
        glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,1,1,0,GL_RGBA,GL_UNSIGNED_BYTE,white);
        glGenerateMipmap(GL_TEXTURE_2D);
    } catch (...) {
        if (vertex_shader) glDeleteShader(vertex_shader);
        if (fragment_shader) glDeleteShader(fragment_shader);
        CleanUp(r); throw;
    }
    return r;
}

void Draw3D(const renderer_resources& r, const model_instance& object, const mat4& view_projection) {
    if (!object.asset) return;
    const auto& asset=*object.asset;
    glUseProgram(r.prog);
    glUniformMatrix4fv(r.u_view_projection,1,GL_FALSE,view_projection.m);
    for (std::size_t i=0; i<asset.nodes.size(); ++i) {
        const auto& node=asset.nodes[i];
        if (!node.active || node.mesh<0) continue;
        // Instance model matrix * glTF node transform = mesh-local -> world.
        const mat4 model_matrix=mult_ma(object.world_transform.model_matrix,object.node_world_matrices.at(i));
        glUniformMatrix4fv(r.u_model,1,GL_FALSE,model_matrix.m);
        const bool skinned=node.skin>=0;
        glUniform1i(r.u_skinned,skinned);
        if (skinned) {
            const auto matrices=object.joint_matrices(i);
            if (matrices.size()>std::size_t(r.max_joint_texels/4)) throw std::runtime_error("Skeleton exceeds GPU texture-buffer limit");
            glBindBuffer(GL_TEXTURE_BUFFER,r.joint_buffer);
            glBufferData(GL_TEXTURE_BUFFER,matrices.size()*sizeof(mat4),matrices.data(),GL_STREAM_DRAW);
            glActiveTexture(GL_TEXTURE1);
            glBindTexture(GL_TEXTURE_BUFFER,r.joint_texture);
        }
        for (const auto& primitive:asset.meshes.at(node.mesh)) {
            set_material(r,asset,primitive.material_index);
            draw_mesh(primitive.buffer);
        }
    }
    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
}

mesh_buffers create_screen_quad(bool gltf_texture) {
    std::vector<vertex> vertices(4);
    vertices[0].position={-1,-1,0}; vertices[0].uv={0,0};
    vertices[1].position={ 1,-1,0}; vertices[1].uv={1,0};
    vertices[2].position={ 1, 1,0}; vertices[2].uv={1,1};
    vertices[3].position={-1, 1,0}; vertices[3].uv={0,1};
    for (auto& v:vertices) v.normal={0,0,1};
    // Embedded glTF images retain their top-left origin; legacy UI images are flipped at load.
    if (gltf_texture) for (auto& v:vertices) v.uv.y=1.0f-v.uv.y;
    return create_mesh(vertices,{0,1,2,0,2,3});
}

void DrawOverlay(const renderer_resources& r, const mesh_buffers& quad, GLuint texture) {
    glUseProgram(r.prog);
    const mat4 identity=identity_matrix();
    glUniformMatrix4fv(r.u_model,1,GL_FALSE,identity.m);
    glUniformMatrix4fv(r.u_view_projection,1,GL_FALSE,identity.m);
    glUniform1i(r.u_skinned,0);
    glUniform4f(r.u_base_color,1,1,1,1); glUniform1f(r.u_alpha_cutoff,-1);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D,texture);
    glDisable(GL_DEPTH_TEST);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA,GL_ONE_MINUS_SRC_ALPHA);
    draw_mesh(quad);
    glDisable(GL_BLEND); glEnable(GL_DEPTH_TEST);
}

void CleanUp(renderer_resources& r) {
    glDeleteTextures(1,&r.white_texture); glDeleteTextures(1,&r.joint_texture);
    glDeleteBuffers(1,&r.joint_buffer); glDeleteProgram(r.prog);
    r={};
}
