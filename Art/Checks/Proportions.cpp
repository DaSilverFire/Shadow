// Standalone geometry regression. Link the shared core and pass Assets/Cats/*.cat.
#include "Model.hpp"
#include <algorithm>
#include <array>
#include <cassert>
#include <cstdio>
#include <cstring>

namespace {
using namespace shadow;
using Buffer = std::vector<SCVertex>;
int subjects = 0, variations = 0, pads = 0, lighting = 0;
double minimumGrowth = 1e9, maximumNarrowing = 0, maxWidth = 0;
double minArea = 1e9;
long long trianglesChecked = 0;
V3 read(const float *a) { return {a[0], a[1], a[2]}; }
double displacement(const SCVertex &a, const SCVertex &b) { return length(read(a.position) - read(b.position)); }
struct Form {
    double trunk = 0, chest = 0, waist = 0, hips = 0, legs = 0, paws = 0, tail = 0;
};
Form collect(const Buffer &source, const Buffer &target, SCBodyShape shape, const std::vector<int> &where) {
    Form form;
    for (size_t k = 0; k < source.size(); ++k) {
        const SCVertex &a = source[k], &b = target[k];
        assert(!std::memcmp(a.uv, b.uv, sizeof(a.uv)));
        assert(!std::memcmp(a.bones, b.bones, sizeof(a.bones)));
        assert(!std::memcmp(a.weights, b.weights, sizeof(a.weights)));
        const double change = displacement(a, b);
        assert(std::isfinite(change) && change < .5);
        if (change > 0) {
            const double n = length(read(b.normal));
            assert(std::abs(n - 1) < .0001);
        }
        const auto [x, y, z] = read(a.position);
        const double width = std::abs(b.position[0]);
        if (where[k] == 1) {
            form.tail = std::max(form.tail, change);
            if (!shape.tail) assert(change == 0);
            continue;
        }
        if (where[k] != 0 && where[k] != -2) {
            assert(!std::memcmp(&a, &b, sizeof(a)));
            continue;
        }
        if (where[k] == -2 || z < .168) {
            assert(a.position[1] == b.position[1] && a.position[2] == b.position[2]);
            if (!shape.paws) assert(change == 0);
            const double c = y < 0 ? .307 : .311;
            if (std::abs(x) > .168)
                assert(std::abs(width - (c + (std::abs(x) - c) * (1. + shape.paws * .00255))) < .00002);
            if (where[k] == -2) ++pads;
        }
        if (where[k] != 0) continue;
        assert(width <= 1.17 && b.position[2] >= 0 && b.position[2] < 2.17);
        if (z > .58 && z < .99) {
            form.trunk = std::max(form.trunk, width);
            if (y < -.30) form.chest = std::max(form.chest, width);
            if (y > .31) form.hips = std::max(form.hips, width);
            if (std::abs(y) < .12) form.waist = std::max(form.waist, width);
        }
        if (z > .34 && z < .47) form.legs = std::max(form.legs, width);
        if (z < .16) form.paws = std::max(form.paws, width);
    }
    return form;
}
void triangles(const SCModel &pet, const Buffer &source, const Buffer &target, int n) {
    auto &m = pet.mesh;
    auto &p = m.parts[n];
    for (uint32_t j = 0; j < p.count; j += 3) {
        const auto index = m.indices + p.first + j;
        const auto norm = [&](const Buffer &s) {
            const auto a = read(s[index[0]].position);
            return cross(read(s[index[1]].position) - a, read(s[index[2]].position) - a);
        };
        const V3 old = norm(source), cur = norm(target);
        const double area = length(old);
        if (area < 1.e-8) continue;
        const double ratio = length(cur) / area;
        minArea = std::min(minArea, ratio);
        assert(dot(old, cur) > 0 && ratio > .1);
        ++trianglesChecked;
    }
}
// Approximate the two transformed surface tangents directly. This catches
// lighting errors that survive normal-length checks, particularly on legs.
void checkNormals(const SCModel &pet, const Buffer &mesh, const std::vector<int> &where) {
    auto probe = mesh;
    std::vector<std::array<size_t, 5>> slots;
    for (int part : {0, 1}) {
        std::vector<size_t> group;
        for (size_t i = 0; i < where.size(); ++i)
            if (where[i] == part) group.push_back(i);
        assert(group.size() >= 100);
        for (size_t j = 0; j < 20; ++j) {
            const auto v = mesh[group[(j * 2 + 1) * group.size() / 40]];
            const auto n = read(v.normal);
            auto a = cross(n, std::abs(n.z) < .75 ? V3{0, 0, 1} : V3{1, 0, 0});
            a = a * (1. / length(a));
            const auto b = cross(n, a);
            const std::array<V3, 5> steps = {V3{}, a, a * (-1.), b, b * (-1.)};
            auto &ids = slots.emplace_back();
            for (size_t i = 0; i < steps.size(); ++i) {
                ids[i] = group[5 * j + i];
                auto &q = probe[ids[i]];
                q = v;
                const auto d = steps[i] * .0008;
                q.position[0] += float(d.x);
                q.position[1] += float(d.y);
                q.position[2] += float(d.z);
            }
        }
    }
    assert(sc_shape_body(&pet, {72, -62, 91, -81, 71, -32, 93}, probe.data(), pet.mesh.vertexCount));
    for (auto ids : slots) {
        const auto at = [&](int j) { return read(probe[ids[j]].position); };
        const auto normal = cross(at(1) - at(2), at(3) - at(4));
        const auto actual = read(probe[ids[0]].normal);
        assert(length(normal) > 0 && dot(normal, actual) / length(normal) > .99995);
        ++lighting;
    }
}
void exercise(const SCModel &pet, const Buffer &mesh) {
    auto &m = pet.mesh;
    std::vector<int> where(mesh.size(), -1);
    for (int i = 0; i < m.partCount; ++i) {
        const auto &part = m.parts[i];
        const auto &mat = m.paints[part.paint];
        const int code = mat.kind == SCPaintByMap && mat.picture == 2 ? -2 : i;
        for (uint32_t n = 0; n < part.count; ++n)
            where[m.indices[part.first + n]] = code;
    }
    checkNormals(pet, mesh, where);
    auto tmp = mesh;
    assert(!sc_shape_body(nullptr, {}, tmp.data(), m.vertexCount));
    assert(!sc_shape_body(&pet, {}, nullptr, m.vertexCount));
    assert(!sc_shape_body(&pet, {}, tmp.data(), m.vertexCount - 1));
    assert(!sc_shape_body(&pet, {100, 0, 0, 0, 0, 0, 0}, const_cast<SCVertex *>(m.vertices), m.vertexCount));
    assert(!sc_shape_body(&pet, {0, 0, 101, 0, 0, 0, 0}, tmp.data(), m.vertexCount));
    assert(!sc_shape_body(&pet, {0, 0, 0, 0, -101, 0, 0}, tmp.data(), m.vertexCount));
    assert(sc_shape_body(&pet, {}, tmp.data(), m.vertexCount));
    assert(!std::memcmp(mesh.data(), tmp.data(), mesh.size() * sizeof(SCVertex)));
    auto run = [&](SCBodyShape s, bool stress = false) {
        tmp = mesh;
        assert(sc_shape_body(&pet, s, tmp.data(), m.vertexCount));
        if (stress) {
            triangles(pet, mesh, tmp, 0);
            triangles(pet, mesh, tmp, 1);
        }
        ++variations;
        return collect(mesh, tmp, s, where);
    };
    ++subjects;
    const auto base = run({}), slim = run({-100, 0, 0, 0, 0, 0, 0}), full = run({100, 0, 0, 0, 0, 0, 0});
    minimumGrowth = std::min(minimumGrowth, full.trunk / base.trunk);
    maximumNarrowing = std::max(maximumNarrowing, slim.trunk / base.trunk);
    assert(full.trunk > 1.20 * base.trunk && slim.trunk < .85 * base.trunk);
    assert(slim.paws == full.paws && slim.tail == 0 && full.tail == 0);
    assert(run({0, 100, 0, 0, 0, 0, 0}).chest > base.chest);
    assert(run({0, 0, 100, 0, 0, 0, 0}).waist > base.waist);
    assert(run({0, 0, 0, 100, 0, 0, 0}).hips > base.hips);
    assert(run({0, 0, 0, 0, 100, 0, 0}).legs > base.legs);
    assert(run({0, 0, 0, 0, 0, 100, 0}).paws > base.paws);
    assert(run({0, 0, 0, 0, 0, 0, 100}).tail > .001);
    // Include the two opposing chest / waist cuts as well as the
    // all-maximum and all-minimum combinations. Preserve each triangle's
    // winding, including the small ones on the tip of the tail.
    for (int t : {-100, 100}) {
        auto a = run({t, t, t, t, t, t, t}, true);
        maxWidth = std::max(maxWidth, a.trunk);
        run({t, -t, t, -t, t, -t, -t}, true);
        run({-t, t, -t, -t, -t, t, t}, true);
    }
}
} // namespace
int main(int argc, char **argv) {
    assert(argc > 1);
    for (int n = 1; n < argc; ++n) {
        auto m = SCModel::open(argv[n]);
        assert(m);
        auto &b = m->mesh;
        auto buf = Buffer(b.vertices, b.vertices + b.vertexCount);
        exercise(*m, buf);
        for (int look = 1; look <= sc_look_count(); ++look) {
            if (std::strcmp(sc_look_info(look).base, m->name)) continue;
            assert(sc_model_look(m.get(), look, -1, buf.data(), b.vertexCount));
            exercise(*m, buf);
        }
    }
    assert(pads > 0 && trianglesChecked > 0);
    std::printf("%d models, %d fitted bodies, %d shape checks and %d toe-bean vertices.\n", argc - 1, subjects,
                variations, pads);
    std::printf("Width at most %.3fx for slim, at least %.3fx for chunky, widest %.3f per side.\n",
                maximumNarrowing, minimumGrowth, maxWidth);
    std::printf("%d differential lighting checks passed.\n", lighting);
    std::printf("%lld triangles preserved winding, smallest relative area %.3f.\n", trianglesChecked, minArea);
}
