#include "models.h"

#include "math_functions.h"
#include <glad/gl.h>

#include <vector>
#include <string>
#include <iostream>
#include <fstream>
#include <sstream>
#include <filesystem>

#include "external/stb_image.h"

bool parseFaceVert(const std::string& tok,
                          int& vi, int& ti, int& ni)
{
    // soporta:
    // v
    // v/vt
    // v//vn
    // v/vt/vn

    vi = ti = ni = 0;

    int s1 = -1, s2 = -1;
    for (int i = 0; i < (int)tok.size(); i++) {
        if (tok[i] == '/') {
            if (s1 < 0) s1 = i;
            else { s2 = i; break; }
        }
    }

    if (s1 < 0) {
        vi = std::stoi(tok);
        return true;
    }

    std::string a = tok.substr(0, s1);
    if (!a.empty()) vi = std::stoi(a);

    if (s2 < 0) {
        std::string b = tok.substr(s1 + 1);
        if (!b.empty()) ti = std::stoi(b);
        return true;
    }

    std::string b = tok.substr(s1 + 1, s2 - s1 - 1);
    std::string c = tok.substr(s2 + 1);

    if (!b.empty()) ti = std::stoi(b);
    if (!c.empty()) ni = std::stoi(c);

    return true;
}

vec3f getPos(const std::vector<vec3f>& arr, int idx) {
    int n = (int)arr.size();
    int i = idx < 0 ? n + idx + 1 : idx;
    i = i - 1;
    i = std::max(0, std::min(n - 1, i));
    return arr[i];
}

vec3f getNor(const std::vector<vec3f>& arr, int idx) {
    int n = (int)arr.size();
    int i = idx < 0 ? n + idx + 1 : idx;
    i = i - 1;
    i = std::max(0, std::min(n - 1, i));
    return arr[i];
}

vec2 getUV(const std::vector<vec2>& arr, int idx) {
    int n = (int)arr.size();
    int i = idx < 0 ? n + idx + 1 : idx;
    i = i - 1;
    i = std::max(0, std::min(n - 1, i));
    return arr[i];
}

struct face_vert {
    int vi = 0;
    int ti = 0;
    int ni = 0;
};

static inline void skip_spaces(char*& p)
{
    while (*p == ' ' || *p == '\t') {
        ++p;
    }
}

static inline bool is_space_or_end(char c)
{
    return c == '\0' || c == ' ' || c == '\t';
}

static bool read_float(char*& p, float& out)
{
    skip_spaces(p);

    char* end = p;
    out = std::strtof(p, &end);

    if (end == p) {
        return false;
    }

    p = end;
    return true;
}

static bool read_face_vert(char*& p, face_vert& out)
{
    skip_spaces(p);

    if (*p == '\0') {
        return false;
    }

    char* end = p;

    out.vi = (int)std::strtol(p, &end, 10);

    if (end == p) {
        return false;
    }

    p = end;
    out.ti = 0;
    out.ni = 0;

    if (*p == '/') {
        ++p;

        if (*p != '/' && !is_space_or_end(*p)) {
            out.ti = (int)std::strtol(p, &end, 10);
            p = end;
        }

        if (*p == '/') {
            ++p;

            if (!is_space_or_end(*p)) {
                out.ni = (int)std::strtol(p, &end, 10);
                p = end;
            }
        }
    }

    return true;
}

static bool get_vec3_obj(const std::vector<vec3f>& v, int idx, vec3f& out)
{
    if (idx == 0) {
        return false;
    }

    int real = 0;

    if (idx > 0) {
        real = idx - 1;
    } else {
        real = (int)v.size() + idx;
    }

    if (real < 0 || real >= (int)v.size()) {
        return false;
    }

    out = v[real];
    return true;
}

static bool get_vec2_obj(const std::vector<vec2>& v, int idx, vec2& out)
{
    if (idx == 0) {
        return false;
    }

    int real = 0;

    if (idx > 0) {
        real = idx - 1;
    } else {
        real = (int)v.size() + idx;
    }

    if (real < 0 || real >= (int)v.size()) {
        return false;
    }

    out = v[real];
    return true;
}

static inline void push_vertex(
    std::vector<float>& vertices,
    const vec3f& p,
    const vec3f& n,
    const vec2& uv
)
{
    vertices.push_back(p.x);
    vertices.push_back(p.y);
    vertices.push_back(p.z);

    vertices.push_back(n.x);
    vertices.push_back(n.y);
    vertices.push_back(n.z);

    vertices.push_back(uv.x);
    vertices.push_back(uv.y);
}

