// Link with ShadowCore and pass the three .cat files. A vertical ray through
// each extremity tests the actual posed mesh at the attachment, including
// side-on and upside-down views. Record separate floor data per action.
#include "ShadowCore.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
#include <map>
#include <numeric>
#include <vector>

struct Point {
    float x = 0, y = 0, z = 0;
};
struct Triangle {
    int a, b, c;
};
struct Span {
    int start = 0, end = 0;
    std::vector<Triangle> faces;
};
struct Volume {
    static constexpr int N = 32;
    std::vector<int> cells[N * N];
    float x0, y0, sx, sy;
    std::vector<Point> &p;
    const Span &part;
    Volume(std::vector<Point> &points, const Span &piece) : p(points), part(piece) {}
    void fill() {
        for (auto &cell : cells)
            cell.clear();
        float x1 = -1000, y1 = -1000;
        x0 = y0 = 1000;
        for (int i = part.start; i < part.end; i++) {
            x0 = std::min(x0, p[i].x);
            y0 = std::min(y0, p[i].y);
            x1 = std::max(x1, p[i].x);
            y1 = std::max(y1, p[i].y);
        }
        sx = (N - .001f) / std::max(.0001f, x1 - x0);
        sy = (N - .001f) / std::max(.0001f, y1 - y0);
        int j = 0;
        for (auto [a, b, c] : part.faces) {
            int ix = (std::min({p[a].x, p[b].x, p[c].x}) - x0) * sx;
            int iy = (std::min({p[a].y, p[b].y, p[c].y}) - y0) * sy;
            int ex = (std::max({p[a].x, p[b].x, p[c].x}) - x0) * sx;
            int ey = (std::max({p[a].y, p[b].y, p[c].y}) - y0) * sy;
            for (int x = ix; x <= ex; x++)
                for (int y = iy; y <= ey; y++)
                    cells[y * N + x].push_back(j);
            ++j;
        }
    }
    bool inside(Point q) const {
        if (q.x < x0 || q.y < y0)
            return false;
        int x = int((q.x - x0) * sx), y = int((q.y - y0) * sy);
        if (x >= N || y >= N)
            return false;
        int n = 0;
        for (int j : cells[y * N + x]) {
            auto [i, k, l] = part.faces[j];
            auto a = p[i], b = p[k], c = p[l];
            double s = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
            if (std::abs(s) < 1.e-12)
                continue;
            double u = ((q.x - a.x) * (c.y - a.y) - (q.y - a.y) * (c.x - a.x)) / s;
            double v = ((b.x - a.x) * (q.y - a.y) - (b.y - a.y) * (q.x - a.x)) / s;
            if (u >= 0 && v >= 0 && u + v <= 1 && a.z + (b.z - a.z) * u + (c.z - a.z) * v > q.z)
                n++;
        }
        return n % 2;
    }
    bool touches(const Span &other) const {
        for (int i = other.start; i < other.end; i++)
            if (inside(p[i]))
                return true;
        return false;
    }
};

