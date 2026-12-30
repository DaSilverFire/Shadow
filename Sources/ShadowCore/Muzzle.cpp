// A fitted dog mouth for the live renderers. Split the existing head surface
// once along the lip line. The resulting upper muzzle, chin, lining and tongue
// all use the ordinary skinned vertex format and the pet's own lighting.
#include "Model.hpp"
#include <memory>
#include <cstring>
#include <vector>

using shadow::V3;
struct SCMuzzle {
    // Retain the original surface addresses through a cut. The adapter can
    // paint the lips' fur without tinting the inside of the mouth or tongue.
    struct Source { uint32_t a, b; float t; };
    int32_t sourceCount = 0;
    std::vector<Source> paint;
    std::vector<SCVertex> vertices;
    std::vector<uint32_t> indices;
};

namespace {
constexpr int head = 5, mandible = 48, corner = 49, cheek = 50, tongue = 51, last = SCBoneLimit - 1;
constexpr double tau = 6.283185307179586;

double ease(double a, double b, double x) {
    const double u = std::clamp((x - a) / (b - a), 0., 1.);
    return u * u * (3 - 2 * u);
}
V3 position(const SCVertex &v) { return {v.position[0], v.position[1], v.position[2]}; }
V3 normal(const SCVertex &v) { return {v.normal[0], v.normal[1], v.normal[2]}; }
V3 shade(const SCVertex &v) {
    const int rg = int(v.uv[0]);
    return {double(rg >> 8), double(rg & 255), v.uv[1]};
}
V3 unit(V3 v) { return v * (1 / std::max(1.e-9, length(v))); }

SCVertex point(V3 p, V3 n, V3 rgb, int a, int b, double share) {
    const auto channel = [](double v) { return float(std::clamp(std::round(v), 0., 255.)); };
    const auto weight = uint8_t(channel(share * 255));
    return {{float(p.x), float(p.y), float(p.z)}, {float(n.x), float(n.y), float(n.z)},
            {channel(rgb.x) * 256 + channel(rgb.y), channel(rgb.z)},
            {uint8_t(a), uint8_t(b), 0, 0}, {uint8_t(255 - weight), weight, 0, 0}};
}

// These are properties of the visible sculpt. The family still supplies
// the movement, including user-selected voices and custom gestures.
int32_t profileFor(const SCModel &model) {
    if (model.species==SCSpeciesOtter && !std::strcmp(model.name,"Lotus")) return SCMouthAxolotl;
    if (model.species==SCSpeciesFerret && !std::strcmp(model.name,"Kiwi")) return SCMouthGecko;
    if (model.species==SCSpeciesGuineaPig && !std::strcmp(model.name,"Shelly")) return SCMouthTurtle;
    if (model.species==SCSpeciesGuineaPig &&
        (!std::strcmp(model.name,"Oat") || !std::strcmp(model.name,"Clove"))) return SCMouthCapybara;
    return SCMouthStandard;
}
double lipHeight(const SCSnout &fit, double x) {
    const double a=std::min(1.,x);
    switch (fit.profile) {
    case SCMouthAxolotl: return 1.282+.086*a*a;
    case SCMouthGecko: return 1.238+.053*a*a;
    case SCMouthTurtle: return 1.195+.065*ease(0.,.54,a)-.012*ease(.59,1.,a);
    // A shallow smile over the round chin, ending just below the freckles.
    case SCMouthCapybara: return 1.203+.077*a*a*(1.32-.32*a*a);
    default:return 1.184;
    }
}

struct Cut {
    SCSnout fit;
    const SCVertex *base;
    SCMuzzle &mesh;
    std::vector<uint32_t> used;
    std::vector<uint32_t> lining;

