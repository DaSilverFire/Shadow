#pragma once
#include "PetMesh.hpp"

namespace win::exchange {
struct Vec {
    float x = 0, y = 0, z = 0;
    Vec operator+(Vec b) const { return {x + b.x, y + b.y, z + b.z}; }
    Vec operator-(Vec b) const { return {x - b.x, y - b.y, z - b.z}; }
    Vec operator*(Vec b) const { return {x * b.x, y * b.y, z * b.z}; }
    Vec operator*(float b) const { return {x * b, y * b, z * b}; }
    Vec cross(Vec b) const { return {y * b.z - z * b.y, z * b.x - x * b.z, x * b.y - y * b.x}; }
    float dot(Vec b) const { return x * b.x + y * b.y + z * b.z; }
    float length2() const { return dot(*this); }
    bool finite() const { return std::isfinite(x) && std::isfinite(y) && std::isfinite(z); }
    bool valid() const { return finite() && std::max({std::abs(x), std::abs(y), std::abs(z)}) < 1e8f; }
    void into(float *out) const { out[0] = x; out[1] = y; out[2] = z; }
    Vec toShadow() const { return {x, -z, y}; }
};
inline Vec point(const SCVertex &v) { return {v.position[0], v.position[1], v.position[2]}; }
int joint(std::string name);
struct MeshBuilder {
    using Influence = std::pair<int, float>;
    PetMesh mesh;
    vector<Vec> normals;
    vector<bool> authored;
    uint32_t vertex(Vec position, Vec normal, Vec color, int owner, vector<Influence> weights = {}, std::array<float, 2> coords = {});
    void triangle(uint32_t a, uint32_t b, uint32_t c);
    MeshRef finish();
};
} // namespace win::exchange
