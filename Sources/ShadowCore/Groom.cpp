// Groom in the artist's rest frame, on the same copy that will be skinned.
// A brush stroke, an edge of a marking and a tuft always travel together.
// No additional render buffers or per-frame work are needed.
#include "Model.hpp"

namespace {
using shadow::V3;
constexpr double tau = 6.283185307179586;
double square(double x) {
    return x * x;
}
double ramp(double a, double b, double x) {
    const double s = std::clamp((x - a) / (b - a), 0., 1.);
    return s * s * (3. - 2. * s);
}
V3 read(const float *p) {
    return {p[0], p[1], p[2]};
}
void write(float *p, V3 v) {
    p[0] = float(v.x);
    p[1] = float(v.y);
    p[2] = float(v.z);
}
V3 unit(V3 n) {
    return n * (1. / std::max(1e-9, length(n)));
}

// A swept lock has a rounded, short edge at its point and a longer slope
// back to the root. Adjacent locks are offset around the skull and chest.
double lock(double s, double lower, double upper) {
    const double t = std::min(1., s < 0 ? -s / lower : s / upper);
    return (1. - t) * (1. - t) * (1. + 2. * t);
}

struct Haircut {
    int head;
    double fluff;
    bool rabbit;
    double cheekFringe = 1.;
    V3 skull(V3 point) const {
        const auto [x, y, z] = point;
        const double h = z - 1.484, a = std::abs(x), back = y + .664;
        // Leave the sockets, whisker pads, hinge, bridge and ear tips alone.
        const double side =
            ramp(rabbit ? .435 : .385, .648, a) * ramp(-.563, -.306, h) * ramp(.548, .154, h);
        const double behind = ramp(-.503, -.133, back);
        const double cheek = side * behind;
        double width = 0., depth = 0., crown = 0.;
        switch (head) {
        case 1: // Apple: a domed forehead over round, low cheeks.
            width = .096 * lock(h + .119, .385, .46);
            depth = .05 * lock(h + .085, .35, .46);
            crown = .058;
            break;
        case 2: // Wedge: a straight diagonal up to the temples.
            width = -.129 + .171 * ramp(-.32, .257, h);
            depth = -.047 * lock(h + .165, .34, .42);
            crown = .024;
            break;
        case 3: // Square muzzle frame: lift the lower corners into a soft box.
            width = .039 + .086 * lock(h + .317, .322, .389);
            depth = .028;
            crown = -.033;
            break;
        case 4: // Heart: high cheekbones, a little dip between the ears.
            width = -.051 + .145 * lock(h - .075, .427, .453);
            depth = .019;
            crown = -.055 + .110 * ramp(.0, .246, a);
            break;
        }
        if (fluff > 0.) {
            const double fringe = ramp(.329, .035, std::abs(back + .032));
            const double t = h - .132 * back;
            const double first = lock(t + .017, .072, .136);
            const double second = lock(t + .215, .090, .156);

            width += fluff * (.042 * lock(t + .086, .358, .322) +
                              fringe * (.152 * first + .178 * second) * cheekFringe);
            depth += fluff * .047 * lock(h + .113, .321, .328);
        }
        const double rear = ramp(.238, .543, back) * ramp(-.50, -.24, h) * ramp(.373, .123, h);
        const double brow = ramp(.118, .451, h) * ramp(.732, .485, h) * ramp(.442, .16, a) * behind;
        return {x + std::copysign(cheek, x) * width, y + rear * depth, z + brow * crown};
    }

