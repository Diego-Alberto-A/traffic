// src/map_loader.h
#pragma once
#include <vector>

struct map_data {
    int w;
    int h;
    std::vector<char> tiles;

    int start_tx;
    int start_ty;
};

map_data loadMap(const char* path);

bool isSolid(const map_data& m, int tx, int ty);

bool collides(
    const map_data& m,
    float x_px, float y_px,
    float w_px, float h_px,
    int tile_size
);

void buildMapMesh(
    const map_data& m,
    int tile_size,
    std::vector<float>& vertices,
    std::vector<unsigned int>& indices
);