    // Positive on the upper muzzle. Two rounded pads meet just below the nose.
    // The corners turn up as the lip travels back along the sides of the snout.
    double distance(V3 p) const {
        const double x = std::abs(p.x) / fit.width;
        if (fit.profile!=SCMouthStandard) return p.z-lipHeight(fit,x);
        const double rear = (p.y - fit.tipY) / fit.reach;
        const double z = 1.176 + .019 * (1 - ease(0, .38, x)) - .011 * ease(.52, .99, x)
                         + .008 * ease(.29, .81, rear);
        return p.z - z;
    }
    double freedom(V3 p) const {
        const double x = std::abs(p.x) / fit.width;
        const double round = std::sqrt(std::max(0., 1 - x*x));
        return round * (1 - ease(.92, 1., x)) * (1 - ease(.53, .92, (p.y - fit.tipY) / fit.reach));
    }
    double centre(V3 p) const {
        if (fit.profile!=SCMouthStandard) return .18;
        return 1 - ease(0, .38, std::abs(p.x) / fit.width);
    }
    double cheekLift(V3 p) const {
        const double x = std::abs(p.x) / fit.width;
        return ease(.34, .93, x) * (1 - ease(1.05, 1.48, x)) *
            (1 - ease(.51, .99, (p.y - fit.tipY) / fit.reach)) *
            (1 - ease(.018, .16, std::abs(p.z - (fit.profile?lipHeight(fit,x):1.174))));
    }
    // The chin moves as a unit. Only the outer corners draw in when the
    // puppy changes from panting to a held note.
    SCVertex lip(V3 p, V3 n, V3 rgb, double weight) const {
        auto v = point(p, n, rgb, head, mandible, weight);
        const double side = ease(.29, .88, std::abs(p.x) / fit.width);
        const auto share = uint8_t(std::round(side * v.weights[1]));
        v.bones[2] = corner;
        v.weights[1] -= share;
        v.weights[2] = share;
        v.bones[3] = cheek;
        v.weights[3] = uint8_t(std::round(cheekLift(p) * v.weights[0]));
        v.weights[0] -= v.weights[3];
        return v;
    }
    uint32_t add(SCVertex v) {
        mesh.vertices.push_back(v);
        mesh.paint.push_back({UINT32_MAX, UINT32_MAX, 0});
        return uint32_t(mesh.vertices.size() - 1);
    }
    uint32_t coat(const SCVertex &v, double d, bool upper) {
        V3 p = position(v), n = normal(v);
        const double move = freedom(p), rim = move * (1 - ease(0, .08, std::abs(d)));
        if ((move <= 0 || (upper && rim <= 0)) && cheekLift(p) == 0)
            return add(v);
        if (upper) {
            p.y -= .006 * rim;
            p.z += .006 * rim;
            n.z -= .34 * rim;
        } else {
            p.z -= .012 * move + .010 * centre(p) * rim;
            p.x *= 1 - .04 * move;
            p.y += .014 * move;
            n.z += .34 * rim;
        }
        return add(lip(p, unit(n), shade(v), upper ? 0 : move));
    }
    uint32_t original(uint32_t index, double d) {
        if (used[index] == UINT32_MAX) {
            used[index] = coat(base[index], d, d >= 0);
            mesh.paint[used[index]] = {index, index, 0};
        }
        return used[index];
    }
    // Intersect in a canonical order. Adjacent triangles share exactly the
    // same two rim positions, even if they traverse that edge in reverse.
    SCVertex boundary(uint32_t a, uint32_t b) const {
        if (a > b)
            std::swap(a, b);
        const SCVertex &v = base[a], &w = base[b];
        const double da = distance(position(v)), db = distance(position(w));
        const double t = da / (da - db);
        const auto mix = [=](V3 first, V3 second) { return first + (second - first) * t; };
        return point(mix(position(v), position(w)), unit(mix(normal(v), normal(w))),
                     mix(shade(v), shade(w)), head, mandible, 0);
    }
    // The lips roll inward around a dark, recessed pocket. Leave the
    // centre free for the tongue to travel over the lower lip.
    using Rim = std::array<uint32_t, 7>;
    Rim rim(const SCVertex &edge) {
        const V3 p = position(edge), n = normal(edge);
        const double w = freedom(p), valley = .010 * centre(p);
        const V3 outer{36, 25, 38}, shade{54, 21, 37};
        const auto row = [&](double side, double depth, double height, double load, V3 colour) {
            const V3 at{p.x * (1 - w * side), p.y + depth * w, p.z + height * w};
            return add(lip(at, n, colour, load * w));
        };
        return {row(0, -.006, .006, 0, outer), row(.009, -.003, -.005, 0, outer),
                row(.14, .042, -.005, 0, shade), row(.26, .134, -.003, .47, {54, 17, 33}),
                row(.145, .069, -.007-valley, 1, {95, 39, 57}), row(.043, .014, .003-valley, 1, outer),
                row(.04, .014, -.012-valley, 1, outer)};
    }