    V3 chest(V3 point) const {
        const auto [x, y, z] = point;
        const double a = std::abs(x);
        const double bib = ramp(-.168, -.728, y) * ramp(1.31, 1.03, z) * ramp(.319, .577, z);
        // The grain runs toward a soft point between the forelegs.
        const double t = z - .322 * a;
        const double drop = lock(t - .739, .339, .520);
        const double ridges = .54 * lock(a - .182 * (z - .316), .116, .090) +
                              .46 * lock(a - .544 * (z - .323), .118, .145);
        const double ruff = bib * fluff * drop * (.091 + .028 * ridges);
        // Feather the outside of each shoulder. Keep the back clear for
        // packs and wings. No extra volume at the leg or pad inlays.
        const double flank = ramp(.185, .454, a) * lock(y + .40, .415, .557);
        const double flow = z + .166 * y;
        const double mantle =
            .063 * lock(flow - .954, .227, .334) + .052 * lock(flow - .701, .166, .221);
        const double out = .30 * ruff * ramp(0., .38, a) + fluff * flank * mantle;
        return {x + std::copysign(out, x), y - ruff, z};
    }
};

struct Tail {
    struct Link {
        V3 center, axis, side;
        double length;
    };
    std::array<Link, shadow::tailJoints> links{};
    int count, cut;
    double fluff, end;
    Tail(const SCModel &pet, SCGroomStyle style)
        : count(pet.tailLength), cut(style.tail), fluff(.01 * style.fluff), end(1.) {
        V3 side = {1, 0, 0};
        for (int j = 0; j < count; ++j) {
            const int bone = pet.rig.tail[j];
            const auto &rest = pet.rig.rest[bone];
            const V3 axis = rest.axes.y;
            side = unit(side - axis * dot(side, axis));
            double step = pet.rig.length[bone];
            links[j] = {rest.at + axis * (.5 * step), axis, side, step};
        }
    }

