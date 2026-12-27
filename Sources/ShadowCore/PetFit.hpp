#pragma once
// Import-time skin transfer. All inputs are local arrays, never files or
// executable model data. The display loop uses the ordinary 48-matrix skin.
#include "Model.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <vector>

namespace shadow::fitting {
using Point = std::array<float, 3>;
struct Sample {
    Point place;
    int vertex;
};

// A surface guide made from one known puppet. Do not borrow its animated
// eyes, jaw, yarn, or other tiny moving decorations for a neighbouring cheek.
struct Guide {
    const SCMesh &mesh;
    std::vector<Sample> cloud;
    static bool allowed(int bone) {
        return bone > 0 && (bone <= 5 || bone == 7 || bone == 12 || (bone >= 17 && bone < 43));
    }
    explicit Guide(const SCMesh &source) : mesh(source) {
        cloud.reserve(mesh.vertexCount / 2);
        for (int i = 0; i < mesh.vertexCount; ++i) {
            const auto &v = mesh.vertices[i];
            if (allowed(v.bones[0]) && v.weights[0])
                cloud.push_back({{v.position[0], v.position[1], v.position[2]}, i});
        }
        partition(0, int(cloud.size()), 0);
    }
    void partition(int first, int past, int axis) {
        if (past - first <= 1)
            return;
        const int mid = first + (past - first) / 2;
        std::nth_element(cloud.begin() + first, cloud.begin() + mid, cloud.begin() + past,
                         [axis](const Sample &a, const Sample &b) {
                             return a.place[axis] < b.place[axis] ||
                                    (a.place[axis] == b.place[axis] && a.vertex < b.vertex);
                         });
        partition(first, mid, (axis + 1) % 3);
        partition(mid + 1, past, (axis + 1) % 3);
    }
    int nearest(const Point &p, int first, int past, int axis, float &distance) const {
        if (first >= past)
            return -1;
        const int mid = first + (past - first) / 2;
        const auto &q = cloud[mid];
        const float dx = p[0] - q.place[0], dy = p[1] - q.place[1], dz = p[2] - q.place[2];
        const float r = dx * dx + dy * dy + dz * dz;
        int answer = -1;
        if (r < distance) {
            answer = q.vertex;
            distance = r;
        }
        const float delta = p[axis] - q.place[axis];
        const int next = (axis + 1) % 3;
        auto visit = [&](bool left) {
            const int hit = nearest(p, left ? first : mid + 1, left ? mid : past, next, distance);
            if (hit >= 0)
                answer = hit;
        };
        visit(delta < 0);
        if (delta * delta < distance)
            visit(delta >= 0);
        return answer;
    }
};

// Blend eight neighbouring samples before selecting the four largest
// influences. Cache the occupied cells only. Thin seams on a muzzle must
// move as one surface even if there are duplicated UV or material vertices.
struct Field {
    static constexpr int width = 49;
    static constexpr float density = 10.f;
    const Guide &surface;
    std::vector<int> cells;
    explicit Field(const Guide &guide) : surface(guide), cells(width * width * width, -1) {}
    void bind(SCVertex &v) {
        std::array<float, 43> total{};
        int at[3];
        float f[3];
        for (int k = 0; k < 3; ++k) {
            const float x =
                std::clamp(v.position[k] * density + (k == 2 ? 2.f : 24.f), 0.f, float(width - 1));
            at[k] = std::min(width - 2, int(x));
            f[k] = x - at[k];
        }
        for (int i = 0; i < 8; ++i) {
            const int a = i & 1, b = (i >> 1) & 1, c = i >> 2;
            const float weight = (a ? f[0] : 1 - f[0]) * (b ? f[1] : 1 - f[1]) * (c ? f[2] : 1 - f[2]);
            if (weight <= 0)
                continue;
            const int x = at[0] + a, y = at[1] + b, z = at[2] + c;
            int &id = cells[(z * width + y) * width + x];
            if (id < 0) {
                float distance = std::numeric_limits<float>::infinity();
                const Point point{(x - 24) / density, (y - 24) / density, (z - 2) / density};
                id = surface.nearest(point, 0, int(surface.cloud.size()), 0, distance);
            }
            if (id < 0)
                continue;
            const auto &near = surface.mesh.vertices[id];
            for (int j = 0; j < 4; ++j)
                if (Guide::allowed(near.bones[j]))
                    total[near.bones[j]] += weight * near.weights[j];
        }
        float sum = 0, top[4]{};
        for (int i = 0; i < 4; ++i) {
            auto best = std::max_element(total.begin(), total.end());
            v.bones[i] = uint8_t(best - total.begin());
            top[i] = *best;
            sum += *best;
            *best = 0;
        }
        if (sum <= 0) {
            v.bones[0] = 3;
            v.weights[0] = 255;
            return;
        }
        int remaining = 255;
        for (int i = 3; i > 0; --i) {
            const int w = std::clamp(int(std::lround(top[i] * 255 / sum)), 0, remaining);
            v.weights[i] = uint8_t(w);
            remaining -= w;
        }
        v.weights[0] = uint8_t(remaining);
    }
};
// Tiny independent objects (a paw, a sleeve of fur, a cheek) must not get
// pulled apart by samples from both sides of the body. First find islands
// of triangles. Continuous sculptures still follow the smooth surface field.
struct Pieces {
    struct Bounds {
        Point lo{99, 99, 99}, hi{-99, -99, -99};
        int count = 0;
    };
    std::vector<int> parent;
    std::vector<Bounds> shape;
    int root(int i) {
        while (i != parent[i]) {
            parent[i] = parent[parent[i]];
            i = parent[i];
        }
        return i;
    }
    Pieces(SCVertex *v, int n, const uint32_t *index, int length) : parent(n), shape(n) {
        for (int i = 0; i < n; ++i)
            parent[i] = i;
        for (int i = 0; i < length; i += 3) {
            const int a = root(index[i]);
            parent[root(index[i + 1])] = a;
            parent[root(index[i + 2])] = a;
        }
        for (int i = 0; i < n; ++i) {
            auto &b = shape[root(i)];
            ++b.count;
            for (int k = 0; k < 3; ++k) {
                b.lo[k] = std::min(b.lo[k], v[i].position[k]);
                b.hi[k] = std::max(b.hi[k], v[i].position[k]);
            }
        }
    }
    bool attach(SCVertex &v, int i, const Skeleton &rig) {
        auto &b = shape[root(i)];
        if (b.count < 12)
            return false;
        const double x = (b.hi[0] + b.lo[0]) * .5, y = (b.hi[1] + b.lo[1]) * .5,
                     z = (b.hi[2] + b.lo[2]) * .5;
        const double w = b.hi[0] - b.lo[0], d = b.hi[1] - b.lo[1], h = b.hi[2] - b.lo[2];
        auto assign = [&](int first, int second, double q) {
            const int k = int(std::lround(255 * std::clamp(q, 0., 1.)));
            v.weights[0] = uint8_t(std::max(k, 255 - k));
            v.weights[1] = uint8_t(std::min(k, 255 - k));
            v.bones[0] = uint8_t(k > 127 ? second : first);
            v.bones[1] = uint8_t(k > 127 ? first : second);
            return true;
        };
        auto solid = [&](int j) { return assign(j, j, 0.); };
        const int side = x < 0;
        if (w < .61 && d < .74 && h < .77 && std::abs(x) > .09 && std::abs(y) > .14 && z < .87) {
            if (z < .246 && h < .46)
                return solid(y < 0 ? rig.hand[side] : rig.foot[side]);
            if (b.lo[2] > .061 && z > .295) {
                if (y < 0)
                    return solid(z > .56 ? rig.arm[side] : rig.forearm[side]);
                return solid(z > .602 ? rig.thigh[side] : z > .39 ? rig.shin[side] : rig.hock[side]);
            }
        }
        if (w > .56 && d > 1.11 && b.lo[2] > .238 && b.hi[2] < 1.63) {
            const double along = (v.position[1] + .415) / .447;
            return along <= 1 ? assign(rig.chest, rig.spine, along)
                              : assign(rig.spine, rig.pelvis, along - 1);
        }
        if (y < -.35 && b.lo[2] > .74 && z > 1.08 && b.hi[2] < 2.21 && d < 1.39) {
            if (z > 1.78 && std::abs(x) > .155 && w < .62 && h < .94)
                return solid(rig.ear[side]);
            return solid(rig.head);
        }
        if (y > .83 && b.hi[2] > 1.11 && b.lo[2] > .49 && d < 1.43) {
            // Project onto the curved bind chain, with half of each ring
            // shared by the two adjacent links. A seam won't catch on a hip.
            const V3 p{v.position[0], v.position[1], v.position[2]};
            double nearest = 1e8, u = 0;
            for (int k = 1; k < tailJoints; ++k) {
                const auto a = rig.rest[rig.tail[k - 1]].at, line = rig.rest[rig.tail[k]].at - a;
                const double t = std::clamp(dot(p - a, line) / std::max(1.e-7, dot(line, line)), 0., 1.);
                const auto delta = p - (a + line * t);
                const double r = dot(delta, delta);
                if (r < nearest) {
                    nearest = r;
                    u = k - 1 + t;
                }
            }
            u = std::max(0., u - .5);
            const int left = int(u);
            return assign(rig.tail[left], rig.tail[left + 1], u - left);
        }
        return false;
    }
};
} // namespace shadow::fitting

