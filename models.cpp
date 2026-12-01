#include "models.h"
#include "external/stb_image.h"
#include <cstddef>
#include <filesystem>
#include <limits>
#include <memory>
#include <stdexcept>

mesh_buffers create_mesh(const std::vector<vertex>& vertices, const std::vector<std::uint32_t>& indices) {
    if (indices.size()>std::size_t(std::numeric_limits<GLsizei>::max())) throw std::runtime_error("Mesh exceeds draw index limit");
    mesh_buffers result;
    glGenVertexArrays(1,&result.vao);
    glBindVertexArray(result.vao);
    glGenBuffers(1,&result.vbo);
    glBindBuffer(GL_ARRAY_BUFFER,result.vbo);
    glBufferData(GL_ARRAY_BUFFER,vertices.size()*sizeof(vertex),vertices.data(),GL_STATIC_DRAW);
    glGenBuffers(1,&result.ebo);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER,result.ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,indices.size()*sizeof(std::uint32_t),indices.data(),GL_STATIC_DRAW);
    const std::size_t offsets[]={offsetof(vertex,position),offsetof(vertex,normal),offsetof(vertex,uv),offsetof(vertex,joints),offsetof(vertex,weights)};
    const GLint widths[]={3,3,2,4,4};
    for (GLuint i=0; i<5; ++i) {
        glVertexAttribPointer(i,widths[i],GL_FLOAT,GL_FALSE,sizeof(vertex),reinterpret_cast<void*>(offsets[i]));
        glEnableVertexAttribArray(i);
    }
    glBindVertexArray(0);
    result.index_count=GLsizei(indices.size());
    return result;
}

image_texture load_texture(const std::string& path, bool flip_vertically) {
    image_texture image;
    int channels;
    stbi_set_flip_vertically_on_load(flip_vertically);
    std::unique_ptr<unsigned char,decltype(&stbi_image_free)> data(
        stbi_load(path.c_str(),&image.width,&image.height,&channels,4),stbi_image_free);
    stbi_set_flip_vertically_on_load(false);
    if (!data) throw std::runtime_error("Cannot load texture: " + path);
    image.rgba.assign(data.get(),data.get()+std::size_t(image.width)*image.height*4);
    return image;
}

void upload_texture(image_texture& image) {
    if (image.id) return;
    GLint max_size=0;
    glGetIntegerv(GL_MAX_TEXTURE_SIZE,&max_size);
    if (image.width>max_size || image.height>max_size || image.rgba.empty()) throw std::runtime_error("Texture exceeds GPU limit or has no pixels");
    glGenTextures(1,&image.id);
    glBindTexture(GL_TEXTURE_2D,image.id);
    glTexImage2D(GL_TEXTURE_2D,0,GL_RGBA8,image.width,image.height,0,GL_RGBA,GL_UNSIGNED_BYTE,image.rgba.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    // The existing pixel-filtered look is retained for standalone UI images.
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MIN_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_MAG_FILTER,GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_S,GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D,GL_TEXTURE_WRAP_T,GL_CLAMP_TO_EDGE);
    std::vector<unsigned char>().swap(image.rgba);
}

void upload_model(model& asset) {
    try {
        for (auto& image:asset.images) upload_texture(image);
        for (auto& mesh:asset.meshes) for (auto& primitive:mesh) {
            primitive.buffer=create_mesh(primitive.vertices,primitive.indices);
            std::vector<vertex>().swap(primitive.vertices);
            std::vector<std::uint32_t>().swap(primitive.indices);
        }
    } catch (...) { CleanUp(asset); throw; }
}

models_assets load_assets(const std::vector<std::string>& map_ids, const std::vector<std::string>& character_ids) {
    models_assets assets;
    try {
        auto load=[&](const auto& ids, const char* folder, auto& destination, bool collision) {
            for (const auto& id:ids) {
                auto path=std::filesystem::path("assets")/folder/(id+".glb");
                auto [it,inserted]=destination.try_emplace(id);
                if (!inserted) continue;
                it->second=load_glb(path.string(),collision);
                upload_model(it->second);
            }
        };
        load(map_ids,"maps",assets.maps,true);
        load(character_ids,"characters",assets.characters,false);
        auto& message=assets.textures["mensaje"];
        message=load_texture("assets/textures/mensaje.png",true);
        upload_texture(message);
    } catch (...) { CleanUp(assets); throw; }
    return assets;
}

void CleanUp(mesh_buffers& buffers) {
    glDeleteBuffers(1,&buffers.ebo);
    glDeleteBuffers(1,&buffers.vbo);
    glDeleteVertexArrays(1,&buffers.vao);
    buffers={};
}
void CleanUp(model& asset) {
    for (auto& mesh:asset.meshes) for (auto& primitive:mesh) CleanUp(primitive.buffer);
    for (auto& image:asset.images) { glDeleteTextures(1,&image.id); image.id=0; }
}
void CleanUp(models_assets& assets) {
    for (auto& [id,asset]:assets.maps) CleanUp(asset);
    for (auto& [id,asset]:assets.characters) CleanUp(asset);
    for (auto& [id,image]:assets.textures) { glDeleteTextures(1,&image.id); image.id=0; }
}