    struct Local {
        V3 radial, side, across;
        double t;
    };
    // Project against the centerline in a continuous field. This avoids
    // ridges where skin weights round to the next byte, including on the
    // small extra triangles inserted along a change of coat color.
    Local coordinates(V3 point) const {
        V3 radial{}, side{}, tangent{};
        double sum = 0., total = 0.;
        for (int j = 0; j < count; ++j) {
            const auto &link = links[j];
            const V3 delta = point - link.center;
            const double axial = dot(delta, link.axis);
            const double u = .064 + dot(delta, delta);
            const double weight = 1. / (u * u * u);
            radial = radial + (delta - link.axis * axial) * weight;
            side = side + link.side * weight;
            tangent = tangent + link.axis * weight;
            sum += weight * (j + .5 + axial / link.length);
            total += weight;
        }
        return {radial * (1. / total), unit(side), unit(cross(tangent, side)), sum / (total * end)};
    }
    // Brush along the tail. Hold a single broad profile from root to tip.
    // Vary the grooves around the circumference, never in transverse rings.
    struct Fur {
        double volume, sheen, shade;
    };
    Fur comb(const Local &local) const {
        const auto &[p, width, depth, t] = local;
        const double reach = ramp(1., 9., count);
        const double radial = 1. / std::sqrt(.00035 + dot(p, p));
        const double u = dot(p, width) * radial, v = dot(p, depth) * radial;
        const double tilt = .72 * t - .19 + .08 * v;
        const double x = u * std::cos(tilt) - v * std::sin(tilt);
        const double y = v * std::cos(tilt) + u * std::sin(tilt);
        const double lobes = 4. * x * y * (x * x - y * y);
        const double wisp = x * (5. * square(square(y)) - 10. * square(x * y) + square(square(x)));
        const double striation = .68 * lobes + .32 * wisp;
        // Each broad lock is combed toward the tip, leaving a short
        // shadowed edge where it lifts off the next layer. Its endpoint
        // trails the turn of the section instead of wrapping all the way
        // around it. Leave tiny bobtails and dense undercoats round.
        const double fade = ramp(1.058, .588, t);
        const double flow = reach * ramp(.062, .39, t) * fade;
        const double rise = ramp(.014, .533, t);
        const double shape = (.30 + 1.28 * reach) * (.49 + .51 * rise) * fade;
        const double strand = .50 + .50 * striation;
        const double glide = t + .132 * u - .094 * v + .063 * striation;
        const double crest = lock(glide - .669, .41, .115);
        const double seam = lock(glide - .784, .104, .21);
        const double longCoat = (crest - .34 * seam) * (.44 + .56 * strand);
        // Fine tapered glints make the grain readable on a dark coat.
        // Compute the seventh harmonic without a seam at the back.
        const double xx = x * x, yy = y * y;
        const double silk = y * (7. * xx * xx * xx - 35. * xx * xx * yy +
                                 21. * xx * yy * yy - yy * yy * yy);
        const double glint = ramp(.03, .74, silk) * lock(glide - .475, .341, .39);
        return {shape * (1. + reach * (.131 * striation + .060 * v + .235 * longCoat)),
                flow * (.16 + 1.11 * square(strand) + .21 * crest + .91 * glint),
                flow * (1.03 * square(1. - strand) + .21 * seam + .43 * std::max(0., -silk))};
    }
    V3 sculpt(V3 point) const {
        const auto local = coordinates(point);
        const auto &[delta, side, across, t] = local;
        const double base = ramp(.030, .315, t);
        if (base <= 0.)
            return point;
        // Avoid ballooning an already broad squirrel tail. The same stroke
        // on a fine kitten tail has enough reach to change its silhouette.
        const double r = length(delta);
        const double room = .121 / std::sqrt(.006 + square(r));
        const double endcap = ramp(1.087, .80, t);
        double size = 0., fan = 0.;
        switch (cut) {
        case 1:
            size = 1.18 * room * lock(t - .498, .496, .554);
            break;
        case 2:
            size = .15 * room * (1. - ramp(.14, .67, t)) - .40 * ramp(.154, .862, t);
            break;
        case 3:
            size = -.173 + 1.24 * room * ramp(.350, .732, t) * ramp(1.104, .875, t);
            fan = -.48 * (1. + size);
            break;
        case 4:
            size = -.16 + 1.34 * room * lock(t - .832, .231, .243);
            break;
        }
        if (fluff > 0.) {
            const double cutScale = cut == 2 ? .52 : cut == 4 ? .33 : cut == 3 ? .60 : 1.;
            const double alreadyFull = 1. / (1. + .50 * std::max(0., size) + 4. * std::max(0., r - .11));
            size += fluff * room * comb(local).volume * cutScale * alreadyFull;
        }
        const double lengthScale = .31 + .69 * ramp(1., 7., count);
        const double taper = .75 + .25 * endcap;
        return point + (delta * size + side * (fan * dot(delta, side))) * (lengthScale * base * taper);
    }
};

// A narrow triangle at an inlaid stripe can slope sharply across a bend.
// Limit the whole stroke to the first safe orientation in that section.
// For a stroke fraction u, the area projected on the original normal is
// quadratic, 1 + linear*u + quadratic*u*u. Solve for a 12% margin.
template <typename Warp>
double protect(const SCMesh &mesh, int region, const SCVertex *fitted, const std::vector<uint8_t> &parts,
               Warp warp) {
    const auto &run = mesh.parts[region];
    if (run.count < 3)
        return 1.;
    double reach = 1.;
    const auto first = mesh.indices + run.first;
    const auto limits = std::minmax_element(first, first + run.count);
    const auto begin = *limits.first, finish = *limits.second;
    std::vector<V3> offset(finish - begin + 1);
    for (auto i = begin; i <= finish; ++i) {
        if (parts[i] != region)
            continue;
        const V3 p = read(fitted[i].position);
        offset[i - begin] = warp(p) - p;
    }
    for (uint32_t i = 0; i + 2 < run.count; i += 3) {
        const auto a = first[i], b = first[i + 1], c = first[i + 2];
        const V3 p = read(fitted[a].position);
        const V3 u = read(fitted[b].position) - p, v = read(fitted[c].position) - p;
        const V3 n = cross(u, v);
        const double d = dot(n, n);
        if (d < 1.e-16)
            continue;
        const V3 du = offset[b - begin] - offset[a - begin], dv = offset[c - begin] - offset[a - begin];
        const double linear = dot(n, cross(du, v) + cross(u, dv)) / d;
        const double quadratic = dot(n, cross(du, dv)) / d;
        const double at = quadratic > 0. ? std::clamp(-.5 * linear / quadratic, 0., reach) : reach;
        if (1. + at * (linear + at * quadratic) > .12)
            continue;
        const double disc = linear * linear - 3.52 * quadratic;
        reach = std::min(reach, 1.76 / (std::sqrt(std::max(0., disc)) - linear));
    }
    return reach;
}

// Transform the imported smooth normals by the local inverse transpose.
// Evaluated once at edit time; no seams where a marking split the triangles.
template <typename Warp> void sculpt(SCVertex &v, Warp warp) {
    const V3 p = read(v.position), q = warp(p);
    if (p.x == q.x && p.y == q.y && p.z == q.z)
        return;
    const auto deriv = [&](V3 axis) { return (warp(p + axis) - warp(p - axis)) * (.5 / .0003); };
    const V3 dx = deriv({.0003, 0, 0}), dy = deriv({0, .0003, 0}), dz = deriv({0, 0, .0003});
    const auto n = read(v.normal);
    const auto transformed = cross(dy, dz) * n.x + cross(dz, dx) * n.y + cross(dx, dy) * n.z;
    write(v.position, q);
    if (dot(transformed, transformed) > 1e-12)
        write(v.normal, unit(transformed));
}
// Pigments are evaluated in unedited material space. Width, fluff and head
// adjustments can move the pattern but cannot make a patch swim on the body.
V3 rgb(int v) {
    return {double(v >> 16), double(v >> 8 & 255), double(v & 255)};
}
V3 dyed(const SCVertex &v) {
    const int pair = int(std::clamp(v.uv[0], 0.f, 65535.f));
    return {double(pair >> 8), double(pair & 255), double(std::clamp(v.uv[1], 0.f, 255.f))};
}
void dye(SCVertex &v, V3 color) {
    const auto byte = [](double x) { return float(std::clamp(int(x + .5), 0, 255)); };
    v.uv[0] = 256 * byte(color.x) + byte(color.y);
    v.uv[1] = byte(color.z);
}
struct Print {
    int kind;
    V3 ink;