bool loadObjMap(const char* path, map_mesh& out)
{
    out.vertices.clear();
    out.tris.clear();

    std::ifstream f(path);

    if (!f) {
        return false;
    }

    std::vector<vec3f> pos;
    std::vector<vec3f> nor;
    std::vector<vec2> tex;

    pos.reserve(65536);
    nor.reserve(65536);
    tex.reserve(65536);

    out.vertices.reserve(1024 * 1024);
    out.tris.reserve(65536);

    std::string line;
    line.reserve(512);

    std::vector<face_vert> face;
    face.reserve(16);

    while (std::getline(f, line)) {

        if (!line.empty() && line.back() == '\r') {
            line.pop_back();
        }

        if (line.empty()) {
            continue;
        }

        char* p = line.data();

        skip_spaces(p);

        if (*p == '\0' || *p == '#') {
            continue;
        }

        // v x y z
        if (p[0] == 'v' && (p[1] == ' ' || p[1] == '\t')) {

            p += 1;

            vec3f v{};

            if (
                read_float(p, v.x) &&
                read_float(p, v.y) &&
                read_float(p, v.z)
            ) {
                pos.push_back(v);
            }
        }

        // vn x y z
        else if (p[0] == 'v' && p[1] == 'n' && (p[2] == ' ' || p[2] == '\t')) {

            p += 2;

            vec3f n{};

            if (
                read_float(p, n.x) &&
                read_float(p, n.y) &&
                read_float(p, n.z)
            ) {
                nor.push_back(normalizado_vector(n));
            }
        }

        // vt u v
        else if (p[0] == 'v' && p[1] == 't' && (p[2] == ' ' || p[2] == '\t')) {

            p += 2;

            vec2 uv{};

            if (
                read_float(p, uv.x) &&
                read_float(p, uv.y)
            ) {
                tex.push_back(uv);
            }
        }

        // f ...
        else if (p[0] == 'f' && (p[1] == ' ' || p[1] == '\t')) {

            p += 1;

            face.clear();

            while (*p != '\0') {
                face_vert fv{};

                if (!read_face_vert(p, fv)) {
                    break;
                }

                face.push_back(fv);

                skip_spaces(p);
            }

            if (face.size() < 3) {
                continue;
            }

            // fan triangulation
            for (int i = 1; i + 1 < (int)face.size(); ++i) {

                const face_vert& f0 = face[0];
                const face_vert& f1 = face[i];
                const face_vert& f2 = face[i + 1];

                vec3f a{};
                vec3f b{};
                vec3f c{};

                if (
                    !get_vec3_obj(pos, f0.vi, a) ||
                    !get_vec3_obj(pos, f1.vi, b) ||
                    !get_vec3_obj(pos, f2.vi, c)
                ) {
                    continue;
                }

                vec3f n{};

                bool has_n =
                    f0.ni != 0 &&
                    f1.ni != 0 &&
                    f2.ni != 0 &&
                    !nor.empty() &&
                    get_vec3_obj(nor, f0.ni, n);

                if (!has_n) {
                    n = normalizado_vector(
                        cross_product(
                            basic_sub(b, a),
                            basic_sub(c, a)
                        )
                    );
                }

                vec2 uv0{0, 0};
                vec2 uv1{0, 0};
                vec2 uv2{0, 0};

                if (!tex.empty()) {
                    get_vec2_obj(tex, f0.ti, uv0);
                    get_vec2_obj(tex, f1.ti, uv1);
                    get_vec2_obj(tex, f2.ti, uv2);
                }

                float min_x = std::min(std::min(a.x, b.x), c.x);
                float max_x = std::max(std::max(a.x, b.x), c.x);

                float min_z = std::min(std::min(a.z, b.z), c.z);
                float max_z = std::max(std::max(a.z, b.z), c.z);

                float min_y = std::min(std::min(a.y, b.y), c.y);
                float max_y = std::max(std::max(a.y, b.y), c.y);

                out.tris.push_back({
                    a, b, c,

                    min_x,
                    max_x,

                    min_z,
                    max_z,

                    min_y,
                    max_y
                });

                push_vertex(out.vertices, a, n, uv0);
                push_vertex(out.vertices, b, n, uv1);
                push_vertex(out.vertices, c, n, uv2);
            }
        }
    }

    return !out.vertices.empty() && !out.tris.empty();
}

