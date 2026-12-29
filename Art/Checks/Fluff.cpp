// Link with the shared core and pass Assets/Cats/*.cat. Each exercise is
// also repeated with every alternate creator coat that fits that body.
#include "Model.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <map>

namespace {
using shadow::V3;
using Vertices = std::vector<SCVertex>;
int bodies = 0, fitted = 0, combinations = 0;
long long triangles = 0;
double smallest = 1;
V3 vector(const float *a) {
    return {a[0], a[1], a[2]};
}

void surface(const SCMesh &m, const Vertices &before, const Vertices &after) {
    for (int region = 0; region < 3; ++region) {
        const auto &part = m.parts[region];
        for (uint32_t j = 0; j < part.count; j += 3) {
            const auto k = m.indices + part.first + j;
            const auto normal = [&](const Vertices &mesh) {
                const V3 base = vector(mesh[k[0]].position);
                return cross(vector(mesh[k[1]].position) - base, vector(mesh[k[2]].position) - base);
            };
            const auto start = normal(before), end = normal(after);
            if (dot(start, start) < 1.e-16)
                continue;
            assert(dot(start, end) > 0);
            const double area = length(end) / length(start);
            assert(area > .1);
            smallest = std::min(smallest, area);
            ++triangles;
        }
    }
}

// Shadow's fine tail shows ridges particularly clearly. Measure the
// added width around each cross section, without a dependency on camera
// direction, projected lighting or the order of the triangles.
void continuousPlume(const SCModel &pet, const Vertices &source) {
    const auto &mesh = pet.mesh;
    const auto &tail = mesh.parts[1];
    const auto begin = mesh.indices + tail.first;
    std::vector<uint32_t> vertices(begin, begin + tail.count);
    std::sort(vertices.begin(), vertices.end());
    vertices.erase(std::unique(vertices.begin(), vertices.end()), vertices.end());
    double priorPeak = 0.;
    for (int fluff : {25, 50, 75, 100}) {
        auto copy = source;
        assert(sc_groom(&pet, {0, 0, 0, -1, fluff}, copy.data(), mesh.vertexCount));
        struct Band {
            double sum = 0.;
            int n = 0;
        };
        std::map<int, Band> rings;
        for (auto i : vertices) {
            const auto &v = source[i];
            double at = 0.;
            for (int j = 0; j < 4; ++j)
                at += (v.bones[j] - pet.rig.tail[0] + .5) * v.weights[j] / 255.;
            auto &band = rings[int(std::lround(at * 6.))];
            band.sum += length(vector(copy[i].position) - vector(v.position));
            ++band.n;
        }
        assert(rings.size() > 40);
        double peak = 0., last = 0.;
        bool tapering = false;
        for (const auto &item : rings) {
            const double width = item.second.sum / item.second.n;
            if (width < last - .0001)
                tapering = true;
            if (tapering)
                assert(width <= last + .0001);
            peak = std::max(peak, width);
            last = width;
        }
        assert(peak > priorPeak + .020 && last < .15 * peak && tapering);
        priorPeak = peak;
    }
    std::puts("Shadow: single tapered plume at 25, 50, 75 and 100 percent.");
}

void check(const SCModel &pet, const Vertices &source) {
    ++fitted;
    const auto &m = pet.mesh;
    std::vector<int> parts(m.vertexCount, -1);
    for (int i = 0; i < 3; ++i) {
        const auto &part = m.parts[i];
        for (uint32_t k = 0; k < part.count; ++k)
            parts[m.indices[part.first + k]] = i;
    }
    auto copy = source;
    const SCGroomStyle neutral{0, 0, 0, -1, 0};
    const auto apply = [&](SCGroomStyle look) {
        return sc_groom(&pet, look, copy.data(), m.vertexCount);
    };
    assert(!sc_groom(nullptr, neutral, copy.data(), m.vertexCount));
    assert(!sc_groom(&pet, neutral, nullptr, m.vertexCount));
    assert(!sc_groom(&pet, neutral, copy.data(), m.vertexCount - 1));
    assert(!sc_groom(&pet, neutral, const_cast<SCVertex *>(m.vertices), m.vertexCount));
    assert(!apply({5, 0, 0, 1, 0}) && !apply({0, 5, 0, 1, 0}) && !apply({0, 0, 7, 1, 0}));
    assert(!apply({0, 0, 1, -2, 0}) && !apply({0, 0, 1, 0x1000000, 0}));
    assert(!apply({1, 1, 1, -1, -1}) && !apply({1, 1, 1, -1, 101}));
    assert(apply(neutral));
    assert(!std::memcmp(copy.data(), source.data(), copy.size() * sizeof(SCVertex)));

    for (int n = 1; n <= 6; ++n) {
        // Stress the order used by both renderers. Check alternate colors
        // and contrasting auto pigment, and leave the four feet undisturbed.
        const int b = n <= 2 ? 0 : (n % 2 ? -100 : 100);
        auto before = source;
        assert(sc_shape_body(&pet, {b, b, b, b, b, b, b}, before.data(), m.vertexCount));
        const int h = n < 5 ? n : n - 4;
        const SCGroomStyle style{h, h, n, n % 2 ? -1 : 0x17a098, n <= 4 ? 100 : 45};
        copy = before;
        assert(apply(style));
        bool head = false, tail = false, chest = false;
        int changed = 0;
        for (int i = 0; i < m.vertexCount; ++i) {
            const auto &a = before[i], &v = copy[i];
            if (parts[i] < 0) {
                assert(!std::memcmp(&a, &v, sizeof(v)));
                continue;
            }
            assert(!std::memcmp(a.bones, v.bones, sizeof(v.bones)));
            assert(!std::memcmp(a.weights, v.weights, sizeof(v.weights)));
            const double move = length(vector(a.position) - vector(v.position));
            assert(std::isfinite(move) && move < .47);
            if (move > 0) {
                assert(std::abs(length(vector(v.normal)) - 1) < .0001);
                assert(parts[i] != 0 || a.position[2] > .30);
                if (parts[i] == 0)
                    chest = true;
                if (parts[i] == 1)
                    tail = true;
                if (parts[i] == 2)
                    head = true;
            }
            if (a.uv[0] != v.uv[0] || a.uv[1] != v.uv[1]) {
                assert(v.uv[0] >= 0 && v.uv[0] <= 65535 && v.uv[1] >= 0 && v.uv[1] <= 255);
                ++changed;
            }
        }
        assert(head && chest && (tail || !pet.tailLength));
        assert(changed > 100);
        surface(m, before, copy);
        ++combinations;
    }
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    for (int i = 1; i < argc; ++i) {
        auto pet = SCModel::open(argv[i]);
        assert(pet);
        const auto &m = pet->mesh;
        Vertices copy(m.vertices, m.vertices + m.vertexCount);
        if (!std::strcmp(m.name, "Shadow"))
            continuousPlume(*pet, copy);
        check(*pet, copy);
        assert(!std::memcmp(copy.data(), m.vertices, copy.size() * sizeof(SCVertex)));
        for (int j = 1; j <= sc_look_count(); ++j) {
            if (!std::strcmp(m.name, sc_look_info(j).base)) {
                assert(sc_model_look(pet.get(), j, -1, copy.data(), m.vertexCount));
                check(*pet, copy);
            }
        }
        ++bodies;
    }
    std::printf("%d pets, %d fitted coats, %d grooming combinations.\n", bodies, fitted, combinations);
    std::printf("%lld triangles preserved winding. Smallest relative area %.3f.\n", triangles, smallest);
}