    // Irregular offset rows follow the ribcage. A continuous projection rolls
    // the dorsal spots over the spine rather than cutting them at a UV seam.
    double flecks(double x, double y, double z, bool ring) const {
        const double size = ring ? 2.77 : 3.32;
        const double u = (y + .076 * std::cos(6 * x + 2 * y) + .046 * std::sin(7 * z)) * size;
        const double v = (z - .66 * x * x + .044 * std::cos(8 * y - 2 * x)) * size;
        const double row = std::floor(v), column = std::floor(u + .5 * row);
        const double seed = column * 14.13 + row * 42.66 + 1.67 * x;
        const double a =
            (u + .5 * row - column - .50 + .083 * std::cos(seed)) * (.92 + .121 * std::sin(seed * 1.21));
        const double b = (v - row - .50 + .075 * std::sin(seed)) * (1. + .148 * std::cos(seed * .83));
        const double s = std::sqrt(a * a + b * b);
        if (!ring) {
            const double spot = .252 + .087 * std::sin(seed * 3.23) + .022 * std::sin(13 * a + seed);
            return ramp(spot + .091, spot - .074, s);
        }
        // Broken outer rims and a translucent center read as rosettes even
        // when the markings collapse to dots at a small cursor size.
        const double d = s + .031 * std::sin(13 * a + seed) + .028 * std::sin(14 * b - seed);
        const double breakMask = .22 + .78 * ramp(-.292, -.062, a * std::sin(seed) + b * std::cos(seed));
        const double edge = ramp(.417, .312, d) * ramp(.073, .211, d);
        return std::max(.26 * ramp(.391, .242, d), edge * breakMask);
    }

