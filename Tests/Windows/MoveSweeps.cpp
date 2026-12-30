// Test the actual practice trajectories, not a second motion simulator.
// For ordinary meshes test all influenced vertex boxes; if a box crosses
// the camera margin, measure the skinned geometry instead.
#include "MovePad.hpp"
#include <stdexcept>
#include <cstdio>

using namespace win;
namespace {
struct Cuboid {
    double lo[3]{1e5, 1e5, 1e5}, hi[3]{-1e5, -1e5, -1e5};
    void add(const SCVertex &v) {
        for (int j = 0; j < 3; j++) {
            lo[j] = std::min(lo[j], double(v.position[j]));
            hi[j] = std::max(hi[j], double(v.position[j]));
        }
    }
};
struct Stats {
    int bad = 0;
    double worst = 1e5;
    wstring who;
    int style = -1, tick = -1, port = -1;
    void add(double score, const wstring &name, int i, int frame, int pane) {
        if (!std::isfinite(score))
            throw std::runtime_error("nonfinite projection");
        if (score < 0)
            ++bad;
        if (score >= worst)
            return;
        worst = score;
        who = name;
        style = i;
        tick = frame;
        port = pane;
    }
    void report(const char *name) {
        std::printf("%s: %d outside, %.3f px minimum, %s style %d frame %d pane %d\n", name, bad, worst,
                    narrow(who).c_str(), style, tick, port);
    }
};
struct FrameProjection {
    double x[SCBoneLimit][4], y[SCBoneLimit][4];
    int count;
    FrameProjection(const SCPortrait &p, SCPoint at) : count(p.boneCount) {
        if (count <= 0 || count > SCBoneLimit)
            throw std::runtime_error("bone count");
        const double c = std::cos(p.yaw), s = std::sin(p.yaw), ce = std::cos(p.elevation),
                     se = std::sin(p.elevation);
        for (int k = 0; k < count; k++) {
            const float *m = p.skin[k];
            for (int j = 0; j < 4; j++) {
                x[k][j] = (c * m[j] - s * m[j + 4]) * p.span;
                y[k][j] = -((s * m[j] + c * m[j + 4]) * se + ce * m[j + 8]) * p.span;
            }
            x[k][3] += at.x;
            y[k][3] += at.y;
        }
    }
    double lower(const std::array<Cuboid, SCBoneLimit> &boxes, double w, double h) const {
        double gap = 1e5;
        for (int k = 0; k < count; k++) {
            const auto &b = boxes[k];
            if (b.lo[0] > b.hi[0])
                continue;
            double l = x[k][3], r = w - l, t = y[k][3], d = h - t;
            for (int j = 0; j < 3; j++) {
                const double a = x[k][j], v = y[k][j];
                l += a * (a > 0 ? b.lo[j] : b.hi[j]);
                r -= a * (a > 0 ? b.hi[j] : b.lo[j]);
                t += v * (v > 0 ? b.lo[j] : b.hi[j]);
                d -= v * (v > 0 ? b.hi[j] : b.lo[j]);
            }
            gap = std::min({gap, l, r, t, d});
        }
        return gap;
    }
    double exact(const SCVertex *v, int n, double w, double h) const {
        double gap = 1e5;
        for (int i = 0; i < n; ++i) {
            double a = 0, b = 0;
            for (int j = 0; j < 4; j++) {
                if (!v[i].weights[j])
                    continue;
                int k = v[i].bones[j];
                auto *p = v[i].position;
                const auto proj = [p](const double *m) {
                    return m[0] * p[0] + m[1] * p[1] + m[2] * p[2] + m[3];
                };
                a += v[i].weights[j] * proj(x[k]);
                b += v[i].weights[j] * proj(y[k]);
            }
            a /= 255;
            b /= 255;
            gap = std::min({gap, a, w - a, b, h - b});
        }
        return gap;
    }
};
constexpr double sizes[][2] = {{342, 267}, {706, 262}, {904, 444}};
Stats body, tile, stars, grips[MovePad::roll + 1];
int poses = 0, precise = 0, pets = 0;
void sweep(const CatRef &pet) {
    auto mesh = sc_model_mesh(pet->model);
    std::array<Cuboid, SCBoneLimit> ranges{};
    for (int i = 0; i < mesh.vertexCount; i++) {
        const auto &v = mesh.vertices[i];
        for (int j = 0; j < 4; j++) {
            if (!v.weights[j])
                continue;
            if (v.bones[j] >= SCBoneLimit)
                throw std::runtime_error("bad weight");
            ranges[v.bones[j]].add(v);
        }
    }
    for (int port = 0; port < int(std::size(sizes)); ++port) {
        const auto [w, h] = sizes[port];
        for (int i = 0; i <= MovePad::roll; i++) {
            MovePad pad;
            pad.replay(i);
            bool active = false;
            const int frames = i == MovePad::roll ? 430 : 210;
            for (int frame = 0; frame < frames; ++frame) {
                pad.advance(pet, 1. + frame / 60., w, h, 1., {});
                active |= pad.playing == i;
                ++poses;
                auto &p = pad.pose;
                auto at = pad.frame.anchor;
                FrameProjection view(p, at);
                const double side = p.span * 4.76;
                const double outline = 1. + side * 4.2 / 384;
                double gap = view.lower(ranges, w, h) - outline;
                if (gap < 3.) {
                    gap = view.exact(mesh.vertices, mesh.vertexCount, w, h) - outline;
                    ++precise;
                }
                body.add(gap, pet->name, i, frame, port);
                grips[i].add(gap, pet->name, i, frame, port);
                // The desktop layer is smaller than the renderer's internal
                // surface. Inspect its limit separately on every turn.
                FrameProjection desktop(p, {.64 * side, .88 * side});
                double free = desktop.lower(ranges, 1.28 * side, 1.30 * side) - outline;
                if (free < 0.) {
                    free = desktop.exact(mesh.vertices, mesh.vertexCount, 1.28 * side, 1.30 * side) - outline;
                    ++precise;
                }
                tile.add(free, pet->name, i, frame, port);
                for (int j = 0; j < p.markCount; ++j) {
                    const auto &m = p.marks[j];
                    if (m.alpha < .03)
                        continue;
                    const double x = at.x + m.at.x, y = at.y + m.at.y;
                    const double radius =
                        m.size * .5 * (std::abs(std::sin(m.angle)) + std::abs(std::cos(m.angle)));
                    stars.add(std::min({x, w - x, y, h - y}) - radius, pet->name, i, frame, port);
                }
            }
            if (!active)
                throw std::runtime_error("replay never active");
        }
    }
    ++pets;
}
} // namespace
int main() {
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        if (FAILED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)))
            return 2;
        for (const auto &f : CatFile::all()) {
            auto pet = f.open();
            if (!pet)
                throw std::runtime_error("missing actor");
            sweep(pet);
            if (pets % 25 == 0)
                std::printf("%d bodies, %d poses\n", pets, poses);
        }
        CoUninitialize();
        body.report("Stock body");
        tile.report("Desktop tile");
        stars.report("Visible mark");
        for (auto &v : grips)
            v.report("Rehearsal");
        std::printf("Projected %d profiles, %d frames, %d full mesh fallbacks\n", pets, poses, precise);
        if (body.bad || stars.bad || tile.bad || pets != 118)
            return 1;
        std::puts("PASS margin includes outline and rounding for every pose");
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL pet %d: %s\n", pets, e.what());
        return 1;
    }
}
