// Sculpt the fitted copy in rest space. The live player still sees the same
// joints, index buffers and four-way skin weights, including at a planted paw.
#include "Model.hpp"

namespace {
using namespace shadow;
struct Curve {
    double value, slope;
};

Curve ease(double lo, double hi, double at) {
    if (at <= lo) return {0, 0};
    if (at >= hi) return {1, 0};
    const double t = (at - lo) / (hi - lo);
    return {t * t * (3 - 2 * t), 6 * t * (1 - t) / (hi - lo)};
}

V3 read(const float *p) { return {p[0], p[1], p[2]}; }
void write(float *p, V3 v) {
    p[0] = float(v.x);
    p[1] = float(v.y);
    p[2] = float(v.z);
}

void normalize(SCVertex &v, V3 n) {
    const double a = dot(n, n);
    if (a > 1e-12) write(v.normal, n * (1 / std::sqrt(a)));
}

struct Sculpt {
    double front, middle, rear, legs, paws, arm, foot;

    // The broad envelope controls the whole body. Individual regions
    // keep some room to grow or shrink even at either end of Build.
    explicit Sculpt(const SCBodyShape &s, const Skeleton &rig) {
        const double b = s.build * .01;
        const auto size = [b](int value) {
            const double local = value * .01;
            const double w = b * (b < 0 ? .28 : .37);
            return w + local * ((w * local > 0) ? .255 - .106 * std::abs(b) : .255);
        };
        front = size(s.chest);
        middle = size(s.belly);
        rear = size(s.hips);
        legs = s.legs * .00255 + b * .077;
        paws = s.paws * .00255;
        arm = std::abs(rig.rest[rig.hand[0]].at.x);
        foot = std::abs(rig.rest[rig.foot[0]].at.x);
    }

