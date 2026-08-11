// src/map_loader.cpp
#include "map_loader.h"
#include <fstream>
#include <string>
#include <algorithm>

static void addRectDraw(
    std::vector<float>& vertices,
    std::vector<unsigned int>& indices,
    float x, float y,
    float w, float h,
    float r, float g, float b, float a
) {
    unsigned int base = (unsigned int)(vertices.size() / 6);

    vertices.insert(vertices.end(), {
        x,     y,     r, g, b, a,
        x + w, y,     r, g, b, a,
        x + w, y + h, r, g, b, a,
        x,     y + h, r, g, b, a
    });

    indices.insert(indices.end(), {
        base + 0, base + 1, base + 2,
        base + 0, base + 2, base + 3
    });
}

map_data loadMap(const char* path) {
    std::ifstream f(path);
    if (!f) {
        return { 0, 0, {}, -1, -1 };
    }

    std::vector<std::string> lines;
    std::string line;

    while (std::getline(f, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (!line.empty()) lines.push_back(line);
    }

    int h = (int)lines.size();
    int w = 0;
    for (auto& s : lines) w = std::max(w, (int)s.size());

    std::vector<char> tiles;
    tiles.resize((size_t)w * (size_t)h, '.');

    int start_tx = -1;
    int start_ty = -1;

    // guardo y=0 abajo, así que invierto
    for (int row = 0; row < h; row++) {
        int ty = (h - 1) - row;
        const std::string& s = lines[row];

        for (int tx = 0; tx < (int)s.size(); tx++) {
            char c = s[tx];
            tiles[(size_t)ty * (size_t)w + (size_t)tx] = c;

            if (c == 'S') {
                start_tx = tx;
                start_ty = ty;
                tiles[(size_t)ty * (size_t)w + (size_t)tx] = '.'; // el piso lo pinto yo
            }
        }
    }

    return { w, h, std::move(tiles), start_tx, start_ty };
}

bool isSolid(const map_data& m, int tx, int ty) {
    if (tx < 0 || ty < 0 || tx >= m.w || ty >= m.h) return true;
    char c = m.tiles[(size_t)ty * (size_t)m.w + (size_t)tx];
    return (c == '#');
}

bool collides(
    const map_data& m,
    float x_px, float y_px,
    float w_px, float h_px,
    int tile_size
) {
    int left   = (int)(x_px / tile_size);
    int right  = (int)((x_px + w_px - 1.0f) / tile_size);
    int bottom = (int)(y_px / tile_size);
    int top    = (int)((y_px + h_px - 1.0f) / tile_size);

    for (int ty = bottom; ty <= top; ty++) {
        for (int tx = left; tx <= right; tx++) {
            if (isSolid(m, tx, ty)) return true;
        }
    }
    return false;
}

static void tileColor(char c, float& r, float& g, float& b, float& a) {
    a = 1.0f;

    if (c == '#') { r = 0.16f; g = 0.18f; b = 0.22f; return; } // pared
    if (c == 'g') { r = 0.20f; g = 0.45f; b = 0.25f; return; } // pasto
    if (c == 'w') { r = 0.20f; g = 0.35f; b = 0.65f; return; } // agua
    if (c == 'd') { r = 0.45f; g = 0.35f; b = 0.20f; return; } // tierra

    // default: piso
    r = 0.22f; g = 0.23f; b = 0.26f;
}

void buildMapMesh(
    const map_data& m,
    int tile_size,
    std::vector<float>& vertices,
    std::vector<unsigned int>& indices
) {
    vertices.clear();
    indices.clear();

    for (int ty = 0; ty < m.h; ty++) {
        for (int tx = 0; tx < m.w; tx++) {
            char c = m.tiles[(size_t)ty * (size_t)m.w + (size_t)tx];
            if (c == '.') continue;

            float r, g, b, a;
            tileColor(c, r, g, b, a);

            float x = (float)(tx * tile_size);
            float y = (float)(ty * tile_size);

            addRectDraw(vertices, indices, x, y, (float)tile_size, (float)tile_size, r, g, b, a);
        }
    }
}