    void triangle(const uint32_t *ids) {
        double d[3];
        int above = 0;
        bool near = false;
        for (int j = 0; j < 3; ++j) {
            const V3 v = position(base[ids[j]]);
            d[j] = distance(v);
            above += d[j] >= 0;
            near |= freedom(v) > 0;
        }
        if (above == 0 || above == 3 || !near) {
            for (int j = 0; j < 3; ++j)
                mesh.indices.push_back(original(ids[j], d[j]));
            return;
        }
        // Start at the lone vertex on one side of the cut. That makes one
        // small triangle and a quad on the opposite side, with no winding flip.
        int i = 0;
        const bool up = above == 1;
        while ((d[i] >= 0) != up)
            ++i;
        const int j = (i + 1) % 3, k = (i + 2) % 3;
        auto a = original(ids[i], d[i]), b = original(ids[j], d[j]), c = original(ids[k], d[k]);
        auto l = boundary(ids[i], ids[j]), r = boundary(ids[i], ids[k]);
        auto lt = coat(l, 0, up), lb = coat(l, 0, !up), rt = coat(r, 0, up), rb = coat(r, 0, !up);
        const auto source = [&](int v) {
            return SCMuzzle::Source{ids[i],ids[v],float(d[i] / (d[i] - d[v]))};
        };
        mesh.paint[lt] = mesh.paint[lb] = source(j);
        mesh.paint[rt] = mesh.paint[rb] = source(k);
        mesh.indices.insert(mesh.indices.end(), {a, lt, rt, lb, b, c, lb, c, rb});
        const auto left = rim(l), right = rim(r);
        for (size_t n = 1; n < left.size(); ++n)
            lining.insert(lining.end(), {left[n-1], right[n-1], right[n], left[n-1], right[n], left[n]});
    }
};

void makeTongue(SCMuzzle &mesh, SCSnout fit) {
    // A flattened, rounded tube. The centre groove is shallow and tails off
    // before the domed tip. Each cross section bends with two adjacent joints.
    constexpr int rows = 32, sides = 24;
    const double radius = fit.profile==SCMouthGecko ? .041 : fit.profile ? .073 :
                          .099 * std::clamp(double(fit.width) / .24, .90, 1.17);
    for (int i = 0; i <= rows; ++i) {
        const double t = double(i) / rows;
        const double bone = tongue + (last - tongue) * t;
        const int from = std::min(int(bone), last - 1);
        const double cap = std::max(0., (t - .73) / .27);
        const double taper = std::sqrt(std::max(0., 1 - cap * cap));
        for (int j = 0; j < sides; ++j) {
            const double a = tau * j / sides, u = std::cos(a), h = std::sin(a);
            const double fold = (1 - ease(0, .34, std::abs(u))) * (1 - ease(.70, .98, t)) * std::max(0., h);
            const double x = radius * (1 - .15 * t) * u;
            const double z = (.022 - .007 * t) * h - .005 * fold;
            const V3 n = unit({.46 * u * taper, -cap, h * taper});
            const double light = (.52 + .48 * std::max(0., h)) * (.33 + .67 * ease(.0, .88, t));
            const V3 rgb = V3{185, 56, 82} + V3{70, 97, 82} * light - V3{23, 29, 17} * fold;
            const auto v = point({x * taper, 0, z * taper}, n, rgb, from, from + 1, bone - from);
            mesh.vertices.push_back(v);
        }
        if (i == 0)
            continue;
        const auto start = uint32_t(mesh.vertices.size()) - 2 * sides;
        for (int j = 0; j < sides; ++j) {
            const uint32_t a = start + j, b = start + (j + 1) % sides;
            mesh.indices.insert(mesh.indices.end(), {a, b, b+sides, a, b+sides, a+sides});
        }
    }
}
} // namespace

