#pragma once
// A pose is a set of landmarks: hip, chest, head, four paws, the line of the tail.
// Everything he does is described and blended as landmarks, and only at the very end
// solved into bones. That keeps a planted paw planted while the rest of him moves.
//
// In rig space x is his left, y is behind him and z is up. One unit is about a third
// of his size setting. Art/Pipeline/pose.py is the same solver for Blender, and
// Tests/Core checks this one against it.
#include <algorithm>
#include <array>
#include <cmath>

namespace shadow {
struct V3 {
    double x = 0, y = 0, z = 0;
};
inline V3 operator+(V3 a, V3 b) {
    return {a.x + b.x, a.y + b.y, a.z + b.z};
}
inline V3 operator-(V3 a, V3 b) {
    return {a.x - b.x, a.y - b.y, a.z - b.z};
}
inline V3 operator*(V3 a, double s) {
    return {a.x * s, a.y * s, a.z * s};
}
inline double dot(V3 a, V3 b) {
    return a.x * b.x + a.y * b.y + a.z * b.z;
}
inline V3 cross(V3 a, V3 b) {
    return {a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x};
}
inline double length(V3 v) {
    return std::sqrt(dot(v, v));
}

struct Turn { // a unit quaternion
    double w = 1, x = 0, y = 0, z = 0;
};
inline Turn operator*(Turn a, Turn b) {
    return {a.w * b.w - a.x * b.x - a.y * b.y - a.z * b.z, a.w * b.x + a.x * b.w + a.y * b.z - a.z * b.y,
            a.w * b.y - a.x * b.z + a.y * b.w + a.z * b.x, a.w * b.z + a.x * b.y - a.y * b.x + a.z * b.w};
}
/// Degrees about x, then y, then z.
inline Turn turnBy(double x, double y, double z) {
    constexpr double half = 3.14159265358979323846 / 360;
    const Turn a{std::cos(x * half), std::sin(x * half), 0, 0}, b{std::cos(y * half), 0, std::sin(y * half), 0},
        c{std::cos(z * half), 0, 0, std::sin(z * half)};
    return c * b * a;
}
/// The shortest way from one direction to another.
inline Turn between(V3 a, V3 b) {
    const double la = length(a), lb = length(b);
    if (la < 1e-9 || lb < 1e-9)
        return {};
    a = a * (1 / la);
    b = b * (1 / lb);
    const double c = dot(a, b);
    if (c < -.9999999) {
        V3 side = std::abs(a.x) < .8 ? cross(a, {1, 0, 0}) : cross(a, {0, 1, 0});
        side = side * (1 / length(side));
        return {0, side.x, side.y, side.z};
    }
    const V3 axis = cross(a, b);
    const Turn q{1 + c, axis.x, axis.y, axis.z};
    const double n = 1 / std::sqrt(q.w * q.w + dot(axis, axis));
    return {q.w * n, q.x * n, q.y * n, q.z * n};
}

struct M3 { // columns
    V3 x{1, 0, 0}, y{0, 1, 0}, z{0, 0, 1};
};
inline V3 operator*(const M3 &m, V3 v) {
    return m.x * v.x + m.y * v.y + m.z * v.z;
}
inline M3 operator*(const M3 &a, const M3 &b) {
    return {a * b.x, a * b.y, a * b.z};
}
inline M3 matrix(Turn q) {
    const double x = q.x, y = q.y, z = q.z, w = q.w;
    return {{1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)},
            {2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)},
            {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)}};
}
inline M3 transposed(const M3 &m) {
    return {{m.x.x, m.y.x, m.z.x}, {m.x.y, m.y.y, m.z.y}, {m.x.z, m.y.z, m.z.z}};
}
struct Placement { // a turn and a stretch, then a move
    M3 axes;
    V3 at;
    V3 stretch{1, 1, 1};
};

struct Leg {
    V3 paw, toe, bend, hock, root;
};
enum { ForeLeft, ForeRight, HindLeft, HindRight };
constexpr int tailJoints = 12;

/// The order of these is also the order of the numbers in a model file.
struct Pose {
    V3 hip, chest, head, back, face; // the face is pitch, cant and yaw in degrees
    double bodyTwist = 0, haunchTwist = 0;
    V3 ears[2];
    double blink[2] = {0, 0};
    V3 gaze;
    double jaw = 0, squeeze = 0, spiral = 0;
    V3 tailRoot;
    V3 tail[tailJoints];
    Leg legs[4];
    V3 offset, pivot, turn;

    static constexpr int channels = 139;
    double *values() { return reinterpret_cast<double *>(this); }
    const double *values() const { return reinterpret_cast<const double *>(this); }