int sc_model_fit(const SCModel *guide, SCVertex *points, int32_t count, const uint32_t *indices,
                 int32_t indexCount, int32_t mode, int32_t turns, double scale) {
    using namespace shadow::fitting;
    if (!guide || guide->mesh.boneCount != 48 || !points || count < 3 || count > 160000 || !indices ||
        indexCount < 3 || indexCount > 720000 || indexCount % 3 || mode < SCBindAuto ||
        mode > SCBindSolid || turns < 0 || turns > 3 || !(scale >= .65 && scale <= 1.25))
        return 0;
    for (int i = 0; i < indexCount; ++i)
        if (indices[i] >= uint32_t(count))
            return 0;
    for (int link : guide->rig.tail)
        if (link < 0 || link >= 48)
            return 0;
    Point low{1e9f, 1e9f, 1e9f}, high{-1e9f, -1e9f, -1e9f};
    bool missing = false;
    for (int i = 0; i < count; ++i) {
        SCVertex &v = points[i];
        int sum = 0;
        for (int j = 0; j < 4; ++j) {
            sum += v.weights[j];
            if (v.bones[j] >= 43)
                return 0;
        }
        if (sum != 0 && sum != 255)
            return 0;
        missing |= !sum;
        for (int j = 0; j < turns; ++j) {
            std::swap(v.position[0], v.position[1]);
            v.position[0] *= -1;
            std::swap(v.normal[0], v.normal[1]);
            v.normal[0] *= -1;
        }
        for (int k = 0; k < 3; ++k) {
            if (!(std::abs(v.position[k]) < 1e8f && std::abs(v.normal[k]) < 1.01f))
                return 0;
            low[k] = std::min(low[k], v.position[k]);
            high[k] = std::max(high[k], v.position[k]);
        }
    }
    if (mode == SCBindNamed && missing)
        return 0;
    if (mode != SCBindNamed) {
        const double height = high[2] - low[2], span = std::hypot(high[0] - low[0], high[1] - low[1]);
        if (std::max(height, span) < 1e-7)
            return 0;
        const double mult = std::min({scale * 2.23 / std::max(1e-7, height),
                                      2.57 / std::max(1e-7, height), 3.68 / std::max(1e-7, span)});
        // The outline can be asymmetric around a tail. Find the centre of
        // the supporting feet independently of the highest and widest points.
        Point footLow = high, footHigh = low;
        for (int i = 0; i < count; ++i) {
            auto v = points[i].position;
            if (v[2] > low[2] + .111 * height)
                continue;
            for (int k = 0; k < 2; ++k) {
                footLow[k] = std::min(footLow[k], v[k]);
                footHigh[k] = std::max(footHigh[k], v[k]);
            }
        }
        for (int k = 0; k < 2; ++k) {
            const double centre = (double(high[k]) + low[k]) * .5;
            const double offset = ((double(footLow[k]) + footHigh[k]) * .5 - centre) * mult;
            const double shift = std::clamp(offset, -.16, .16);
            for (int i = 0; i < count; ++i)
                points[i].position[k] = float((points[i].position[k] - centre) * mult - shift);
        }
        for (int i = 0; i < count; ++i)
            points[i].position[2] = float((points[i].position[2] - low[2]) * mult + .023);
    }
    if (mode == SCBindSolid) {
        for (int i = 0; i < count; ++i) {
            auto &v = points[i];
            v.bones[0] = uint8_t(guide->rig.chest);
            v.weights[0] = 255;
            for (int j = 1; j < 4; ++j)
                v.bones[j] = v.weights[j] = 0;
        }
    } else if (missing) {
        const Guide surface(guide->mesh);
        if (surface.cloud.empty())
            return 0;
        Field field(surface);
        Pieces groups(points, count, indices, indexCount);
        for (int i = 0; i < count; ++i) {
            auto &v = points[i];
            if (!(v.weights[0] || v.weights[1] || v.weights[2] || v.weights[3]) &&
                !groups.attach(v, i, guide->rig))
                field.bind(v);
        }
    } else if (mode == SCBindNamed) {
        for (int i = 0; i < count; ++i) {
            const auto p = points[i].position;
            if (p[2] < -.125 || p[2] > 2.98 || std::hypot(p[0], p[1]) > 2.34)
                return 0;
        }
    }
    return 1;
}
