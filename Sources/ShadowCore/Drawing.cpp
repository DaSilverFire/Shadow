// Fitted hand tools for the drawing companion. All points are in rest space.
// A single weight on the skull keeps the grip rigid as the pet looks around.
#include "Model.hpp"

struct SCArtKit {
    std::vector<SCVertex> vertices;
    std::vector<uint32_t> indices;
};

namespace {
using namespace shadow;
constexpr uint8_t head = 5;
constexpr double tau = 6.283185307179586;
using RGB = uint32_t;

V3 unit(V3 v) { return v * (1 / length(v)); }

// Intersect the centre of the lip line with the fitted cheek triangles. The
// shortened pug nose and a long dachshund muzzle differ by several grip widths.
bool grip(const SCModel &model, const SCVertex *points, V3 &at) {
    const auto &mesh = model.mesh;
    if (mesh.boneCount < head + 1 || mesh.partCount < 3) return false;
    const auto &part = mesh.parts[2];
    if (!part.count || part.count % 3) return false;
    const double z = model.dog ? 1.184 : model.species == SCSpeciesRabbit ? 1.212 : 1.174;
    const auto point = [&](uint32_t i) {
        const float *p = points[mesh.indices[part.first+i]].position;
        return V3{p[0], p[1], p[2]};
    };
    double y = 0;
    for (uint32_t i=0; i<part.count; i+=3) {
        const V3 a = point(i), b = point(i+1), c = point(i+2);
        if (std::min({a.x,b.x,c.x}) > 1.e-6 || std::max({a.x,b.x,c.x}) < -1.e-6 ||
            std::min({a.z,b.z,c.z}) > z || std::max({a.z,b.z,c.z}) < z) continue;
        const V3 e = b-a, f = c-a;
        const double det = e.x*f.z - e.z*f.x;
        if (std::abs(det) < 1.e-12) continue;
        const double u = (-a.x*f.z - (z-a.z)*f.x) / det;
        const double v = (e.x*(z-a.z) + e.z*a.x) / det;
        if (u >= -1.e-4 && v >= -1.e-4 && u+v <= 1.0001)
            y = std::min(y, a.y + e.y*u + f.y*v);
    }
    if (!(y < -.95 && y > -2.1)) return false;
    at = {0, y - (model.species == SCSpeciesCat ? .031 : .013), z};
    return true;
}

struct Ring {
    double along, radius;
    RGB paint;
    double lift = 0;
    double wave = 0;
};

struct Lathe {
    SCArtKit &mesh;
    V3 origin;
    bool shortFace;
    // On a long snout, hold the tool more squarely and slightly shorter.
    // Both ends stay inside the cursor tile at full stride, even on a turn.
    const double reach = std::clamp((-origin.y-1.48)/.23,0.,1.);
    const V3 axis = unit({1,-.127+.153*reach,shortFace ? .141 : .224});
    const V3 shaft = axis*(1-.074*reach);
    const V3 side = unit(cross({0,0,1},axis));
    const V3 up = cross(axis,side);

    void vertex(V3 p, V3 n, RGB paint) {
        mesh.vertices.push_back({{float(p.x),float(p.y),float(p.z)}, {float(n.x),float(n.y),float(n.z)},
                                 {float(paint >> 8),float(paint & 255)}, {head,0,0,0}, {255,0,0,0}});
    }
    // One watertight surface, including the rolled edges of the metal collar.
    // The pigment edge on the brush follows a shallow ripple around the tuft.
    template <size_t N>
    void surface(const Ring (&rows)[N], int sides) {
        mesh.vertices.reserve((N-2)*sides+2);
        mesh.indices.reserve((N-2)*sides*6);
        vertex(origin+shaft*rows[0].along,axis*-1,rows[0].paint);
        for (size_t i=1; i+1<N; ++i) {
            const Ring &row = rows[i];
            for (int j=0; j<sides; ++j) {
                const double t = tau*j/sides;
                const double ripple = .7*std::sin(3*t)+.3*std::cos(5*t);
                const auto point = [&](const Ring &r) {
                    return origin + shaft*(r.along+r.wave*ripple) + side*(r.radius*std::cos(t)) +
                           up*(r.lift+r.radius*std::sin(t));
                };
                const auto p = point(row);
                const auto around = up*std::cos(t)-side*std::sin(t);
                const auto along = unit(point(rows[i+1])-p)+unit(p-point(rows[i-1]));
                vertex(p,unit(cross(around,along)),row.paint);
            }
        }
        const auto last = uint32_t(mesh.vertices.size());
        vertex(origin+shaft*rows[N-1].along+up*rows[N-1].lift,axis,rows[N-1].paint);
        for (int j=0; j<sides; ++j) {
            uint32_t a = 1+j, b = 1+(j+1)%sides;
            mesh.indices.insert(mesh.indices.end(), {0,b,a});
            for (size_t i=1; i+2<N; ++i) {
                const uint32_t c = a+sides, d = b+sides;
                mesh.indices.insert(mesh.indices.end(), {a,b,d, a,d,c});
                a = c;
                b = d;
            }
            mesh.indices.insert(mesh.indices.end(), {a,b,last});
        }
    }