    double trunk(V3 p) const {
        const auto [x, y, z] = p;
        const double a = std::abs(x);
        const double top = ramp(.52, .97, z);
        switch (kind) {
        case 1: {
            // Five broken, swept saddle stripes sharpen toward the paws.
            const double line =
                y + .104 * z + .047 * std::sin(6 * z + 5 * y) + .042 * std::sin(9 * y + 2 * x);
            const double cut = .30 + .47 * std::cos(11 * y + 2 * x);
            return ramp(.79 - .055 * top, .92, .5 + .5 * std::cos(17.14 * line)) *
                   ramp(.506 + .132 * cut, .807 + .098 * cut, z);
        }
        case 2:
            return flecks(x, y, z, true) * ramp(.412, .694, z);
        case 3: {
            const double edge = .726 + .19 * square(y - .077) + .035 * std::cos(8 * y + 3 * x);
            return ramp(-.538, -.423, y + .159 * (z - .88)) * ramp(edge - .038, edge + .048, z);
        }
        case 4:
            return flecks(x, y, z, false) * ramp(.324, .70, z);
        case 5: {
            const double bib = ramp(.536, .636, -y - 1.04 * a * a + .15 * (z - .74)) * ramp(.27, .55, z);
            const double socks = ramp(.269, .193, z + .026 * std::sin(11 * y + 8 * x));
            return std::max(bib, socks);
        }
        case 6: {
            const double u = y - .117 + .144 * std::sin(5.62 * z + 3.6 * x + 3 * y),
                         v = (z - .861) * 1.388 + .131 * std::cos(6.21 * y - 1.8 * x);
            const double grain =
                .26 * std::sin(7.1 * y - 4.8 * x) + .37 * std::sin(6.3 * z + 2.8 * x + 4.1 * y);
            const double whorl =
                std::sin(13 * std::sqrt(u * u + v * v + .005) + grain + 1.18 * std::sin(5 * y + 4 * z));
            return ramp(-.23, .51, whorl) * ramp(.356, .759, z);
        }
        default:
            return 0.;
        }
    }

    double head(V3 p) const {
        const auto [x, y, z] = p;
        const double h = z - 1.484, a = std::abs(x), f = -y - .664;
        const double brow = ramp(.091, .257, h) * ramp(.481, .301, h);
        const double cheek = ramp(.37, .526, a) * ramp(-.436, -.196, h) * ramp(.28, .06, h);
        const double cap = ramp(.096, .291, h) * ramp(.552, .328, h);
        const double e = std::max(cheek, cap);
        switch (kind) {
        case 1: {
            const double slash = std::abs(h + .101 - .37 * (a - .494) - .047 * f);
            const double whiskers =
                std::max(ramp(.063, .031, slash),
                         ramp(.078, .028, std::abs(h + .241 - .194 * (a - .427) - .026 * f)));
            const double crown =
                ramp(.19, .89, std::cos(32.2 * a - 1.12 * std::sin(7 * h) * a - .6 * a));
            return std::max(std::max(cheek * whiskers, brow * crown),
                            .83 * ramp(-.17, -.341, f) * ramp(.42, .81, std::cos(19.2 * h)));
        }
        case 2:
            return flecks(x, y, z, true) * e;
        case 3:
            return ramp(.057, .174, h - .146 * std::cos(a * 7.4) + .28 * std::max(.0, -f)) *
                   ramp(.766, .52, h);
        case 4:
            return flecks(x, y, z, false) * std::max(e, .83 * ramp(.06, -.26, f));
        case 5: {
            const double blaze = .038 + .033 * std::cos(8 * h) + .29 * ramp(-.101, -.289, h);
            const double chin = ramp(-.196, -.286, h - .081 * std::cos(3.6 * x));
            return ramp(.083, .306, f) *
                   std::max(chin, ramp(blaze + .04, blaze - .027, a) * ramp(.386, .172, h));
        }
        case 6:
            return e * ramp(-.27, .45, std::sin(16.1 * h + 1.83 * std::sin(8 * x + 2.6 * f) + 3.41 * f));
        default:
            return 0.;
        }
    }

