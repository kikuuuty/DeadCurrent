#pragma once
#include "world.hpp"
namespace dc {
struct ModelVertex {
    V p, n;
    float u, v;
};
void makeModel(Mesh mesh, std::vector<ModelVertex> &vertices, std::vector<uint32_t> &indices);
} // namespace dc