    // ---- Moving part of him. What hangs on it comes along, and paws stay down.
    void shiftChest(V3 by) {
        chest = chest + by;
        for (int i : {ForeLeft, ForeRight}) {
            legs[i].root = legs[i].root + by;
            legs[i].bend = legs[i].bend + by * .515;
        }
    }
    void shiftHip(V3 by) {
        hip = hip + by;
        for (int i : {HindLeft, HindRight}) {
            legs[i].root = legs[i].root + by;
            legs[i].bend = legs[i].bend + by * .546;
            legs[i].hock = legs[i].hock + by * .215;
        }
    }
    void shiftPaw(int i, V3 by) {
        auto &leg = legs[i];
        const bool fore = i < HindLeft;
        leg.paw = leg.paw + by;
        leg.bend = leg.bend + by * (fore ? .485 : .454);
        leg.hock = leg.hock + by * (fore ? 0. : .785);
    }
};
static_assert(sizeof(Pose) == Pose::channels * sizeof(double), "a pose is nothing but its numbers");

constexpr int boneLimit = 64;
/// The bones at rest, and where in the list the ones with a job are.
struct Skeleton {
    int count = 0;
    std::array<Placement, boneLimit> rest{};
    std::array<double, boneLimit> length{};
    int root = -1, pelvis = -1, spine = -1, chest = -1, neck = -1, head = -1, jaw = -1;
    int ear[2]{}, eye[2]{}, gaze[2]{}, swirl[2]{}, lid[2]{};
    int arm[2]{}, forearm[2]{}, hand[2]{}, thigh[2]{}, shin[2]{}, hock[2]{}, foot[2]{};
    int tail[tailJoints]{};
};
using Bones = std::array<Placement, boneLimit>;

namespace detail {
inline double held(double v, double lo, double hi) {
    return std::clamp(v, lo, hi);
}
inline double eased(double a, double b, double v) {
    v = held((v - a) / (b - a), 0, 1);
    return v * v * (3 - 2 * v);
}
} // namespace detail

