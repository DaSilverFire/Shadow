#include "Finish.hpp"

namespace win {
bool Finish::coversMount(int mount) const {
    const auto s = wearing();
    switch (mount) {
    case SCWearHat: return hat != Hat::none || s[SCSetHead] || s[SCSetDetail];
    case SCWearGlasses:
        return glasses != Eyewear::none || s[SCSetHead] == SCFlourishToast || s[SCSetHead] == SCFlourishDiver;
    case SCWearCollar: return wear != Wear::none || s[SCSetNeck];
    case SCWearBackpack: return back != Back::none || s[SCSetBack];
    default: return true;
    }
}
void Finish::uncoverMount(int mount) {
    const auto s = wearing();
    const auto remove = [&](int slot) { if (s[slot]) equip(slot, nullptr); };
    switch (mount) {
    case SCWearHat:
        hat = Hat::none;
        remove(SCSetHead);
        remove(SCSetDetail);
        break;
    case SCWearGlasses:
        glasses = Eyewear::none;
        if (s[SCSetHead] == SCFlourishToast || s[SCSetHead] == SCFlourishDiver)
            remove(SCSetHead);
        break;
    case SCWearCollar:
        wear = Wear::none;
        remove(SCSetNeck);
        break;
    case SCWearBackpack:
        back = Back::none;
        remove(SCSetBack);
        break;
    }
}
const vector<PetDesign> &PetDesign::all() {
    static const auto catalogue = [] {
        vector<PetDesign> v;
        for (int i = 1; i <= sc_look_count(); i++) {
            const auto info = sc_look_info(i);
            if (info.key && info.title && info.base)
                v.push_back({i, wide(info.key), wide(info.title), wide(info.base), info});
        }
        return v;
    }();
    return catalogue;
}
const PetDesign *PetDesign::find(const wstring &key) {
    if (!key.empty())
        for (const auto &d : all())
            if (d.key == key)
                return &d;
    return nullptr;
}
void Finish::selectLook(const PetDesign *next) {
    if (const auto *old = PetDesign::find(lookKey)) {
        if (coat == old->info.coat)
            coat.reset();
        if (old->info.iris != old->info.otherIris && otherEye == old->info.otherIris)
            otherEye.reset();
    }
    lookKey = next ? next->key : wstring{};
    if (next && next->info.iris != next->info.otherIris && !eyes && !otherEye)
        otherEye = next->info.otherIris;
}
Trim::Point Trim::Mount::point(Point p) const {
    const float c = std::cos(tilt), s = std::sin(tilt), u = std::cos(pitch), v = std::sin(pitch), h = c * p.z - s * p.x;
    return at + scale * Point(c * p.x + s * p.z, u * p.y - v * h, u * h + v * p.y);
}
float Trim::raised(float v, float power) { return power == 1 ? v : v < 0 ? -std::pow(-v, power) : std::pow(v, power); }
void Trim::oval(const Mount &m, Ink ink, Point p, Point radius, Turned t) {
    const float c = std::cos(t.tilt), s = std::sin(t.tilt), a = std::cos(t.yaw), b = std::sin(t.yaw);
    loft(m.bone, t.steps, std::max(8, t.steps / 2), ink, [&](float u, float v, float w) {
        const float x = raised(u, t.box) * radius.x, y = raised(v, t.box) * radius.y, z = raised(w, t.box) * radius.z, dx = c * x + s * z;
        return m.point(p + Point(dx * a - y * b, y * a + dx * b, z * c - x * s));
    });
}
void Trim::bead(const Mount &m, Ink ink, Point p, float r, int steps) { oval(m, ink, p, Point(r), {.steps = steps}); }
void Trim::rod(const Mount &m, Ink ink, Point from, Point to, float radius) {
    const float length = (to - from).length();
    if (length <= .0001f)
        return;
    const Point axis = (to - from) * (1 / length), a = (std::abs(axis.z) < .9f ? Point(0, 0, 1) : Point(0, 1, 0)).cross(axis).normal(), b = axis.cross(a);
    const Point half = (from + to) * .5f;
    loft(m.bone, 12, 12, ink, [&](float x, float y, float z) {
        const float along = raised(z, .38f) * (length * .5f + radius * .53f), r = radius * std::pow(std::max(.001f, 1 - z * z), -.30f);
        return m.point(half + axis * along + (a * x + b * y) * r);
    });
}
void Trim::loop(const Mount &m, Ink ink, float radius, int steps, bool flat, const std::function<Point(float)> &line) {
    constexpr int sides = 8;
    const uint32_t from = uint32_t(vertices.size());
    const Point axis = flat ? Point(0, 0, 1) : Point(0, -1, 0);
    vector<Point> track;
    for (int i = 0; i < steps; i++)
        track.push_back(line(2 * float(pi) * float(i) / float(steps)));
    for (int i = 0; i < steps; i++) {
        const Point t = (track[size_t((i + 1) % steps)] - track[size_t((i + steps - 1) % steps)]).normal(), r = t.cross(axis).normal(), h = r.cross(t);
        for (int j = 0; j < sides; j++) {
            const float a = 2 * float(pi) * float(j) / float(sides);
            const Point d = r * std::cos(a) + h * std::sin(a), p = m.point(track[size_t(i)] + radius * d), n = (m.point(d) - m.at) * (1 / m.scale);
            vertices.push_back({{p.x, p.y, p.z}, {n.x, n.y, n.z}, {float(ink), 0}, {m.bone, 0, 0, 0}, {255, 0, 0, 0}});
            const uint32_t k = uint32_t((j + 1) % sides), l = uint32_t(j), f = from + uint32_t(i * sides), b = from + uint32_t((i + 1) % steps * sides);
            indices.insert(indices.end(), {f + l, b + l, f + k, b + l, b + k, f + k});
        }
    }
}
void Trim::pin(const Mount &m, Ink ink, Point middle, float r, bool heart) {
    loft(m.bone, 40, 10, ink, [&](float x, float y, float z) {
        const float a = std::atan2(y, x) - float(pi) / 2;
        if (heart) {
            const float f = std::sqrt(x * x + y * y), v = (13 * std::cos(a) - 5 * std::cos(2 * a) - 2 * std::cos(3 * a) - std::cos(4 * a)) / 16, u = -std::sin(a);
            return m.point(middle + r * Point(f * u * (.1f + .9f * u * u), -.32f * z, f * (v + .12f)));
        }
        const float f = .84f + .22f * std::cos(5 * a);
        return m.point(middle + r * Point(x * f, -.30f * z, y * f));
    });
}
/// Closed rings from one pole to the other, and which way every point of them looks.
void Trim::loft(uint8_t bone, int steps, int rings, Ink ink, const Shape &shape) {
    vector<Point> points;
    vector<uint32_t> faces, last;
    for (int j = 0; j <= rings; j++) {
        const float up = float(pi) * (float(j) / float(rings) - .5f);
        const bool pole = j == 0 || j == rings;
        const float r = pole ? 0 : std::cos(up);
        vector<uint32_t> ring;
        for (int i = 0; i < (pole ? 1 : steps); i++) {
            const float round = 2 * float(pi) * float(i) / float(steps);
            ring.push_back(uint32_t(points.size()));
            points.push_back(shape(std::cos(round) * r, std::sin(round) * r, std::sin(up)));
        }
        if (pole)
            ring.assign(size_t(steps), ring[0]);
        if (!last.empty())
            for (size_t k = 0; k < size_t(steps); k++) {
                const size_t next = (k + 1) % size_t(steps);
                if (j > 1)
                    faces.insert(faces.end(), {last[k], last[next], ring[k]});
                if (!pole)
                    faces.insert(faces.end(), {last[next], ring[next], ring[k]});
            }
        last = ring;
    }
    vector<Point> normals(points.size(), Point(0));
    for (size_t i = 0; i < faces.size(); i += 3) {
        const Point a = points[faces[i]], n = (points[faces[i + 1]] - a).cross(points[faces[i + 2]] - a);
        for (size_t k = 0; k < 3; k++)
            normals[faces[i + k]] = normals[faces[i + k]] + n;
    }
    const uint32_t from = uint32_t(vertices.size());
    for (size_t i = 0; i < points.size(); i++) {
        const Point p = points[i], n = normals[i].normal();
        vertices.push_back({{p.x, p.y, p.z}, {n.x, n.y, n.z}, {float(ink), 0}, {bone, 0, 0, 0}, {255, 0, 0, 0}});
    }
    for (const uint32_t i : faces)
        indices.push_back(from + i);
}
} // namespace win