int main(int argc, char **argv) {
    if (argc < 2)
        return 2;
    int failures = 0;
    long total = 0;
    for (int k = 1; k < argc; k++) {
        SCModel *m = sc_model_open(argv[k]);
        assert(m);
        auto mesh = sc_model_mesh(m);
        std::vector<Point> v(mesh.vertexCount);
        std::vector<int> labels(v.size());
        std::iota(labels.begin(), labels.end(), 0);
        auto root = [&](int i) {
            while (labels[i] != i) {
                labels[i] = labels[labels[i]];
                i = labels[i];
            }
            return i;
        };
        std::vector<Triangle> tris;
        for (int j = 0; j < 4; j++) {
            auto range = mesh.parts[j];
            for (unsigned i = range.first; i < range.first + range.count; i += 3) {
                int a = mesh.indices[i], b = mesh.indices[i + 1], c = mesh.indices[i + 2];
                tris.push_back({a, b, c});
                for (int id : {b, c}) {
                    int q = root(id), r = root(a);
                    labels[std::max(q, r)] = std::min(q, r);
                }
            }
        }
        std::vector<Span> parts;
        for (int i = 0; i < mesh.vertexCount; i++) {
            if (i == root(i)) {
                parts.push_back({i, i + 1, {}});
            } else {
                assert(parts.back().start == root(i));
                parts.back().end = i + 1;
            }
        }
        std::vector<int> ids(mesh.vertexCount, 0);
        for (unsigned j = 0; j < parts.size(); j++)
            ids[parts[j].start] = int(j);
        for (auto tri : tris)
            parts[ids[root(tri.a)]].faces.push_back(tri);
        int head = ids[root(mesh.indices[mesh.parts[2].first])];
        int tail = ids[root(mesh.indices[mesh.parts[1].first])];

        // Place each closed shell in its immediate parent, following
        // the production mesh order in pond.py. A torso keeps the head,
        // tail, limbs and turtle vault. Each foot retains its own digits.
        std::map<int, std::vector<int>> attached;
        attached[0] = {head, tail};
        const auto family = sc_model_species(m);
        bool turtle = family == SCSpeciesGuineaPig, lotus = family == SCSpeciesOtter;
        if (turtle) {
            attached[0].push_back(1);
            for (int i = 2; i <= 14; ++i)
                attached[1].push_back(i);
        }
        int next = turtle ? 15 : 1;
        for (int i = 0; i < 4; i++) {
            int limb = next++, toes = turtle || (lotus && i % 2 == 0) ? 4 : 5;
            attached[0].push_back(limb);
            for (int j = 0; j < toes; ++j)
                attached[limb].push_back(next++);
        }
        assert(next == tail && tail + 1 == head);
        next = head + 1;
        if (lotus) {
            for (int i = 0; i < 6; i++) {
                int stalk = next++;
                attached[head].push_back(stalk);
                for (int j = 0; j < 12; j++)
                    attached[stalk].push_back(next++);
            }
        }
        assert(next == ids[root(mesh.indices[mesh.parts[3].first])]);
        std::printf("%s %d attachment pairs per pose\n", argv[k], next - 1);
        for (int c = 0; c < SCClipCount; c++) {
            float low = 1.e8;
            int joint = -1, phase = -1, part = -1;
            std::vector<int> gaps(next, 0);
            constexpr int samples = 16;
            for (int t = 0; t <= samples; ++t) {
                SCPortrait p{};
                sc_model_portrait(m, c, double(t) / samples, -.5, 100, &p);
                for (int i = 0; i < mesh.vertexCount; i++) {
                    const auto &b = mesh.vertices[i];
                    float q[3] = {};
                    for (int j = 0; j < 4; j++)
                        if (b.weights[j]) {
                            auto a = p.skin[b.bones[j]];
                            for (int r = 0; r < 3; r++, a += 4)
                                q[r] += b.weights[j] *
                                        (a[0] * b.position[0] + a[1] * b.position[1] + a[2] * b.position[2] +
                                         a[3]) /
                                        255.f;
                        }
                    assert(std::isfinite(q[0]) && std::isfinite(q[1]) && std::isfinite(q[2]));
                    v[i] = {q[0], q[1], q[2]};
                    if (q[2] < low) {
                        low = q[2];
                        joint = b.bones[0];
                        phase = t;
                        part = ids[root(i)];
                        if (part >= next)
                            part = -1;
                    }
                }
                for (auto &[parent, children] : attached) {
                    Volume holder(v, parts[parent]);
                    holder.fill();
                    for (int j : children) {
                        total++;
                        auto &piece = parts[j];
                        if (holder.touches(piece))
                            continue;
                        Volume other(v, piece);
                        other.fill();
                        if (!other.touches(parts[parent]))
                            gaps[j]++;
                    }
                }
            }
            std::printf("%-11s %02d low %.4f at %d/%d part %d bone %d", sc_clip(c).key, c, low, phase,
                        samples, part, joint);
            for (int j = 0; j < next; j++)
                if (gaps[j]) {
                    std::printf(" GAP%d=%d", j, gaps[j]);
                    failures++;
                }
            std::puts("");
            fflush(stdout);
        }
        sc_model_close(m);
    }
    std::printf("%ld attachment tests, %d broken pairs across all frames.\n", total, failures);
    return failures ? 1 : 0;
}
