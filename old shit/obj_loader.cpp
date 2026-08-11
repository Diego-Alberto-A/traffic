#include "obj_loader.h"

#include "math_functions.h"

#include <fstream>
#include <sstream>
#include <string>
#include <cmath>
#include <algorithm>

static vec3f sub3(vec3f a, vec3f b) { return { a.x - b.x, a.y - b.y, a.z - b.z }; }
static vec3f add3(vec3f a, vec3f b) { return { a.x + b.x, a.y + b.y, a.z + b.z }; }
static vec3f mul3(vec3f a, float s) { return { a.x * s, a.y * s, a.z * s }; }

static float dot3(vec3f a, vec3f b) { return a.x*b.x + a.y*b.y + a.z*b.z; }

static vec3f cross3(vec3f a, vec3f b) {
    return { a.y*b.z - a.z*b.y,
             a.z*b.x - a.x*b.z,
             a.x*b.y - a.y*b.x };
}

static vec3f norm3(vec3f v) {
    float len = std::sqrt(std::max(1e-12f, dot3(v, v)));
    return { v.x / len, v.y / len, v.z / len };
}

static bool parseFaceVert(const std::string& tok,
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

static vec3f getPos(const std::vector<vec3f>& arr, int idx) {
    int n = (int)arr.size();
    int i = idx < 0 ? n + idx + 1 : idx;
    i = i - 1;
    i = std::max(0, std::min(n - 1, i));
    return arr[i];
}

static vec3f getNor(const std::vector<vec3f>& arr, int idx) {
    int n = (int)arr.size();
    int i = idx < 0 ? n + idx + 1 : idx;
    i = i - 1;
    i = std::max(0, std::min(n - 1, i));
    return arr[i];
}

static vec2 getUV(const std::vector<vec2>& arr, int idx) {
    int n = (int)arr.size();
    int i = idx < 0 ? n + idx + 1 : idx;
    i = i - 1;
    i = std::max(0, std::min(n - 1, i));
    return arr[i];
}

bool loadObjMap(const char* path, map_mesh& out) {
    out.vertices.clear();
    out.tris.clear();

    std::ifstream f(path);
    if (!f) return false;

    std::vector<vec3f> pos;
    std::vector<vec3f> nor;
    std::vector<vec2> tex;

    std::string line;
    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;

        std::stringstream ss(line);
        std::string tag;
        ss >> tag;

        if (tag == "v") {
            vec3f p{};
            ss >> p.x >> p.y >> p.z;
            pos.push_back(p);
        }
        else if (tag == "vn") {
            vec3f n{};
            ss >> n.x >> n.y >> n.z;
            nor.push_back(norm3(n));
        }
        else if (tag == "vt") {
            vec2 uv{};
            ss >> uv.x >> uv.y;
            tex.push_back(uv);
        }
        else if (tag == "f") {

            std::vector<std::string> toks;
            std::string t;
            while (ss >> t) toks.push_back(t);
            if (toks.size() < 3) continue;

            // fan triangulation
            for (int i = 1; i + 1 < (int)toks.size(); i++) {

                int vi0, ti0, ni0;
                int vi1, ti1, ni1;
                int vi2, ti2, ni2;

                parseFaceVert(toks[0], vi0, ti0, ni0);
                parseFaceVert(toks[i], vi1, ti1, ni1);
                parseFaceVert(toks[i+1], vi2, ti2, ni2);

                vec3f a = getPos(pos, vi0);
                vec3f b = getPos(pos, vi1);
                vec3f c = getPos(pos, vi2);

                vec3f n{};
                bool has_n = (ni0 != 0 && ni1 != 0 && ni2 != 0 && !nor.empty());

                if (has_n) {
                    n = getNor(nor, ni0);
                } else {
                    n = norm3(cross3(sub3(b, a), sub3(c, a)));
                }

                vec2 uv0 = (ti0 != 0 && !tex.empty()) ? getUV(tex, ti0) : vec2{0,0};
                vec2 uv1 = (ti1 != 0 && !tex.empty()) ? getUV(tex, ti1) : vec2{0,0};
                vec2 uv2 = (ti2 != 0 && !tex.empty()) ? getUV(tex, ti2) : vec2{0,0};

                out.tris.push_back({ a, b, c, 
                    std::min({ a.x, b.x, c.x }), std::max({ a.x, b.x, c.x }), 
                    std::min({ a.z, b.z, c.z }), std::max({ a.z, b.z, c.z }),
                    std::min({ a.y, b.y, c.y }), std::max({ a.y, b.y, c.y })});

                // layout: pos3 normal3 uv2
                out.vertices.insert(out.vertices.end(),
                    { a.x, a.y, a.z,  n.x, n.y, n.z,  uv0.x, uv0.y });

                out.vertices.insert(out.vertices.end(),
                    { b.x, b.y, b.z,  n.x, n.y, n.z,  uv1.x, uv1.y });

                out.vertices.insert(out.vertices.end(),
                    { c.x, c.y, c.z,  n.x, n.y, n.z,  uv2.x, uv2.y });
            }
        }
    }

    return !out.vertices.empty() && !out.tris.empty();
}

static bool rayTri(vec3f ro, vec3f rd, const tri& t, float& out_t) {
    vec3f e1 = sub3(t.b, t.a);
    vec3f e2 = sub3(t.c, t.a);
    vec3f p = cross3(rd, e2);
    float det = dot3(e1, p);
    if (std::fabs(det) < 1e-8f) return false;

    float inv = 1.0f / det;
    vec3f s = sub3(ro, t.a);
    float u = inv * dot3(s, p);
    if (u < 0.0f || u > 1.0f) return false;

    vec3f q = cross3(s, e1);
    float v = inv * dot3(rd, q);
    if (v < 0.0f || (u + v) > 1.0f) return false;

    float tt = inv * dot3(e2, q);
    if (tt <= 0.0f) return false;

    out_t = tt;
    return true;
}

/*bool sampleHeightOnMap(const std::vector<tri>& tris, float x, float z, float& out_y) {
    vec3f ro{ x, 10000.0f, z };
    vec3f rd{ 0.0f, -1.0f, 0.0f };

    bool hit = false;
    float best_t = 1e30f;

    for (const auto& t : tris) {
        float tt;
        if (rayTri(ro, rd, t, tt)) {
            if (tt < best_t) {
                best_t = tt;
                hit = true;
            }
        }
    }

    if (!hit) return false;
    out_y = ro.y - best_t;
    return true;
}*/