image_texture loadTexture(const std::string& path)
{
    image_texture tex{};
    
    glGenTextures(1, &tex.id);
    glBindTexture(GL_TEXTURE_2D, tex.id);

    // Wrapping
    /*glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    // Filtering (good default)
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);*/

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);


    stbi_set_flip_vertically_on_load(true);

    unsigned char* data = stbi_load(
        path.c_str(),
        &tex.width,
        &tex.height,
        &tex.channels,
        0
    );

    if (!data)
    {
        std::cout << "Failed to load texture: " << path << "\n";
        return tex;
    }

    GLenum format = GL_RGB;
    if (tex.channels == 4) format = GL_RGBA;
    else if (tex.channels == 3) format = GL_RGB;
    else if (tex.channels == 1) format = GL_RED;

    glTexImage2D(
        GL_TEXTURE_2D,
        0,
        format,
        tex.width,
        tex.height,
        0,
        format,
        GL_UNSIGNED_BYTE,
        data
    );

    //glGenerateMipmap(GL_TEXTURE_2D);

    stbi_image_free(data);

    glBindTexture(GL_TEXTURE_2D, 0);

    return tex;
}

mesh_buffers createMesh(const std::vector<float>& vertices, GLenum usage){
    GLuint vao=0,vbo=0;

    glGenVertexArrays(1,&vao);
    glBindVertexArray(vao);

    glGenBuffers(1,&vbo);
    glBindBuffer(GL_ARRAY_BUFFER,vbo);
    glBufferData(GL_ARRAY_BUFFER,
        vertices.size()*sizeof(float),
        vertices.data(),usage);

    // pos3 normal3 uv2
    glVertexAttribPointer(0,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1,3,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(3*sizeof(float)));
    glEnableVertexAttribArray(1);

    glVertexAttribPointer(2,2,GL_FLOAT,GL_FALSE,8*sizeof(float),(void*)(6*sizeof(float)));
    glEnableVertexAttribArray(2);

    glBindVertexArray(0);

    GLsizei vert_count = vertices.size()/8;
    return {vao,vbo,vert_count};
}

models_assets load_assets()
{
    models_assets assets;

    // =====================================================
    // CHARACTERS
    // =====================================================

    std::cout << "loading characters\n";

    for (const auto& entry :
         std::filesystem::directory_iterator("assets/characters"))
    {
        if (!entry.is_regular_file())
            continue;

        if (entry.path().extension() != ".obj")
            continue;

        model mdl{};

        mdl.model_id =
            entry.path().stem().string();

        if (!loadObjMap(
                entry.path().string().c_str(),
                mdl.mesh))
        {
            std::cerr
                << "Failed loading "
                << entry.path()
                << "\n";

            continue;
        }

        mdl.buffer =
            createMesh(
                mdl.mesh.vertices,
                GL_STATIC_DRAW
            );

        assets.characters[mdl.model_id] =
            std::move(mdl);
    }

    // =====================================================
    // MAPS
    // =====================================================

    std::cout << "loading maps\n";

    for (const auto& entry :
         std::filesystem::directory_iterator("assets/maps"))
    {
        if (!entry.is_regular_file())
            continue;

        if (entry.path().extension() != ".obj")
            continue;

        model mdl{};

        mdl.model_id =
            entry.path().stem().string();

        if (!loadObjMap(
                entry.path().string().c_str(),
                mdl.mesh))
        {
            std::cerr
                << "Failed loading "
                << entry.path()
                << "\n";

            continue;
        }

        mdl.buffer =
            createMesh(
                mdl.mesh.vertices,
                GL_STATIC_DRAW
            );

        assets.maps[mdl.model_id] =
            std::move(mdl);
    }

    std::cout << "loading textures\n";

    for (const auto& entry : std::filesystem::directory_iterator("assets/textures"))
    {
        if (!entry.is_regular_file())
            continue;

        if (entry.path().extension() != ".png")
            continue;

        std::string id = entry.path().stem().string();

        image_texture* tex = new image_texture;
        *tex = loadTexture(entry.path().string().c_str());

        assets.textures[id] = tex;
    }

    return assets;
}

/*mesh_buffers createMeshOld(const std::vector<float>& vertices, GLenum usage) {
    GLuint vao = 0;
    GLuint vbo = 0;

    glGenVertexArrays(1, &vao);
    glBindVertexArray(vao);

    glGenBuffers(1, &vbo);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vertices.size() * sizeof(float)), vertices.data(), usage);

    // layout: pos3, normal3
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 6 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    glBindVertexArray(0);

    GLsizei vert_count = (GLsizei)(vertices.size() / 6);
    return { vao, vbo, vert_count };
}*/

void updateMesh(mesh_buffers& m, const std::vector<float>& vertices, GLenum usage) {
    glBindBuffer(GL_ARRAY_BUFFER, m.vbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(vertices.size() * sizeof(float)), vertices.data(), usage);
    m.vert_count = (GLsizei)(vertices.size() / 8);
}

void CleanUp(mesh_buffers& m) {
    glDeleteBuffers(1, &m.vbo);
    glDeleteVertexArrays(1, &m.vao);
    m.vao = m.vbo = 0;
    m.vert_count = 0;
}