/// Where every bone goes for this pose, in rig space.
inline void solve(const Skeleton &rig, const Pose &p, Bones &out) {
    using detail::eased;
    using detail::held;
    const M3 whole = matrix(turnBy(p.turn.x, p.turn.y, p.turn.z));
    const V3 moved = p.offset + p.pivot - whole * p.pivot;
    const auto place = [&](int bone, V3 at, const M3 &q, V3 stretch = {1, 1, 1}) {
        if (bone >= 0)
            out[bone] = {whole * (q * rig.rest[bone].axes), whole * at + moved, stretch};
    };
    const M3 still{};
    // A limb lies along the line between two landmarks and gives a little in width.
    const auto reach = [&](int bone, V3 a, V3 b, double fat = .23) {
        if (bone < 0)
            return;
        const V3 limb = b - a;
        const double grow = held(length(limb) / rig.length[bone], .32, 2.75);
        const double wide = held(std::pow(grow, -fat), .81, 1.20);
        place(bone, a, matrix(between(rig.rest[bone].axes.y, limb)), {wide, grow, wide});
    };
    const V3 chestAtRest = rig.rest[rig.chest].at, headAtRest = rig.rest[rig.head].at;

    place(rig.root, {}, still);
    const V3 middle = (p.hip + p.chest) * .5 + p.back;
    reach(rig.pelvis, p.hip, middle, .115);
    reach(rig.spine, middle, p.chest, .115);
    const double slope =
        std::atan2(p.chest.z - p.hip.z, p.hip.y - p.chest.y) * 180 / 3.14159265358979323846 - 3.07;
    const M3 chestTurn = matrix(turnBy(-slope * .51, p.bodyTwist, 0));
    place(rig.chest, p.chest, chestTurn);
    const V3 neck = p.chest + chestTurn * (rig.rest[rig.neck].at - chestAtRest);
    reach(rig.neck, neck, p.head, .075);

    // A nod or a squash of the head takes everything on the face with it.
    const M3 headTurn = matrix(turnBy(p.face.x, p.face.y, p.face.z));
    const double flat = std::abs(p.squeeze) > 1e-6 ? 1 - held(p.squeeze, -.09, .16) : 1;
    const double wider = 1 / std::sqrt(flat);
    const auto onHead = [&](int bone, V3 shift, const M3 &angle, V3 stretch) {
        if (bone < 0)
            return;
        V3 local = rig.rest[bone].at - headAtRest + shift;
        M3 axes = angle * rig.rest[bone].axes;
        if (flat != 1) {
            local = {local.x * wider, local.y * wider, local.z * flat};
            // Stretch along each of the bone's own axes. The shear that is left out
            // is far too small to see.
            for (auto [axis, amount] : {std::pair<V3 *, double *>{&axes.x, &stretch.x},
                                        {&axes.y, &stretch.y},
                                        {&axes.z, &stretch.z}}) {
                const V3 v{axis->x * wider, axis->y * wider, axis->z * flat};
                const double n = length(v);
                *amount *= n;
                *axis = v * (1 / n);
            }
            axes.z = cross(axes.x, axes.y);
            axes.z = axes.z * (1 / length(axes.z));
            axes.y = cross(axes.z, axes.x);
        }
        out[bone] = {whole * (headTurn * axes), whole * (p.head + headTurn * local) + moved, stretch};
    };
    onHead(rig.head, {}, still, {1, 1, 1});
    for (int side = 0; side < 2; side++) {
        const double s = side ? -1 : 1;
        onHead(rig.ear[side], {}, matrix(turnBy(p.ears[side].x, p.ears[side].y, p.ears[side].z)), {1, 1, 1});
        const double shut = held(p.blink[side], 0, 1);
        const double open = std::max(.07, 1 - .86 * shut), gone = eased(.66, .84, shut);
        // Meet the curved eyelid at the height of the last visible sliver
        // of iris. A gap here showed as two lines on the higher dog eyes.
        const V3 lens{0, -.021 * (1 - open * open) + .156 * gone, -.013 * shut + .012 * eased(.55, .73, shut)};
        const double dx = p.gaze.x * .018, dz = p.gaze.y * .018 * open;
        const double wide = 1 + .064 * p.gaze.z;
        onHead(rig.eye[side], lens, still, {1, open, 1});
        onHead(rig.gaze[side], lens + V3{dx, s * dx * .283 - dz * .025 - .004, dz}, still, {wide, open, 1});
        onHead(rig.swirl[side], {0, -.188 * p.spiral * (1 - gone), 0}, still, {1, 1, 1});
        const double meet = eased(.58, .709, shut) * (1 - eased(.731, .91, shut));
        onHead(rig.lid[side], {0, -.147 * eased(.55, .766, shut), -.030 * meet}, still, {1, 1, 1});
    }
    const double jaw = held(p.jaw, 0, 1);
    onHead(rig.jaw, {0, -.097 * eased(0, .19, jaw), .018 * (1 - jaw)}, still,
           {.82 + .18 * jaw, std::max(.04, jaw), 1});

    for (int side = 0; side < 2; side++) {
        const auto &f = p.legs[side], &h = p.legs[side + 2];
        reach(rig.arm[side], f.root, f.bend);
        reach(rig.forearm[side], f.bend, f.paw);
        place(rig.hand[side], f.paw, matrix(turnBy(f.toe.x, f.toe.y, f.toe.z)));
        reach(rig.thigh[side], h.root, h.bend);
        reach(rig.shin[side], h.bend, h.hock, .13);
        reach(rig.hock[side], h.hock, h.paw, .13);
        place(rig.foot[side], h.paw, matrix(turnBy(h.toe.x, h.toe.y, h.toe.z)));
    }

    // Carry the turn along the tail with as little twist as possible, or rings next
    // to each other would disagree where the tip curls back.
    const V3 base = p.hip + p.tailRoot;
    V3 from{}, lastRest{}, lastWay{};
    Turn q{};
    for (int i = 0; i < tailJoints; i++) {
        const int bone = rig.tail[i];
        if (bone < 0)
            break;
        const V3 rest = rig.rest[bone].axes.y * rig.length[bone], way = p.tail[i] - from;
        q = i == 0 ? between(rest, way) : between(lastWay, way) * q * between(rest, lastRest);
        lastRest = rest;
        lastWay = way;
        const double grow = held(length(way) / rig.length[bone], .32, 2.4);
        const double wide = held(std::pow(grow, -.16), .85, 1.12);
        place(bone, base + from, matrix(q), {wide, grow, wide});
        from = p.tail[i];
    }
}

/// Turns points of the model at rest into points of this pose. Rows of a 3 by 4.
inline void skin(const Skeleton &rig, const Bones &bones, float (*out)[12]) {
    for (int i = 0; i < rig.count; i++) {
        const auto &b = bones[i];
        const M3 posed{b.axes.x * b.stretch.x, b.axes.y * b.stretch.y, b.axes.z * b.stretch.z};
        const M3 m = posed * transposed(rig.rest[i].axes);
        const V3 t = b.at - m * rig.rest[i].at;
        const double rows[12] = {m.x.x, m.y.x, m.z.x, t.x, m.x.y, m.y.y, m.z.y, t.y, m.x.z, m.y.z, m.z.z, t.z};
        for (int k = 0; k < 12; k++)
            out[i][k] = float(rows[k]);
    }
}
} // namespace shadow