SCMuzzle *sc_muzzle_make(const SCModel *model, const SCVertex *fitted, int32_t count, SCMuzzleMesh *out) {
    if (!out)
        return nullptr;
    *out = {};
    if (!model || !model->dog || model->mesh.boneCount != mandible || model->mesh.partCount < 4)
        return nullptr;
    const auto &mesh = model->mesh;
    if (!fitted || count != mesh.vertexCount || !mesh.parts[2].count || mesh.parts[2].count%3 || !mesh.parts[3].count)
        return nullptr;
    const auto &headPart = mesh.parts[2], &nosePart = mesh.parts[3];
    double tip = 0., nose = 0.;
    for (uint32_t j = 0; j < headPart.count; ++j) {
        const auto &v = fitted[mesh.indices[headPart.first+j]];
        if (std::abs(v.position[0]) < .07 && v.position[2] < 1.33)
            tip = std::min(tip, double(v.position[1]));
    }
    for (uint32_t j = 0; j < nosePart.count; ++j)
        nose = std::max(nose, std::abs(double(fitted[mesh.indices[nosePart.first+j]].position[0])));
    const int32_t shape=profileFor(*model);
    if (shape==SCMouthStandard && !(tip < -1.35 && tip > -1.9 && nose > .06 && nose < .18))
        return nullptr;
    // On these faces the nostrils are pigmentation,
    // so their separation cannot be used to estimate jaw width.
    if (!(tip < -1.12 && tip > -2.1)) return nullptr;
    const SCSnout fit=shape==SCMouthAxolotl ? SCSnout{float(tip),.51f,.46f,shape} :
        shape==SCMouthGecko ? SCSnout{float(tip),.47f,.38f,shape} :
        shape==SCMouthTurtle ? SCSnout{float(tip),.385f,.27f,shape} :
        shape==SCMouthCapybara ? SCSnout{float(tip),.446f,.279f,shape} :
        SCSnout{float(tip),float(.375 - .57 * (tip + 1.445)),float(.23 + 1.68 * (nose - .105)),shape};
    auto m = std::make_unique<SCMuzzle>();
    m->sourceCount = count;
    m->paint.reserve(headPart.count / 5 + 3000);
    m->vertices.reserve(headPart.count / 5 + 3000);
    m->indices.reserve(headPart.count + 9600);
    Cut cut{fit, fitted, *m, std::vector<uint32_t>(count, UINT32_MAX), {}};
    for (uint32_t j = 0; j < headPart.count; j += 3)
        cut.triangle(mesh.indices + headPart.first + j);
    if (cut.lining.empty())
        return nullptr;
    out->headCount = int32_t(m->indices.size());
    m->indices.insert(m->indices.end(), cut.lining.begin(), cut.lining.end());
    makeTongue(*m, fit);
    out->mouthCount = int32_t(m->indices.size()) - out->headCount;
    out->fit = fit;
    out->vertexCount = int32_t(m->vertices.size());
    out->vertices = m->vertices.data();
    out->indices = m->indices.data();
    return m.release();
}

int32_t sc_muzzle_paint(const SCMuzzle *m, const uint8_t *rgba, int32_t count, uint8_t *out, int32_t vertexCount) {
    if (!m || !rgba || !out || count != m->sourceCount || vertexCount != int32_t(m->vertices.size()))
        return 0;
    std::fill_n(out, 4 * size_t(vertexCount), uint8_t(0));
    for (size_t i = 0; i < m->paint.size(); ++i) {
        const auto &s = m->paint[i];
        if (s.a == UINT32_MAX) continue;
        for (int c = 0; c < 4; ++c) {
            const int a = rgba[4*s.a+c], b = rgba[4*s.b+c];
            out[4*i+c] = uint8_t(std::round(a + (b - a)*s.t));
        }
    }
    return 1;
}

void sc_muzzle_free(SCMuzzle *m) { delete m; }