    double brush(double t, int count) const {
        const double repeats = std::max(1., count * .401);
        const double wave = .5 + .5 * std::cos(tau * repeats * t + .62);
        switch (kind) {
        case 1:
            return std::max(ramp(.49, .81, wave), ramp(.893, .963, t));
        case 2:
            return std::max(ramp(.63, .93, wave), ramp(.779, .964, t));
        case 3:
            return ramp(.626, .364, t);
        case 4:
            return ramp(.41, .88, wave);
        case 5:
            return ramp(.736, .82, t);
        case 6:
            return ramp(.0, .64, std::cos(tau * repeats * .72 * t - .61 * std::sin(12 * t)));
        default:
            return 0.;
        }
    }

    void apply(SCVertex &v, const SCVertex &rest, int region, const Tail &tail) const {
        const auto p = read(rest.position);
        const double coverage = region == 0   ? trunk(p)
                                : region == 2 ? head(p)
                                : tail.count  ? brush(tail.coordinates(p).t, tail.count)
                                              : 0.;
        if (coverage <= 0.)
            return;
        const auto base = dyed(v);
        dye(v, base + (ink - base) * (.985 * coverage));
    }
};

// Brush light toward the ends of the longer locks, with a soft contact
// shadow under the next layer. This is part of the rest coat, so the live
// light and the outline still follow the actual skinned surface.
void shade(SCVertex &v, const SCVertex &reference, int part, const Tail &tail) {
    const auto pos = read(reference.position);
    const auto [x, y, z] = pos;
    const double a = std::abs(x);
    double light = 0., shadow = 0.;
    if (part == 0) {
        const double bib = ramp(-.13, -.78, y) * ramp(.37, .62, z) * ramp(1.29, .977, z);
        if (!bib)
            return;
        // A central long lock and two offset pairs on each side of the neck.
        const double u = a * (1. + .42 * (z - .76)) + .093 * std::max(0., y + .72);
        const double parting = .5 - .5 * std::cos(28. * u);
        const double depth = z - .551 - .35 * u - .115 * parting;
        const double edge = ramp(-.17, .014, depth);
        light = bib * edge * lock(depth - .074, .198, .368) * (.94 - .37 * parting);
        shadow = bib * (.87 * lock(depth + .033, .126, .068) +
                        .39 * edge * parting * lock(depth - .07, .171, .239));
    } else if (part == 2) {
        const double back = y + .664;
        const double yoke =
            ramp(.396, .617, a) * ramp(.482, .119, std::abs(back)) * ramp(1.75, 1.486, z);
        if (!yoke)
            return;
        const double u = z - 1.484 - .132 * back;
        light = yoke * (.66 * lock(u + .017, .068, .185) + .94 * lock(u + .215, .087, .12));
        shadow = yoke * (.56 * lock(u + .121, .048, .089) + .52 * lock(u + .335, .075, .106));
    } else if (part == 1 && tail.count > 0) {
        const auto coat = tail.comb(tail.coordinates(pos));
        light = coat.sheen;
        shadow = coat.shade;
    }
    if (light == 0. && shadow == 0.)
        return;
    const V3 base = dyed(v);
    const double level = .299 * base.x + .587 * base.y + .114 * base.z;
    const double tint = ramp(144., 16., level);
    const V3 sheen =
        V3{.89, .95, 1.09} * ((light * (12. + 8. * tint) + 3. * tint * shadow) * tail.fluff);
    dye(v, base * (1. + tail.fluff * (.029 * light - .167 * shadow)) + sheen);
}
} // namespace