    void body(SCVertex &v) const {
        const auto [x, y, z] = read(v.position);
        if ((z <= .174 && !paws) || z >= 1.63) return;
        // Keep a single continuous skin between the arm, tummy and
        // haunch. Seams in a piebald coat get exactly the same warp.
        const Curve neck = ease(-.60, -.107, y), hip = ease(.107, .610, y);
        const double fullness = front + (middle - front) * neck.value + (rear - middle) * hip.value;
        const double slope = (middle - front) * neck.slope + (rear - middle) * hip.slope;
        const Curve rise = ease(.238, .755, z), fall = ease(.987, 1.52, z);
        const double chest = rise.value - fall.value;
        const double shoulder = rise.slope - fall.slope;
        const Curve arch = ease(.796, 1.248, z), crown = ease(1.248, 1.63, z);
        const Curve low = ease(.188, .484, z), waist = ease(.484, .915, z);
        const double vertical = .216 * (arch.value - crown.value) - .272 * (low.value - waist.value);
        const double dz = .216 * (arch.slope - crown.slope) - .272 * (low.slope - waist.slope);

        // Feet keep the same centres, length and floor height. Apply this
        // exact widening to the bean inlays as well as the coat above.
        const Curve lift = ease(.174, .346, z), bend = ease(.448, .844, z);
        const Curve side = ease(-.168, .168, x), hind = ease(-.26, .26, y);
        const double handed = 2 * side.value - 1, gap = arm + (foot - arm) * hind.value;
        const double radius = paws * (1 - lift.value) + legs * (lift.value - bend.value);
        const double dr = -paws * lift.slope + legs * (lift.slope - bend.slope);
        const double around = x - handed * gap;
        const double crossSection = .68 / std::sqrt(.24 + x * x);
        const double width = x * crossSection;
        const double reach = width * chest;
        const double outX = x + reach * fullness + around * radius;
        const double xx =
            1 + crossSection * .24 / (.24 + x * x) * chest * fullness + (1 - 2 * side.slope * gap) * radius;
        const double xy = reach * slope - handed * (foot - arm) * hind.slope * radius;
        const double xz = width * shoulder * fullness + around * dr;

        const double limb = y + .43 - .91 * hind.value;
        const double thigh = .79 * legs * (lift.value - bend.value);
        const double outY = y + limb * thigh;
        const double yy = 1 + (1 - .91 * hind.slope) * thigh;
        const double yz = limb * .79 * legs * (lift.slope - bend.slope);
        const double outZ = z + vertical * fullness;
        const double zy = vertical * slope, zz = 1 + dz * fullness;
        if (x == outX && y == outY && z == outZ && xx == 1 && yy == 1 && zz == 1 && xy == 0 && xz == 0 &&
            yz == 0 && zy == 0)
            return;
        write(v.position, {outX, outY, outZ});
        // Cofactor of the warp Jacobian, preserving the artist's smooth
        // normals instead of splitting them at texture and colour seams.
        const auto n = read(v.normal);
        normalize(v, {(yy * zz - yz * zy) * n.x, (xz * zy - xy * zz) * n.x + xx * (zz * n.y - zy * n.z),
                      (xy * yz - xz * yy) * n.x + xx * (yy * n.z - yz * n.y)});
    }
};

void tail(SCVertex &v, const SCModel &pet, double strength) {
    // Blend the radial offset from the live tail's individual axes in a
    // continuous field. Quantized joint weights can jump between adjacent
    // vertices on a tight curled tip and would pinch small triangles there.
    const auto p = read(v.position), n = read(v.normal);
    V3 sum{}, gradient{}, dx{}, dy{}, dz{};
    double norm = 0;
    for (int i = 0; i < pet.tailLength; ++i) {
        const int bone = pet.rig.tail[i];
        if (bone < 0) continue;
        const auto &rest = pet.rig.rest[bone];
        const auto axis = rest.axes.y;
        const auto d = p - (rest.at + axis * (.5 * pet.rig.length[bone]));
        const double distance = .066 + dot(d, d);
        const double weight = 1 / (distance * distance * distance);
        const auto g = d * (-6 * weight / distance);
        const double flare = .55 + .45 * ease(0, 2, i).value;
        const V3 offset = (d - axis * dot(d, axis)) * flare;
        norm += weight;
        gradient = gradient + g;
        sum = sum + offset * weight;
        dx = dx + offset * g.x + (V3{1, 0, 0} - axis * axis.x) * (weight * flare);
        dy = dy + offset * g.y + (V3{0, 1, 0} - axis * axis.y) * (weight * flare);
        dz = dz + offset * g.z + (V3{0, 0, 1} - axis * axis.z) * (weight * flare);
    }
    if (norm <= 0) return;
    V3 average = sum * (1 / norm);
    dx = (dx - average * gradient.x) * (1 / norm);
    dy = (dy - average * gradient.y) * (1 / norm);
    dz = (dz - average * gradient.z) * (1 / norm);
    // The domed cap is buried in the coat. Keep it affine, so the
    // tiny triangles converging at its pole cannot fold in on themselves.
    const auto &root = pet.rig.rest[pet.rig.tail[0]];
    const auto axis = root.axes.y;
    const auto d = p - root.at;
    const double t = dot(axis, d);
    if (t < .27) {
        const auto u = ease(0, .27, t);
        const auto delta = (d - axis * t) * .55;
        const auto edge = (average - delta) * u.slope;
        average = delta + (average - delta) * u.value;
        const auto mix = [&](V3 derivative, V3 unit, double projection) {
            return (unit - axis * projection) * (.55 * (1 - u.value)) + derivative * u.value + edge * projection;
        };
        dx = mix(dx, {1, 0, 0}, axis.x);
        dy = mix(dy, {0, 1, 0}, axis.y);
        dz = mix(dz, {0, 0, 1}, axis.z);
    }

    write(v.position, p + average * strength);
    dx = V3{1, 0, 0} + dx * strength;
    dy = V3{0, 1, 0} + dy * strength;
    dz = V3{0, 0, 1} + dz * strength;
    normalize(v, cross(dy, dz) * n.x + cross(dz, dx) * n.y + cross(dx, dy) * n.z);
}
} // namespace

int32_t sc_shape_body(const SCModel *model, SCBodyShape shape, SCVertex *fitted, int32_t count) {
    if (!model || !fitted || count <= 0 || count != model->mesh.vertexCount || fitted == model->mesh.vertices ||
        model->mesh.partCount < 3 || model->rig.hand[0] < 0 || model->rig.foot[0] < 0 ||
        (shape.tail && model->rig.tail[0] < 0))
        return 0;
    for (int value : {shape.build, shape.chest, shape.belly, shape.hips, shape.legs, shape.paws, shape.tail})
        if (value < -100 || value > 100) return 0;
    const bool trunk = shape.build || shape.chest || shape.belly || shape.hips || shape.legs || shape.paws;
    if (!trunk && !shape.tail) return 1;
    const auto &mesh = model->mesh;
    const Sculpt fit(shape, model->rig);
    std::vector<uint8_t> done(static_cast<size_t>(count));
    for (int i = 0; i < mesh.partCount; ++i) {
        const auto &part = mesh.parts[i];
        const auto &paint = mesh.paints[part.paint];
        const bool pads = paint.kind == SCPaintByMap && paint.picture == 2;
        if (!(i == 0 && trunk) && !(i == 1 && shape.tail) && !(pads && shape.paws)) continue;
        for (uint32_t j = 0; j < part.count; ++j) {
            const auto k = mesh.indices[part.first + j];
            if (done[k]) continue;
            done[k] = 1;
            if (i == 1)
                tail(fitted[k], *model, .0037 * shape.tail);
            else
                fit.body(fitted[k]);
        }
    }
    return 1;
}