void sc_muzzle_pose(SCSnout fit, SCPortrait *p) {
    if (!p || p->boneCount != mandible || !(fit.reach > .168f))
        return;
    auto face = p->face;
    // A long muzzle tilted upward can just clear the back of the head.
    // Taper the articulation over the last portion of the turn. Preserve
    // the side profile and the underlying expression for the next frame.
    const double vx = p->skin[head][1], vy = p->skin[head][5];
    const double facing = (vx * std::sin(p->yaw) + vy * std::cos(p->yaw)) / std::max(.0001,std::hypot(vx,vy));
    const double visible = ease(-.89,-.44,facing);
    face.jaw *= float(visible);
    face.articulation *= float(visible);
    face.joy *= float(visible);
    const double open = ease(.11, .97, face.jaw);
    const double lick = std::clamp(-double(face.articulation), 0., 1.) * ease(.47, .74, face.jaw);
    const double voice = ease(.04, .47, face.articulation);
    const double pant = ease(.30, .62, face.jaw) * (1 - voice);
    const double call = ease(.49, .88, face.jaw) * voice;
    const double drop = ease(.47, .86, face.jaw) * (1 - voice);
    const double jawRange=fit.profile==SCMouthTurtle ? .115 : fit.profile==SCMouthAxolotl ? .100 :
                          fit.profile==SCMouthGecko ? .129 : fit.profile==SCMouthCapybara ? .134 : .168;
    const double angle = std::asin(jawRange * open / fit.reach);
    const auto joint = [&](int bone, V3 at, double co, double si) {
        for (int i = 0; i < 3; ++i) {
            const auto *h = p->skin[head] + i * 4;
            auto *row = p->skin[bone] + i * 4;
            row[0] = h[0];
            row[1] = float(h[1]*co + h[2]*si);
            row[2] = float(h[2]*co - h[1]*si);
            row[3] = float(h[0]*at.x + h[1]*at.y + h[2]*at.z + h[3]);
        }
    };
    const double pivot = fit.tipY + fit.reach, high = fit.profile?lipHeight(fit,0)-.037:1.147;
    const auto hinge = [&](int bone, double radians) {
        const double c = std::cos(radians), s = std::sin(radians);
        joint(bone, {0, pivot * (1 - c) + high * s, high * (1 - c) - pivot * s}, c, s);
    };
    hinge(mandible, angle);
    hinge(corner, angle * (1 - .87 * voice));
    const double lifted = (.18 * face.joy + .82 * ease(.17, .76, face.jaw)) * (1 - .62 * voice);
    joint(cheek, {0, .011 * lifted, (fit.profile?.016:.047) * lifted}, 1, 0);
    // Keep the tongue behind the sculpted lip. Only the gecko
    // has a quick, narrow tongue extension during the explicit lick.
    if (fit.profile) {
        const double flick=fit.profile==SCMouthGecko ? lick : 0.;
        const double z=lipHeight(fit,0.);
        for (int i=tongue;i<=last;++i) {
            const double t=double(i-tongue)/(last-tongue);
            joint(i,{0.,fit.tipY+.256-(.145+.055*open+.19*flick)*t,
                     z-.027-(.021+.032*t)*open+.092*t*t*flick},1.,0.);
        }
        p->boneCount=SCBoneLimit;
        return;
    }

    // The back stays inside. A pant spills over the chin, a call pulls
    // back behind the teeth line and a lick scoops forward and up.
    const double y = fit.tipY, z = 1.184;
    const V3 a{0, y + .307, z - .047 * open};
    const V3 b{0, y + .263 - .195 * pant - .055 * call, z - .071 * open};
    const double sway = -.07 * std::clamp(double(p->skin[head][8]), -.48, .48) * drop;
    const V3 c1{.008 * pant + .31 * sway, y + .242 - .312 * pant - .127 * call - .060 * lick,
                z - .109 * open - .040 * drop - .021 * call};
    const V3 end{.015 * pant + sway + .035 * lick, y + .202 - .256 * pant - .166 * call - .057 * lick,
                 z - .098 * open - .155 * drop - .033 * call + .335 * lick};
    for (int i = tongue; i <= last; ++i) {
        const double t = double(i - tongue) / (last - tongue), v = 1 - t;
        const V3 at = a * (v*v*v) + b * (3*v*v*t) + c1 * (3*v*t*t) + end * (t*t*t);
        V3 delta = (b-a)*(v*v) + (c1-b)*(2*v*t) + (end-c1)*(t*t);
        delta.x = 0;
        const V3 along = unit(delta);
        joint(i, at, -along.y, -along.z);
    }
    p->boneCount = SCBoneLimit;
}