int32_t sc_groom(const SCModel *model, SCGroomStyle style, SCVertex *fitted, int32_t count) {
    if (!model || !fitted || fitted == model->mesh.vertices || count != model->mesh.vertexCount ||
        count <= 0 || style.head < 0 || style.head > 4 || style.tail < 0 || style.tail > 4 ||
        style.pattern < 0 || style.pattern > 6 || style.pigment < -1 || style.pigment > 0xffffff ||
        style.fluff < 0 || style.fluff > 100)
        return 0;
    if (!style.fluff && !style.head && !style.tail && !style.pattern)
        return 1;
    const auto &mesh = model->mesh;
    if (mesh.partCount < 3 || model->tailLength < 0 || model->tailLength > shadow::tailJoints)
        return 0;
    for (int j = 0; j < model->tailLength; ++j) {
        const int bone = model->rig.tail[j];
        if (bone < 0 || bone >= mesh.boneCount || !(model->rig.length[bone] > .0001))
            return 0;
    }
    Haircut cut{style.head, .01 * style.fluff, model->species == SCSpeciesRabbit};
    Tail tail(*model, style);
    std::vector<uint8_t> part(count, 255);
    for (int i = 0; i < 3; ++i) {
        const auto &range = mesh.parts[i];
        const auto kind = mesh.paints[range.paint].kind;
        if (kind != SCPaintByAngle && kind != SCPaintDyed)
            return 0;
        for (uint32_t k = 0; k < range.count; ++k)
            part[mesh.indices[range.first + k]] = uint8_t(i);
    }
    double far = 0., brightness = 0., width = 0.;
    int samples = 0;
    for (int i = 0; i < count; ++i) {
        if (part[i] == 255)
            continue;
        const auto &v = fitted[i];
        for (float p : v.position)
            if (!std::isfinite(p) || std::abs(p) > 20)
                return 0;
        for (float n : v.normal)
            if (!std::isfinite(n))
                return 0;
        if ((style.pattern || style.fluff) && (!std::isfinite(v.uv[0]) || !std::isfinite(v.uv[1])))
            return 0;
        if (part[i] == 2 && v.position[2] < 1.655 && v.position[2] > 1.15)
            width = std::max(width, std::abs(double(v.position[0])));
        if (part[i] == 1 && tail.count)
            far = std::max(far, tail.coordinates(read(mesh.vertices[i].position)).t);
        if (style.pattern && style.pigment < 0 && part[i] == 0 && mesh.vertices[i].position[2] > .79f &&
            !(i % 11)) {
            const auto color = dyed(v);
            brightness += .299 * color.x + .587 * color.y + .114 * color.z;
            ++samples;
        }
    }
    tail.end = std::max(.9, far);
    cut.cheekFringe = 1. - .53 * ramp(.679, .839, width);
    const auto body = [&](V3 p) { return cut.chest(p); };
    const auto head = [&](V3 p) { return cut.skull(p); };
    const auto fan = [&](V3 p) { return tail.sculpt(p); };
    const double crown = style.head || style.fluff ? protect(mesh, 2, fitted, part, head) : 1.;
    const double reach =
        tail.count && (style.tail || style.fluff) ? protect(mesh, 1, fitted, part, fan) : 1.;
    // Treat a high-contrast animal (e.g., a husky) according to the
    // coat on its upper back, where the saddle and crown will appear.
    const int contrast = brightness < 125. * samples ? 0xffe3bc : 0x453140;
    const Print paint{style.pattern, rgb(style.pigment < 0 ? contrast : style.pigment)};
    for (int i = 0; i < count; ++i) {
        const int region = part[i];
        if (region == 255)
            continue;
        auto &v = fitted[i];
        if (style.pattern)
            paint.apply(v, mesh.vertices[i], region, tail);
        if (style.fluff)
            shade(v, mesh.vertices[i], region, tail);
        if (region == 0 && style.fluff)
            sculpt(v, body);
        if (region == 2 && (style.head || style.fluff))
            sculpt(v, [&](V3 p) { return p + (head(p) - p) * crown; });
        if (region == 1 && (style.tail || style.fluff) && tail.count)
            sculpt(v, [&](V3 p) { return p + (fan(p) - p) * reach; });
    }
    return 1;
}