    void brush() {
        constexpr RGB coral = 0xf55237, plum = 0xa22b42, gold = 0xffc751, white = 0xfff6d0;
        constexpr RGB nickel = 0xc8dfe6, shadow = 0x516481, light = 0xe7ffff;
        constexpr RGB base = 0x703431, sable = 0xc87534, wet = 0x008b96, teal = 0x17e1c9;
        const Ring profile[] = {
            {-.846,0,plum}, {-.837,.030,plum}, {-.816,.044,coral}, {-.778,.048,coral},
            {-.731,.048,coral}, {-.729,.048,white}, {-.698,.048,white}, {-.696,.048,plum},
            {-.679,.048,plum}, {-.677,.048,gold}, {-.649,.048,gold}, {-.647,.048,coral},
            {0,.049,coral}, {.357,.058,coral}, {.366,.059,plum}, {.370,.065,gold},
            {.385,.070,gold}, {.401,.070,white}, {.407,.064,shadow}, {.419,.064,shadow},
            {.425,.070,nickel}, {.443,.073,light}, {.450,.068,shadow}, {.462,.068,nickel},
            {.552,.078,nickel}, {.555,.081,light}, {.572,.082,light}, {.577,.077,shadow},
            {.583,.072,base}, {.635,.088,base}, {.736,.110,sable,.003},
            {.777,.111,sable,.006,.024}, {.780,.112,wet,.006,.024},
            {.843,.105,teal,.013}, {.911,.082,teal,.024}, {.984,.046,teal,.047},
            {1.036,.022,0x6ef8d5,.076}, {1.054,.012,0x6ef8d5,.090}, {1.061,0,teal,.099}
        };
        surface(profile,16);
    }

    void pencil() {
        constexpr RGB pink = 0xff8295, rose = 0xcb4162, tin = 0xd4f5f7, slate = 0x566985;
        constexpr RGB gold = 0xffbb14, amber = 0xf28518, wood = 0xffd398, lead = 0x262039;
        Ring profile[] = {
            {-.855,0,pink}, {-.851,.047,pink}, {-.840,.062,pink}, {-.826,.068,pink},
            {-.712,.068,pink}, {-.705,.068,rose}, {-.700,.073,slate}, {-.692,.076,tin},
            {-.669,.076,tin}, {-.664,.072,slate}, {-.648,.072,slate}, {-.643,.075,tin},
            {-.574,.075,tin}, {-.570,.072,slate}, {-.556,.072,slate}, {-.551,.076,tin},
            {-.529,.076,tin}, {-.521,.071,slate}, {-.518,.066,amber}, {-.485,.066,amber},
            {-.483,.066,gold}, {.637,.066,gold,.0,.011}, {.640,.066,wood,.0,.011},
            {.815,.029,wood}, {.819,.029,lead}, {.900,.012,lead}, {.910,0,lead}
        };
        // The longest snouts swing farther on the listening head tilt.
        // Shorten only the pink eraser. Its crimp and the grip stay put.
        if (origin.y < -1.70)
            for (int i=0; i<4; ++i) profile[i].along += .022;
        surface(profile,6);
    }
};
} // namespace

SCArtKit *sc_art_make(const SCModel *model, int32_t tool, const SCVertex *fitted, int32_t count, SCMemeMesh *out) {
    if (!out) return nullptr;
    *out = {};
    if (!model || !fitted || count != model->mesh.vertexCount ||
        (tool != SCArtBrush && tool != SCArtPencil)) return nullptr;
    shadow::V3 at;
    if (!grip(*model, fitted, at)) return nullptr;
    auto kit = std::make_unique<SCArtKit>();
    Lathe shape{*kit, at, !model->dog};
    if (tool == SCArtBrush) shape.brush();
    else shape.pencil();
    out->fit.kind = tool;
    out->fit.tipY = float(at.y);
    out->vertices = kit->vertices.data();
    out->indices = kit->indices.data();
    out->vertexCount = int32_t(kit->vertices.size());
    out->indexCount = int32_t(kit->indices.size());
    return kit.release();
}

void sc_art_free(SCArtKit *kit) { delete kit; }
