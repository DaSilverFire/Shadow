// The shapes of hats, glasses and what is carried on the back.
// Made by script/wardrobe.py from what the Mac app has, for both to have the same. Change it there.
#include "Finish.hpp"

namespace win {
namespace {
// All of it is worked out in single precision, as on the Mac.
constexpr float round_ = float(pi);
[[maybe_unused]] float sin(float v) { return std::sin(v); }
[[maybe_unused]] float cos(float v) { return std::cos(v); }
[[maybe_unused]] float exp(float v) { return std::exp(v); }
[[maybe_unused]] float abs(float v) { return std::abs(v); }
[[maybe_unused]] float sqrt(float v) { return std::sqrt(v); }
[[maybe_unused]] float pow(float v, float e) { return std::pow(v, e); }
[[maybe_unused]] float atan2(float y, float x) { return std::atan2(y, x); }
[[maybe_unused]] float max(float a, float b) { return std::max(a, b); }
[[maybe_unused]] float min(float a, float b) { return std::min(a, b); }
Trim::Point simd_min(Trim::Point a, Trim::Point b) { return {std::min(a.x, b.x), std::min(a.y, b.y), std::min(a.z, b.z)}; }
Trim::Point simd_max(Trim::Point a, Trim::Point b) { return {std::max(a.x, b.x), std::max(a.y, b.y), std::max(a.z, b.z)}; }

struct Gear : Trim {
    void celebration(const SCMesh &mesh, bool dog, bool crown, bool band, bool year, bool cape, bool rocket, bool clock, bool bow) {
        if (!(crown || band || year || cape || rocket || clock || bow))
            return;
        SCMemeMesh extra{};
        if (auto *owner = sc_gala_make(&mesh, dog, {crown, band, year, cape, rocket, clock, bow}, &extra)) {
            const auto base = uint32_t(vertices.size());
            vertices.insert(vertices.end(), extra.vertices, extra.vertices + extra.vertexCount);
            for (int i = 0; i < extra.indexCount; ++i)
                indices.push_back(base + extra.indices[i]);
            sc_gala_free(owner);
        }
    }
    void make(const Finish &f, const SCMesh &mesh, const wstring &who, bool canine) {
        const auto tag = f.wear == Wear::bow || f.wear == Wear::scarf || (f.wear == Wear::collar && f.charm != Charm::none);
        if (!(tag || f.hat != Hat::none || f.glasses != Eyewear::none || f.back != Back::none || f.clothes == Clothes::rain || f.clothes == Clothes::sailor || f.clothes == Clothes::gala))
            return;
        // The coat is cut to a different depth for each pet. Sample the breastbone
        // directly on this mesh and bind the trim to the same joint as the fur.
        if (!(mesh.partCount > 0))
            return;
        celebration(mesh, canine, f.hat == Hat::fireworks, f.hat == Hat::sparkler, f.glasses == Eyewear::year, f.back == Back::confetti,
            f.back == Back::firework, f.wear == Wear::collar && f.charm == Charm::clock, f.clothes == Clothes::gala && f.wear == Wear::none);
        if (f.glasses != Eyewear::none && f.glasses != Eyewear::year)
            eyewear(f.glasses, mesh, canine);
        if (f.back != Back::none)
            carry(f.back, mesh);
        if (f.hat != Hat::none && f.hat != Hat::fireworks && f.hat != Hat::sparkler && mesh.partCount >= 3) {
            // Find the fur between the ears. A folded ear, a retriever's
            // rounder forehead and a dachshund all need different heights.
            const auto &skull = mesh.parts[2];
            float crown = 0;
            for (int i = 0; i < int(skull.count); i++) {
                const auto &v = mesh.vertices[int(mesh.indices[int(skull.first) + i])];
                const auto p = v.position;
                if (v.bones[0] == 5 && abs(p[0]) < 0.098f && abs(p[1] + 0.71f) < 0.118f)
                    crown = max(crown, p[2]);
            }
            if (crown > 1.6f) {
                // The wardrobe exporter translates these template checks into
                // Windows headwear geometry. A nickname never changes the fit.
                const auto lowCrown = who == L"Frankie" || who == L"Pretzel" || who == L"Schnitzel";
                millinery(f.hat, crown, lowCrown);
            }
        }
        if (f.clothes == Clothes::rain) {
            // A folded hood, anchored just behind the neck.
            loft(3, 32, 14, Ink(6), [&](float x, float y, float z) -> Point {
                return Point(0.522f * x, -0.229f + 0.285f * y, 1.218f + 0.237f * z - 0.199f * y - 0.18f * x * x);
            });
            loft(3, 30, 12, Ink(7), [&](float x, float y, float z) -> Point {
                return Point(0.448f * x, -0.118f + 0.124f * y, 1.331f + 0.104f * z - 0.143f * y - 0.198f * x * x);
            });
        }
        if (!tag && f.clothes != Clothes::sailor)
            return;
        if (f.wear == Wear::collar && f.charm == Charm::clock)
            return;
        const auto &body = mesh.parts[0];
        float y = 0;
        auto joint = -1;
        for (int i = 0; i < int(body.count); i++) {
            const auto &v = mesh.vertices[int(mesh.indices[int(body.first) + i])];
            const auto p = v.position;
            if (abs(p[0]) < 0.045f && abs(p[2] - 0.78f) < 0.033f && p[1] < y) {
                y = p[1];
                joint = v.bones[0];
            }
        }
        if (!(joint >= 0))
            return;
        const auto z = 0.774f + 0.73f * (y + 0.93f);
        if (f.clothes == Clothes::sailor && f.wear == Wear::none) {
            for (const float s : {-1.f, 1.f}) {
                loft(joint, 20, 10, Ink(5), [&](float u, float v, float d) -> Point {
                    const auto x = s * (0.08f + 0.098f * u);
                    return Point(x, y - 0.05f + 0.85f * x * x - 0.036f * d, z - 0.072f - 0.132f * u + 0.066f * v);
                });
            }
            loft(joint, 16, 8, Ink(5), [&](float u, float v, float d) -> Point {
                return Point(0.085f * u, y - 0.085f - 0.045f * d, z + 0.032f + 0.079f * v);
            });
        }
        if (!(tag))
            return;
        if (f.wear == Wear::scarf) {
            const auto mount = Mount{uint8_t(joint), Point(0, y - 0.059f, z)};
            for (const float s : {-1.f, 1.f}) {
                const float length = s < 0 ? 0.193f : 0.136f;
                const auto x = 0.105f + s * 0.076f;
                oval(mount, Ink::fabric, Point(x, 0, -length + 0.035f), Point(0.080f, 0.035f, length), {.tilt = -0.23f * s, .box = 0.54f});
                for (const float k : {-1.f, 1.f}) {
                    const auto h = -2 * length + 0.105f + 0.021f * k;
                    oval(mount, Ink::milk, Point(x + s * 0.23f * (length - 0.073f), -0.029f, h), Point(0.078f, 0.011f, 0.011f), {.tilt = -0.23f * s,
                        .box = 0.7f});
                }
            }
            oval(mount, Ink::fabric, Point(0.098f, -0.03f, 0.015f), Point(0.13f, 0.078f, 0.108f), {.tilt = 0.49f, .box = 0.66f});
        } else if (f.wear == Wear::bow) {
            // A pair of pinched silk loops and a separate rounded knot.
            for (const float sign : {-1.f, 1.f}) {
                loft(joint, 28, 12, Ink::fabric, [&](float u, float v, float depth) -> Point {
                    const auto x = sign * (0.151f + 0.165f * u);
                    return Point(x, y - 0.067f + 0.84f * x * x - 0.073f * depth, z + 0.018f * u + v * (0.144f + 0.075f * u));
                });
            }
            loft(joint, 24, 12, Ink::fabric, [&](float u, float v, float d) -> Point {
                return Point(u * 0.084f, y - 0.108f - d * 0.079f, z + v * 0.091f);
            });
        } else if (f.charm == Charm::bell) {
            const auto mount = Mount{uint8_t(joint), Point(0, y - 0.072f, z - 0.155f)};
            loop(mount, Ink::gold, 0.019f, 20, false, [&](float a) -> Point { return Point(0.047f * cos(a), 0.01f, 0.135f + 0.058f * sin(a)); });
            bead(mount, Ink::gold, Point(0), 0.124f, 22);
            oval(mount, Ink::wheat, Point(0), Point(0.133f, 0.133f, 0.022f), {.steps = 22});
            bead(mount, Ink::cocoa, Point(0, -0.111f, -0.045f), 0.023f);
            rod(mount, Ink::cocoa, Point(0, -0.105f, -0.046f), Point(0, -0.078f, -0.098f), 0.009f);
        } else {
            // A separate little bail connects the medallion to the collar.
            loft(joint, 12, 8, Ink::gold, [&](float u, float v, float d) -> Point {
                return Point(u * 0.030f, y - 0.032f - d * 0.035f, z - 0.041f + v * 0.075f);
            });
            loft(joint, f.charm == Charm::star ? 30 : 40, 10, Ink::gold, [&](float u, float v, float d) -> Point {
                auto x = u;
                auto h = v;
                const auto r = sqrt(u * u + v * v);
                if (r > 0.00001f) {
                    const auto a = atan2(v, u) - round_ / 2;
                    if (f.charm == Charm::star) {
                        const auto spoke = 0.91f + 0.28f * cos(5 * a) + 0.092f * cos(10 * a);
                        x *= spoke;
                        h *= spoke;
                    } else if (f.charm == Charm::heart) {
                        const auto v = sin(a);
                        x = -r * v * v * v;
                        h = r * (13 * cos(a) - 5 * cos(2 * a) - 2 * cos(3 * a) - cos(4 * a)) / 16;
                    }
                }
                return Point(x * 0.114f, y - 0.062f - d * 0.045f, z - 0.164f + h * 0.114f);
            });
        }
    }
    /// The scalp and hat share the Head joint. All parts are closed volumes,
    /// so a brim is still visible from below during a roll.
    void millinery(Hat type, float height, bool small_) {
        const float scale = small_ ? 0.91f : 1;
        const float tilt = type == Hat::crown || type == Hat::top ? 0.15f : -0.07f;
        const float fore = type == Hat::cap || type == Hat::beanie ? -0.845f : -0.766f;
        const auto base = Point(0, fore, height - (type == Hat::cap || type == Hat::beanie ? 0.117f : 0.064f));
        const auto at = [&](float x, float y, float z) -> Point {
            const auto c = cos(tilt);
            const auto s = sin(tilt);
            return base + scale * Point(x * c + z * s, y - 0.115f * z, z * c - x * s + 0.115f * y);
        };
        const auto round = [&](float t, float power) -> float {
            return t < 0 ? -pow(-t, power) : pow(t, power);
        };
        switch (type) {
        case Hat::none:
            break;
        case Hat::beanie:
            loft(5, 40, 16, Ink(2), [&](float x, float y, float z) -> Point {
                const auto ribs = 1 + 0.018f * cos(16 * atan2(y, x));
                return at(0.416f * x * ribs, 0.374f * y * ribs, 0.083f + 0.312f * z);
            });
            loft(5, 40, 14, Ink(3), [&](float x, float y, float z) -> Point {
                const auto r = 1 + 0.024f * cos(20 * atan2(y, x));
                return at(0.461f * x * r, 0.42f * y * r, 0.055f + 0.102f * round(z, 0.61f));
            });
            loft(5, 24, 12, Ink(4), [&](float x, float y, float z) -> Point {
                const auto r = 0.116f + 0.006f * cos(8 * atan2(y, x)) * cos(6 * z);
                return at(-0.024f + r * x, 0.015f + r * y, 0.446f + r * z);
            });
            break;
        case Hat::cap:
            loft(5, 38, 16, Ink(2), [&](float x, float y, float z) -> Point { return at(0.417f * x, 0.392f * y, 0.031f + 0.276f * z); });
            loft(5, 36, 12, Ink(3), [&](float x, float y, float z) -> Point {
                return at(0.424f * x, -0.332f + 0.288f * y, 0.039f + 0.033f * z - 0.072f * x * x - 0.02f * y);
            });
            loft(5, 16, 8, Ink(3), [&](float x, float y, float z) -> Point { return at(0.063f * x, 0.061f * y, 0.299f + 0.037f * z); });
            loft(5, 24, 10, Ink(4), [&](float x, float y, float z) -> Point {
                return at(0.079f * x, -0.322f - 0.018f * z + 0.052f * y, 0.169f + 0.073f * y);
            });
            break;
        case Hat::top:
            loft(5, 36, 10, Ink(3), [&](float x, float y, float z) -> Point { return at(0.388f * x, 0.365f * y, 0.021f + 0.046f * z); });
            loft(5, 36, 24, Ink(2), [&](float x, float y, float z) -> Point {
                const auto radius = 0.232f + 0.051f * z;
                const auto r = radius * pow(max(0.015f, 1 - z * z), -0.405f);
                return at(r * x, r * y, 0.21f + 0.217f * round(z, 0.61f));
            });
            loft(5, 32, 12, Ink(5), [&](float x, float y, float z) -> Point { return at(0.257f * x, 0.257f * y, 0.109f + 0.065f * round(z, 0.54f)); });
            loft(5, 16, 8, Ink(1), [&](float x, float y, float z) -> Point { return at(0.046f * x, -0.259f - 0.019f * z, 0.106f + 0.046f * y); });
            break;
        case Hat::crown:
            loft(5, 60, 24, Ink(2), [&](float x, float y, float z) -> Point {
                const auto angle = atan2(y, x) + round_ / 2;
                const auto tooth = pow(max(0, (1 + cos(5 * angle)) * 0.5f), 1.7f);
                const auto r = (0.254f + 0.058f * z) * pow(max(0.016f, 1 - z * z), -0.372f);
                const auto h = 0.141f + 0.169f * z + 0.145f * tooth * max(0, 1 - abs(z - 0.72f) * 3.55f);
                return at(r * x, r * y, h);
            });
            loft(5, 32, 10, Ink(1), [&](float x, float y, float z) -> Point { return at(0.264f * x, 0.258f * y, 0.049f + 0.063f * z); });
            for (int i = 0; i < 5; i++) {
                const auto a = float(i) * 2 * round_ / 5;
                loft(5, 14, 8, Ink(4), [&](float x, float y, float z) -> Point {
                    return at(0.273f * sin(a) + 0.048f * x, -0.273f * cos(a) + 0.048f * y, 0.382f + 0.048f * z);
                });
            }
            loft(5, 16, 10, Ink(5), [&](float x, float y, float z) -> Point { return at(0.072f * x, -0.265f - 0.035f * z, 0.182f + 0.092f * y); });
            break;
        case Hat::sprout:
            loft(5, 14, 12, Ink(3), [&](float x, float y, float z) -> Point { return at(0.04f * x + 0.035f * z * z, 0.04f * y, 0.136f + 0.217f * z); });
            for (const float side : {-1.f, 1.f}) {
                loft(5, 30, 14, Ink(side > 0 ? 2 : 8), [&](float x, float y, float z) -> Point {
                    const auto u = 0.5f + 0.5f * side * x;
                    return at(side * 0.447f * u, 0.135f * y, 0.276f + 0.151f * u + 0.07f * sin(round_ * u) + 0.044f * z - 0.054f * y * y);
                });
            }
            break;
        default:
            headdress(type, height, scale);
            break;
        }
    }
    /// Fit each pair from the real eye surfaces. The eye bones blink, so
    /// the frames attach to Head instead. The bridge arches over the muzzle.
    void eyewear(Eyewear type, const SCMesh &mesh, bool dog) {
        auto low = Point(9);
        auto high = Point(-9);
        for (int i = 0; i < int(mesh.partCount); i++) {
            const auto &part = mesh.parts[i];
            const auto &paint = mesh.paints[int(part.paint)];
            if (!(paint.kind == SCPaintByMap && paint.picture == 1))
                continue;
            for (int j = 0; j < int(part.count); j++) {
                const auto &v = mesh.vertices[int(mesh.indices[int(part.first) + j])];
                const auto p = v.position;
                if (!(v.bones[0] == 8 && p[0] > 0))
                    continue;
                low = simd_min(low, Point(p[0], p[1], p[2]));
                high = simd_max(high, Point(p[0], p[1], p[2]));
            }
        }
        if (!(low.x < high.x))
            return;
        const auto eyes = (low + high) * 0.5f;
        if (type == Eyewear::rudolf) {
            auto nose = Point(0, -1.255f, 1.309f);
            if (dog && mesh.partCount > 3) {
                const auto &snout = mesh.parts[3];
                for (int j = 0; j < int(snout.count); j++) {
                    const auto &p = mesh.vertices[int(mesh.indices[int(snout.first) + j])].position;
                    if (p[1] < nose.y)
                        nose = Point(0, p[1], p[2]);
                }
            }
            const auto mount = Mount{5, nose};
            const float r = dog ? 0.136f : 0.092f;
            oval(mount, Ink::frame, Point(0), Point(r * 1.12f, r * 0.82f, r), {.steps = 24});
            oval(mount, Ink::milk, Point(-0.32f * r, -0.707f * r, 0.35f * r), Point(0.24f * r, 0.09f * r, 0.124f * r), {.tilt = -0.41f});
            return;
        }
        const auto m = Mount{5, Point(0, low.y - 0.055f, eyes.z + (dog ? 0.035f : 0.012f))};
        const auto x = eyes.x;
        const auto rx = dog ? float(0.187f) : 0.211f;
        const auto ry = rx * (type == Eyewear::shades || type == Eyewear::arcade ? 0.75f : dog ? 0.87f : 0.96f);
        const float width = type == Eyewear::monocle ? 0.017f : type == Eyewear::goggles ? 0.042f : 0.024f;
        const auto filled = type == Eyewear::shades || type == Eyewear::arcade || type == Eyewear::aviator;
        for (const float s : {-1.f, 1.f}) {
            if (type == Eyewear::monocle && s > 0)
                continue;
            const auto center = Point(s * x, 0, 0);
            const auto rim = [&](float a) -> Point {
                const auto c = cos(a);
                const auto h = sin(a);
                auto u = c;
                auto v = h;
                switch (type) {
                case Eyewear::scholar: case Eyewear::arcade: case Eyewear::shades: case Eyewear::goggles: {
                    const float corner = type == Eyewear::arcade ? 0.20f : type == Eyewear::shades ? 0.52f : 0.66f;
                    u = raised(c, corner);
                    v = raised(h, corner);
                    if (type == Eyewear::shades)
                        u *= 1 + 0.11f * v;
                    break;
                }
                case Eyewear::star: {
                    const auto r = 0.97f + 0.19f * sin(5 * a);
                    u *= r;
                    v *= r;
                    break;
                }
                case Eyewear::sugar: {
                    const float radius = 1.015f + 0.048f * cos(12 * a);
                    u *= radius;
                    v *= radius;
                    break;
                }
                case Eyewear::wings: {
                    const auto tip = pow(max(0, 0.87f * s * c + 0.489f * h), 6);
                    u += 0.235f * s * tip;
                    v = 0.897f * h + 0.155f * tip;
                    break;
                }
                case Eyewear::remix:
                    u = raised(c, 0.42f);
                    v = raised(h, 0.49f) * 0.838f + 0.135f * s * c;
                    break;
                case Eyewear::vine:
                    u = 1.052f * c;
                    v = 0.906f * h + 0.115f * s * c;
                    break;
                case Eyewear::astral: {
                    const float radius = 1.02f + 0.047f * cos(6 * a);
                    u *= radius;
                    v *= radius;
                    break;
                }
                case Eyewear::peak:
                    u = raised(c, 0.61f) * (1 + 0.09f * h);
                    v = raised(h, 0.72f) * 0.893f - 0.081f * s * c;
                    break;
                case Eyewear::flower: {
                    const auto r = 1.02f + 0.094f * cos(8 * a);
                    u *= r;
                    v *= r;
                    break;
                }
                case Eyewear::love: {
                    const auto t = a - round_ / 2;
                    const auto arc = 13 * h - 5 * cos(2 * t) - 2 * cos(3 * t) - cos(4 * t);
                    u = 1.045f * c * (0.14f + 0.86f * c * c);
                    v = 0.164f + arc * 0.067f;
                    break;
                }
                case Eyewear::aviator:
                    v -= 0.18f * s * c - 0.09f * cos(2 * a);
                    break;
                case Eyewear::cat: {
                    const auto wing = 0.31f * pow(max(0, s * c * 0.79f + h * 0.61f), 11);
                    u += s * wing;
                    v += wing;
                    break;
                }
                default:
                    break;
                }
                return center + Point(rx * u, s * 0.051f * u, ry * v);
            };
            loop(m, Ink::frame, width, 64, false, rim);
            const auto wing = rim(s > 0 ? 0.53f : round_ - 0.53f);
            switch (type) {
            case Eyewear::sugar:
                for (int i = 0; i < 6; i++) {
                    const auto a = float(i) * round_ / 3;
                    bead(m, (i % 2 == 0) ? Ink::milk : Ink::rose, rim(a) + Point(0, -0.021f, 0), 0.020f, 10);
                }
                break;
            case Eyewear::wings:
                for (int i = 0; i < 3; i++) {
                    const auto t = float(i);
                    const auto p = wing + Point(s * (0.067f - 0.013f * t), -0.005f, 0.057f - 0.049f * t);
                    oval(m, i == 2 ? Ink::gold : Ink::milk, p, Point(0.103f - 0.016f * t, 0.027f, 0.025f), {.tilt = -0.44f * s, .steps = 14});
                }
                bead(m, Ink::gold, wing + Point(0, -0.04f, 0), 0.041f);
                break;
            case Eyewear::remix:
                for (int i = 0; i < 3; i++) {
                    const auto t = float(i);
                    const auto p = wing + Point(0.028f * t * s, -0.019f, -0.03f);
                    const float span = i == 1 ? 0.083f : 0.044f;
                    rod(m, i == 1 ? Ink::gold : Ink::sky, p - Point(0, 0, span), p + Point(0, 0, span), 0.014f);
                }
                break;
            case Eyewear::vine:
                oval(m, Ink::leaf, wing + Point(0.054f * s, 0, 0.063f), Point(0.042f, 0.024f, 0.1f), {.tilt = 0.78f * s});
                oval(m, Ink::frame, wing + Point(0.074f * s, 0.01f, -0.007f), Point(0.085f, 0.028f, 0.039f), {.tilt = -0.16f * s});
                bead(m, Ink::red, wing + Point(0, -0.024f, 0), 0.046f);
                break;
            case Eyewear::astral:
                pin(m, Ink::gold, wing + Point(0, -0.029f, 0), 0.082f);
                bead(m, Ink::milk, rim(s > 0 ? 0.94f : round_ - 0.94f), 0.026f);
                break;
            case Eyewear::peak:
                for (int i = 0; i < 3; i++) {
                    const auto t = float(i);
                    const float a = 1.57f + s * (t - 1) * 0.384f;
                    const auto v = rim(a);
                    const float peak = i == 1 ? 0.071f : 0.049f;
                    rod(m, Ink::milk, v - Point(0.043f, 0, 0), v + Point(0, 0, peak), 0.014f);
                    rod(m, Ink::milk, v + Point(0, 0, peak), v + Point(0.043f, 0, 0), 0.014f);
                }
                break;
            default:
                break;
            }
            if (type == Eyewear::candy) {
                for (int i = 0; i < 12; i++) {
                    const auto a = float(i) * round_ / 6;
                    rod(m, Ink::milk, rim(a - 0.086f), rim(a + 0.086f), width + 0.003f);
                }
            } else if (type == Eyewear::lights) {
                for (int i = 0; i < 9; i++) {
                    const auto a = float(i) * 2 * round_ / 9;
                    bead(m, std::array{Ink::gold, Ink::sky, Ink::red}[i%3], rim(a), 0.036f, 10);
                }
            } else if (type == Eyewear::holly || type == Eyewear::ice || type == Eyewear::snowball) {
                const auto point = rim(s > 0 ? 0.64f : round_ - 0.64f);
                if (type == Eyewear::holly) {
                    holly(m, point, 0.55f);
                } else if (type == Eyewear::ice) {
                    for (int k = 0; k < 3; k++) {
                        const auto a = float(k) * round_ / 3;
                        const auto bar = Point(0.078f * cos(a), 0, 0.078f * sin(a));
                        rod(m, Ink::milk, point - bar, point + bar, 0.012f);
                    }
                } else {
                    for (int i = 0; i < 7; i++)
                        bead(m, Ink::milk, rim(float(i) * round_ / 6), (i % 2 == 0) ? 0.050f : 0.044f);
                }
            }
            if (filled) {
                loft(5, 64, 10, Ink::lens, [&](float u, float v, float w) -> Point {
                    const auto a = atan2(v, u);
                    const auto q = center + (rim(a) - center) * sqrt(u * u + v * v);
                    return m.point(q - Point(0, w * 0.029f, 0));
                });
                if (type == Eyewear::arcade) {
                    for (int i = 0; i <= 2; i++) {
                        const auto p = center + Point(-0.101f + float(i) * 0.048f, -0.053f, 0.060f - float(i) * 0.047f);
                        oval(m, Ink::white, p, Point(0.025f, 0.009f, 0.024f), {.box = 0.25f, .steps = 12});
                    }
                } else {
                    rod(m, Ink::sky, center + Point(-0.09f, -0.052f, 0.056f), center + Point(-0.039f, -0.052f, 0.102f), 0.012f);
                }
            }
            if (type == Eyewear::monocle) {
                for (int j = 0; j <= 7; j++) {
                    const auto q = float(j) / 7;
                    bead(m, Ink::frame, Point(-x - rx + 0.044f * q, 0.070f + 0.15f * q * q, -0.03f - 0.28f * q), 0.021f, 10);
                }
            } else {
                const auto outside = rim(s > 0 ? 0 : round_);
                rod(m, Ink::hinge, outside, Point(s * 0.555f, 0.418f, -0.030f), width * 0.85f);
                bead(m, type == Eyewear::goggles ? Ink::gold : Ink::shine, outside, width * 1.24f);
                const float angle = type == Eyewear::love ? 0 : 0.19f;
                const auto inner = rim(s > 0 ? round_ - angle : angle);
                rod(m, Ink::frame, inner, Point(0, -0.070f, 0.088f), width * 0.93f);
            }
        }
    }
    void headdress(Hat type, float height, float scale) {
        float tilt;
        switch (type) {
        case Hat::beret: case Hat::wizard: case Hat::party: case Hat::sailor:
            tilt = -0.194f;
            break;
        case Hat::ribbon: case Hat::night:
            tilt = 0.19f;
            break;
        default:
            tilt = -0.035f;
            break;
        }
        const auto lower = type == Hat::frog || type == Hat::propeller || type == Hat::berry || type == Hat::beret;
        const auto m = Mount{5, Point(0, lower ? -0.841f : -0.787f, height - (lower ? 0.109f : 0.056f)), scale, tilt, 0.137f};
        const std::array<float, 2> sides{-1, 1};
        switch (type) {
        case Hat::beret:
            oval(m, Ink::brim, Point(0, 0, 0.046f), Point(0.36f, 0.333f, 0.104f), {.box = 0.55f, .steps = 28});
            oval(m, Ink::hat, Point(0.02f, -0.022f, 0.173f), Point(0.467f, 0.414f, 0.163f), {.tilt = 0.078f, .steps = 32});
            rod(m, Ink::brim, Point(0.026f, 0, 0.323f), Point(0.042f, 0, 0.391f), 0.029f);
            pin(m, Ink::gold, Point(-0.179f, -0.398f, 0.182f), 0.069f);
            break;
        case Hat::wizard: case Hat::party: case Hat::night: {
            const auto night = type == Hat::night;
            if (type == Hat::wizard) {
                loft(5, 48, 14, Ink::brim, [&](float x, float y, float z) -> Point {
                    return m.point(Point(0.474f * x, 0.442f * y, 0.045f * z + 0.048f * x * x - 0.015f * y));
                });
            }
            // Rounded cone. Bend the top as the fabric narrows.
            const float bend = type == Hat::party ? 0 : night ? 0.36f : -0.174f;
            loft(5, 36, 26, Ink::hat, [&](float x, float y, float z) -> Point {
                const auto t = (1 + z) * 0.5f;
                const auto width = (0.32f - 0.28f * t) * pow(max(0.0001f, 1 - z * z), -0.40f);
                const auto end = t * t * t;
                const auto h = 0.635f * t - (night ? 0.25f : 0) * end * t - 0.046f;
                return m.point(Point(x * width + bend * end, y * width, h));
            });
            oval(m, night ? Ink::milk : Ink::gold, Point(0, 0, 0.058f), Point(0.314f, 0.311f, 0.065f), {.box = 0.47f, .steps = 32});
            if (type == Hat::wizard) {
                pin(m, Ink::gold, Point(-0.036f, -0.197f, 0.259f), 0.111f);
                pin(m, Ink::milk, Point(0.034f, -0.078f, 0.366f), 0.033f);
            } else {
                bead(m, night ? Ink::milk : Ink::red, Point(bend, 0, night ? 0.337f : 0.602f), 0.092f, 20);
                for (int i = 0; i < 10; i++) {
                    const auto a = float(i) * round_ * 0.4f;
                    const float t = i < 5 ? 0.364f : 0.629f;
                    const float r = i < 5 ? 0.203f : 0.133f;
                    const auto p = Point(r * sin(a) + bend * t * t * t, -r * cos(a), t * 0.62f - 0.035f - (night ? 0.25f * t * t * t * t : 0));
                    bead(m, night ? Ink::milk : (i % 2 == 0) ? Ink::rose : Ink::gold, p, 0.033f, 10);
                }
            }
            break;
        }
        case Hat::mushroom:
            oval(m, Ink::milk, Point(0, 0, 0.06f), Point(0.296f, 0.273f, 0.176f), {.steps = 28});
            loft(5, 40, 20, Ink::hat, [&](float x, float y, float z) -> Point {
                const auto h = 0.167f + (z < 0 ? 0.086f : 0.285f) * z;
                return m.point(Point(0.46f * x, 0.442f * y, h));
            });
            for (int i = 0; i < 7; i++) {
                const auto a = float(i) * 2 * round_ / 7;
                const float h = (i % 2 == 0) ? 0.276f : 0.319f;
                const float r = (i % 2 == 0) ? 0.4f : 0.357f;
                oval(m, Ink::milk, Point(r * cos(a), r * sin(a), h), Point(0.09f, 0.083f, 0.042f), {.tilt = 0.894f, .yaw = a, .steps = 16});
            }
            oval(m, Ink::milk, Point(0, 0, 0.444f), Point(0.118f, 0.118f, 0.023f));
            break;
        case Hat::daisy:
            // Face the blossom towards the viewer, with the stem tucked into the fur.
            for (const float s : sides)
                oval(m, Ink::leaf, Point(s * 0.206f, 0.07f, 0.113f), Point(0.272f, 0.109f, 0.052f), {.tilt = -s * 0.39f});
            for (int i = 0; i < 9; i++) {
                const auto a = float(i) * 2 * round_ / 9;
                const auto p = Point(0.241f * cos(a), 0.064f * sin(a) - 0.072f, 0.28f + 0.209f * sin(a));
                oval(m, Ink::hat, p, Point(0.158f, 0.056f, 0.093f), {.tilt = -a});
            }
            oval(m, Ink::gold, Point(0, -0.158f, 0.271f), Point(0.16f, 0.095f, 0.155f), {.steps = 22});
            oval(m, Ink::wheat, Point(-0.042f, -0.243f, 0.322f), Point(0.046f, 0.015f, 0.026f), {.tilt = -0.31f});
            break;
        case Hat::frog: case Hat::propeller: case Hat::berry:
            oval(m, Ink::hat, Point(0, 0, 0.079f), Point(0.418f, 0.383f, 0.294f), {.steps = 32});
            oval(m, Ink::brim, Point(0, 0, 0.043f), Point(0.431f, 0.412f, 0.072f), {.box = 0.69f, .steps = 32});
            if (type == Hat::frog) {
                for (const float s : sides) {
                    bead(m, Ink::hat, Point(0.209f * s, -0.105f, 0.324f), 0.131f, 22);
                    bead(m, Ink::milk, Point(0.209f * s, -0.200f, 0.344f), 0.093f);
                    bead(m, Ink::dark, Point(0.209f * s, -0.265f, 0.346f), 0.058f);
                    bead(m, Ink::white, Point(0.209f * s - 0.015f, -0.314f, 0.364f), 0.016f, 10);
                    oval(m, Ink::rose, Point(0.212f * s, -0.317f, 0.165f), Point(0.057f, 0.022f, 0.032f));
                    rod(m, Ink::dark, Point(0, -0.37f, 0.161f), Point(0.064f * s, -0.368f, 0.184f), 0.012f);
                }
            } else if (type == Hat::propeller) {
                rod(m, Ink::brim, Point(0, 0, 0.303f), Point(0, 0, 0.487f), 0.036f);
                for (const float s : sides)
                    oval(m, s < 0 ? Ink::navy : Ink::red, Point(0.192f * s, 0, 0.47f), Point(0.208f, 0.086f, 0.033f), {.tilt = -0.13f});
                bead(m, Ink::red, Point(0, 0, 0.496f), 0.060f);
                oval(m, Ink::navy, Point(0, -0.305f, 0.023f), Point(0.372f, 0.250f, 0.031f));
            } else {
                for (int i = 0; i < 6; i++) {
                    const auto a = float(i) * round_ / 3;
                    oval(m, Ink::leaf, Point(0.126f * cos(a), 0.126f * sin(a), 0.351f), Point(0.171f, 0.068f, 0.034f), {.tilt = 0.31f, .yaw = a});
                }
                rod(m, Ink::leaf, Point(0, 0, 0.36f), Point(-0.044f, 0, 0.46f), 0.029f);
                for (int i = 0; i < 16; i++) {
                    const auto a = float(i) * round_ / 8;
                    const float r = (i % 2 == 0) ? 0.962f : 0.796f;
                    const float h = (i % 2 == 0) ? 0.157f : 0.25f;
                    oval(m, Ink::milk, Point(0.416f * r * cos(a), 0.383f * r * sin(a), h), Point(0.017f, 0.016f, 0.031f), {.steps = 10});
                }
            }
            break;
        case Hat::santa: case Hat::elf: case Hat::deer: case Hat::frost: case Hat::pine: case Hat::cookie:
            christmasHat(type, m);
            break;
        case Hat::orange:
            // A little mandarin sitting directly on the crown. Flatten the
            // underside against the fur and form a shallow navel at the stem.
            loft(5, 44, 28, Ink::hat, [&](float x, float y, float z) -> Point {
                const auto radius = 0.331f + 0.012f * z;
                const auto dimple = 0.054f * pow(max(0, z), 16);
                const auto round = 0.302f * z + 0.026f * pow(max(0, -z), 12);
                return m.point(Point(radius * x, radius * y, 0.288f + round - dimple));
            });
            // Five sepals fan out of the dimple, the stem leans to the side.
            for (int i = 0; i < 5; i++) {
                const auto a = float(i) * 2 * round_ / 5;
                oval(m, Ink::leaf, Point(0.044f * cos(a), 0.044f * sin(a), 0.548f), Point(0.058f, 0.027f, 0.014f), {.yaw = a, .steps = 12});
            }
            rod(m, Ink::cocoa, Point(0, 0, 0.515f), Point(0.031f, 0.012f, 0.645f), 0.024f);
            bead(m, Ink::cocoa, Point(0.031f, 0.012f, 0.645f), 0.024f, 12);
            // A pointed folded leaf with a curved center rib.
            loft(5, 22, 16, Ink::leaf, [&](float x, float y, float z) -> Point {
                const auto wide = y * (1 - 0.68f * x * x);
                const auto bend = 0.615f + 0.033f * x + 0.066f * (1 - x * x);
                const auto ridge = bend + 0.068f * wide + 0.019f * z - 0.022f * y * y;
                return m.point(Point(0.193f + 0.193f * x, 0.067f * wide - 0.021f * z, ridge));
            });
            for (int i = 0; i < 7; i++) {
                const auto a = float(i) / 7;
                const auto b = float(i + 1) / 7;
                const auto x = 2 * a - 1;
                const auto y = 2 * b - 1;
                const auto h = 0.634f + 0.033f * x + 0.066f * (1 - x * x);
                const auto j = 0.634f + 0.033f * y + 0.066f * (1 - y * y);
                rod(m, Ink::wheat, Point(0.386f * a, -0.021f, h), Point(0.386f * b, -0.021f, j), 0.005f);
            }
            // Soft reflected marks near the stem side of the peel.
            oval(m, Ink::wheat, Point(-0.136f, -0.249f, 0.447f), Point(0.042f, 0.011f, 0.018f), {.tilt = 0.37f, .yaw = -0.43f, .steps = 14});
            bead(m, Ink::wheat, Point(-0.187f, -0.238f, 0.417f), 0.012f, 10);
            break;
        case Hat::teacup: case Hat::post: case Hat::vinyl: case Hat::tulip: case Hat::planet: case Hat::trail: {
            const auto brim = type == Hat::post || type == Hat::planet || type == Hat::trail;
            const auto base = Mount{5, m.at + Point(0, -0.076f, -0.015f), m.scale * (brim ? 0.893f : 0.962f), m.tilt, m.pitch};
            collectionHat(type, base);
            break;
        }
        default:
            festivalHat(type, m);
            break;
        }
    }
    void festivalHat(Hat type, const Mount &m) {
        const std::array<float, 2> sides{-1, 1};
        switch (type) {
        case Hat::chef:
            oval(m, Ink::hat, Point(0, 0, 0.12f), Point(0.294f, 0.28f, 0.164f), {.box = 0.44f, .steps = 32});
            oval(m, Ink::brim, Point(0, 0, 0.023f), Point(0.303f, 0.288f, 0.044f), {.box = 0.52f, .steps = 32});
            for (int i = 0; i < 6; i++) {
                const auto a = float(i) * round_ / 3;
                bead(m, Ink::hat, Point(0.194f * sin(a), 0.161f * cos(a), 0.278f), 0.181f, 20);
            }
            oval(m, Ink::hat, Point(0, 0, 0.382f), Point(0.256f, 0.222f, 0.16f), {.steps = 24});
            break;
        case Hat::cowboy:
            loft(5, 42, 16, Ink::hat, [&](float x, float y, float z) -> Point {
                return m.point(Point(0.51f * x, 0.433f * y, 0.038f * z + 0.158f * x * x * x * x - 0.023f * y * y));
            });
            loft(5, 38, 22, Ink::hat, [&](float x, float y, float z) -> Point {
                const auto r = (0.276f - 0.023f * z) * pow(max(0.015f, 1 - z * z), -0.30f);
                return m.point(Point(x * r, y * r, 0.18f + 0.181f * z - 0.071f * max(0, z) * exp(-14 * x * x)));
            });
            oval(m, Ink::cocoa, Point(0, 0, 0.108f), Point(0.292f, 0.291f, 0.058f), {.box = 0.65f, .steps = 32});
            pin(m, Ink::gold, Point(0, -0.291f, 0.127f), 0.086f);
            break;
        case Hat::pirate:
            oval(m, Ink::red, Point(0, 0, 0.047f), Point(0.359f, 0.342f, 0.111f), {.steps = 28});
            oval(m, Ink::hat, Point(0, 0, 0.135f), Point(0.333f, 0.326f, 0.236f), {.steps = 28});
            for (const float a : {0.f, 2.0944f, -2.0944f}) {
                loft(5, 36, 16, Ink::hat, [&](float x, float y, float z) -> Point {
                    const auto h = 0.194f + 0.182f * z + 0.042f * cos(6 * x);
                    const auto w = 0.442f * x;
                    const auto d = -0.308f + 0.114f * x * x + 0.061f * y;
                    return m.point(Point(w * cos(a) - d * sin(a), w * sin(a) + d * cos(a), h));
                });
            }
            oval(m, Ink::milk, Point(0, -0.371f, 0.226f), Point(0.116f, 0.026f, 0.103f));
            for (const float s : sides) {
                bead(m, Ink::dark, Point(s * 0.044f, -0.393f, 0.241f), 0.026f);
                rod(m, Ink::milk, Point(s * 0.14f, -0.342f, 0.083f), Point(-s * 0.14f, -0.341f, 0.14f), 0.018f);
            }
            break;
        case Hat::sailor:
            oval(m, Ink::navy, Point(0, 0, 0.064f), Point(0.313f, 0.311f, 0.091f), {.box = 0.45f, .steps = 30});
            oval(m, Ink::hat, Point(0, 0, 0.192f), Point(0.374f, 0.372f, 0.104f), {.box = 0.64f, .steps = 32});
            oval(m, Ink::navy, Point(0, 0, 0.304f), Point(0.068f, 0.065f, 0.045f));
            rod(m, Ink::gold, Point(0, -0.316f, 0.043f), Point(0, -0.316f, 0.151f), 0.016f);
            for (const float s : sides) {
                rod(m, Ink::gold, Point(0, -0.316f, 0.044f), Point(s * 0.063f, -0.312f, 0.078f), 0.015f);
                oval(m, Ink::navy, Point(0.076f * s, 0.314f, 0.012f), Point(0.076f, 0.156f, 0.037f), {.yaw = -s * 0.31f});
            }
            loop(m, Ink::gold, 0.012f, 20, false, [&](float a) -> Point { return Point(0.027f * cos(a), -0.326f, 0.136f + 0.027f * sin(a)); });
            break;
        case Hat::duck:
            oval(m, Ink::hat, Point(0, 0.048f, 0.157f), Point(0.269f, 0.329f, 0.182f), {.steps = 26});
            bead(m, Ink::hat, Point(0, -0.143f, 0.343f), 0.188f, 24);
            oval(m, Ink::orange, Point(0, -0.322f, 0.301f), Point(0.124f, 0.115f, 0.047f));
            for (const float s : sides) {
                bead(m, Ink::dark, Point(s * 0.094f, -0.289f, 0.365f), 0.029f);
                oval(m, Ink::highlight, Point(s * 0.222f, 0.057f, 0.152f), Point(0.068f, 0.179f, 0.099f));
            }
            oval(m, Ink::hat, Point(0, 0.316f, 0.199f), Point(0.097f, 0.112f, 0.062f));
            break;
        case Hat::hearts:
            for (const float s : sides) {
                rod(m, Ink::brim, Point(s * 0.101f, 0, -0.012f), Point(s * 0.208f, 0, 0.294f), 0.024f);
                pin(m, Ink::hat, Point(s * 0.216f, 0, 0.386f), 0.151f, true);
                oval(m, Ink::highlight, Point(0.216f * s - 0.067f, -0.04f, 0.446f), Point(0.031f, 0.016f, 0.018f), {.tilt = -0.37f});
            }
            break;
        case Hat::halo:
            loop(m, Ink::hat, 0.038f, 48, true, [&](float a) -> Point { return Point(0.394f * cos(a), 0.382f * sin(a), 0.43f + 0.049f * cos(a)); });
            loop(m, Ink::highlight, 0.013f, 48, true, [&](float a) -> Point { return Point(0.394f * cos(a), 0.382f * sin(a), 0.46f + 0.049f * cos(a)); });
            pin(m, Ink::milk, Point(0.232f, -0.31f, 0.44f), 0.072f);
            break;
        case Hat::saucer:
            oval(m, Ink::brim, Point(0, 0, 0.101f), Point(0.391f, 0.39f, 0.126f), {.steps = 30});
            oval(m, Ink::sky, Point(0, 0, 0.193f), Point(0.224f, 0.22f, 0.192f), {.steps = 26});
            oval(m, Ink::hat, Point(0, 0, 0.149f), Point(0.431f, 0.421f, 0.056f), {.steps = 32});
            oval(m, Ink::milk, Point(-0.062f, -0.179f, 0.295f), Point(0.054f, 0.018f, 0.032f), {.tilt = -0.52f});
            for (int i = 0; i < 10; i++) {
                const auto a = float(i) * round_ / 5;
                bead(m, (i % 2 == 0) ? Ink::gold : Ink::rose, Point(0.394f * sin(a), -0.392f * cos(a), 0.151f), 0.039f, 12);
            }
            break;
        case Hat::ribbon:
            for (const float s : sides) {
                loft(5, 28, 16, Ink::hat, [&](float u, float v, float w) -> Point {
                    const auto x = s * (0.17f + 0.177f * u);
                    return m.point(Point(x, 0.091f * v - 0.06f, 0.209f + 0.022f * u + (0.17f + 0.074f * u) * w));
                });
                oval(m, Ink::brim, Point(s * 0.098f, 0.025f, 0.111f), Point(0.071f, 0.049f, 0.159f), {.tilt = -0.71f * s, .box = 0.58f});
            }
            oval(m, Ink::highlight, Point(0, -0.073f, 0.211f), Point(0.087f, 0.101f, 0.103f), {.box = 0.71f});
            break;
        default:
            // Older items are cut in millinery().
            break;
        }
    }
    /// Read the height of the coat just behind the shoulder blades. The
    /// short-legged dachshund has a much lower saddle than the other pets.
    void carry(Back type, const SCMesh &mesh) {
        const auto &torso = mesh.parts[0];
        float height = 0;
        uint8_t joint = 2;
        for (int j = 0; j < int(torso.count); j++) {
            const auto &v = mesh.vertices[int(mesh.indices[int(torso.first) + j])];
            const auto p = v.position;
            if (abs(p[0]) < 0.060f && abs(p[1] - 0.157f) < 0.064f && p[2] > height) {
                height = p[2];
                joint = v.bones[0];
            }
        }
        if (!(height > 0.9f))
            return;
        const auto m = Mount{uint8_t(joint), Point(0, 0.218f, height - 0.074f)};
        const std::array<float, 2> sides{-1, 1};
        switch (type) {
        case Back::none: case Back::confetti: case Back::firework:
            break;
        case Back::pack:
            oval(m, Ink::seam, Point(0, 0, 0.079f), Point(0.358f, 0.274f, 0.151f), {.box = 0.58f, .steps = 28});
            oval(m, Ink::bag, Point(0, 0.013f, 0.179f), Point(0.344f, 0.275f, 0.166f), {.box = 0.50f, .steps = 28});
            oval(m, Ink::light, Point(0, 0.194f, 0.175f), Point(0.278f, 0.114f, 0.146f), {.box = 0.68f, .steps = 24});
            for (const float s : sides) {
                oval(m, Ink::wheat, Point(0.211f * s, 0.029f, 0.329f), Point(0.047f, 0.225f, 0.030f), {.box = 0.54f});
                oval(m, Ink::cocoa, Point(0.211f * s, 0.145f, 0.36f), Point(0.064f, 0.048f, 0.018f), {.box = 0.38f});
                oval(m, Ink::gold, Point(0.211f * s, 0.145f, 0.376f), Point(0.046f, 0.031f, 0.011f), {.box = 0.42f});
                oval(m, Ink::seam, Point(0.336f * s, 0.026f, 0.144f), Point(0.059f, 0.158f, 0.101f), {.box = 0.62f});
            }
            loop(m, Ink::cocoa, 0.024f, 24, false, [&](float a) -> Point { return Point(0.112f * cos(a), -0.175f, 0.313f + 0.098f * sin(a)); });
            break;
        case Back::angel:
            for (const float s : sides) {
                for (int i = 0; i <= 3; i++) {
                    const auto k = float(i);
                    const auto p = Point(s * (0.392f - 0.024f * k), -0.100f + 0.099f * k, 0.293f - 0.049f * k);
                    const auto r = Point(0.432f - 0.039f * k, 0.101f, 0.084f);
                    oval(m, (i % 2 == 0) ? Ink::bag : Ink::light, p, r, {.tilt = -s * (0.803f - 0.110f * k), .yaw = s * (k - 1) * 0.21f, .steps = 22});
                }
                oval(m, Ink::bag, Point(s * 0.192f, 0.008f, 0.139f), Point(0.219f, 0.183f, 0.147f), {.tilt = -s * 0.46f, .steps = 20});
                oval(m, Ink::light, Point(s * 0.31f, 0.14f, 0.217f), Point(0.163f, 0.089f, 0.072f), {.tilt = -s * 0.64f});
            }
            bead(m, Ink::gold, Point(0, 0.019f, 0.164f), 0.093f);
            break;
        case Back::butterfly: case Back::bee: {
            const auto bee = type == Back::bee;
            for (const float s : sides) {
                for (int i = 0; i <= 1; i++) {
                    const float a = i == 0 ? -1 : 1;
                    const auto p = Point(s * (i == 0 ? 0.429f : 0.353f), a * 0.137f, i == 0 ? 0.350f : 0.239f);
                    const auto r = Point(i == 0 ? 0.465f : 0.352f, bee ? 0.137f : 0.205f, bee ? 0.048f : 0.070f);
                    const auto tilt = (i == 0 ? -0.71f : -0.52f) * s;
                    const auto yaw = 0.41f * s * a;
                    oval(m, bee ? Ink::seam : Ink::dark, p, r, {.tilt = tilt, .yaw = yaw, .steps = 26});
                    oval(m, i == 0 ? Ink::bag : Ink::light, p, r * Point(0.913f, 0.86f, 1.28f), {.tilt = tilt, .yaw = yaw, .steps = 26});
                    const auto spot = p + Point(0.085f * s, 0.046f * a, 0.094f);
                    oval(m, bee ? Ink::white : Ink::milk, spot, Point(0.098f, 0.072f, 0.052f), {.tilt = tilt, .yaw = yaw});
                    if (!bee)
                        bead(m, Ink::gold, spot + Point(-0.088f * s, -0.096f * a, 0.032f), 0.037f);
                }
            }
            oval(m, bee ? Ink::gold : Ink::dark, Point(0, 0, 0.103f), Point(0.108f, 0.226f, 0.104f));
            break;
        }
        case Back::bat:
            for (const float s : sides) {
                // Arched leading edge and two scallops in the trailing edge.
                loft(m.bone, 44, 20, Ink::bag, [&](float x, float y, float z) -> Point {
                    const auto t = (x * s + 1) * 0.5f;
                    const auto arch = 0.435f * sin(round_ * t * 0.87f);
                    const auto fold = 0.117f * abs(sin(round_ * t * 2.7f));
                    const auto h = arch - 0.36f * t + 0.280f * y + fold * (1 - y) * 0.5f;
                    return m.point(Point(s * (0.069f + 0.837f * t), 0.133f * y + 0.050f * z, 0.116f + 0.23f * t + h));
                });
                rod(m, Ink::seam, Point(0.054f * s, 0, 0.081f), Point(0.298f * s, 0.114f, 0.497f), 0.04f);
                for (int k = 1; k <= 2; k++) {
                    const auto t = float(k) / 2.7f;
                    const auto pos = Point(s * (0.069f + 0.837f * t), -0.11f, 0.116f - 0.13f * t + 0.435f * sin(round_ * t * 0.87f) - 0.254f);
                    rod(m, Ink::seam, Point(0.298f * s, 0.114f, 0.497f), pos, 0.023f);
                }
            }
            break;
        case Back::windup:
            oval(m, Ink::seam, Point(0, 0, 0.082f), Point(0.186f, 0.175f, 0.086f), {.box = 0.64f});
            rod(m, Ink::bag, Point(0, 0, 0.072f), Point(0, 0, 0.436f), 0.066f);
            for (const float s : sides)
                loop(m, Ink::bag, 0.054f, 34, false, [&](float a) -> Point { return Point(s * 0.151f + 0.16f * cos(a), 0, 0.462f + 0.148f * sin(a)); });
            oval(m, Ink::light, Point(0, 0, 0.188f), Point(0.092f, 0.092f, 0.049f));
            break;
        case Back::ladybug:
            oval(m, Ink::dark, Point(0, 0, 0.035f), Point(0.408f, 0.36f, 0.157f), {.steps = 28});
            for (const float s : sides) {
                oval(m, Ink::bag, Point(s * 0.181f, 0, 0.112f), Point(0.215f, 0.337f, 0.21f), {.steps = 28});
                for (const float y : {-0.164f, 0.147f})
                    oval(m, Ink::dark, Point(0.20f * s, y, 0.294f), Point(0.065f, 0.065f, 0.032f));
                oval(m, Ink::dark, Point(0.341f * s, 0, 0.236f), Point(0.070f, 0.077f, 0.043f), {.tilt = s * 0.84f});
            }
            oval(m, Ink::dark, Point(0, -0.216f, 0.152f), Point(0.173f, 0.139f, 0.116f));
            break;
        case Back::dino:
            oval(m, Ink::seam, Point(0, 0.04f, 0.001f), Point(0.192f, 0.41f, 0.147f));
            for (int k = 0; k <= 2; k++) {
                const auto t = float(k);
                loft(m.bone, 20, 16, Ink((k == 1 ? Ink::light : Ink::bag)), [&](float x, float y, float z) -> Point {
                    const auto r = 1 - 0.63f * z;
                    return m.point(Point(0.101f * x * r, t * 0.226f - 0.15f + 0.114f * y * r + 0.05f * z, 0.241f + z * (k == 1 ? 0.307f : 0.209f)));
                });
            }
            break;
        case Back::rocket:
            oval(m, Ink::seam, Point(0, 0.004f, 0.081f), Point(0.335f, 0.224f, 0.128f), {.box = 0.55f});
            for (const float s : sides) {
                const auto dx = s * 0.228f;
                oval(m, Ink::bag, Point(dx, 0, 0.214f), Point(0.146f, 0.33f, 0.14f), {.box = 0.67f, .steps = 24});
                oval(m, Ink::milk, Point(dx, 0.119f, 0.212f), Point(0.152f, 0.039f, 0.148f), {.box = 0.76f});
                oval(m, Ink::red, Point(dx, -0.223f, 0.21f), Point(0.133f, 0.145f, 0.133f));
                oval(m, Ink::dark, Point(dx, 0.312f, 0.212f), Point(0.116f, 0.069f, 0.116f), {.box = 0.79f});
                oval(m, Ink::orange, Point(dx, 0.366f, 0.212f), Point(0.081f, 0.034f, 0.081f));
                oval(m, Ink::gold, Point(dx, 0.396f, 0.212f), Point(0.054f, 0.018f, 0.054f));
            }
            pin(m, Ink::gold, Point(0, -0.193f, 0.157f), 0.086f);
            break;
        case Back::bear:
            oval(m, Ink::navy, Point(0, 0.012f, 0.107f), Point(0.316f, 0.213f, 0.189f), {.box = 0.64f, .steps = 24});
            oval(m, Ink::sky, Point(0, 0.169f, 0.165f), Point(0.24f, 0.074f, 0.103f), {.box = 0.59f});
            bead(m, Ink::bag, Point(0, 0.021f, 0.339f), 0.221f, 26);
            for (const float s : sides) {
                bead(m, Ink::bag, Point(0.163f * s, 0.035f, 0.490f), 0.088f);
                bead(m, Ink::light, Point(0.163f * s, -0.006f, 0.494f), 0.055f);
                bead(m, Ink::dark, Point(0.088f * s, -0.18f, 0.387f), 0.026f);
                oval(m, Ink::bag, Point(0.212f * s, -0.145f, 0.237f), Point(0.073f, 0.102f, 0.074f));
            }
            oval(m, Ink::milk, Point(0, -0.185f, 0.318f), Point(0.106f, 0.052f, 0.073f));
            oval(m, Ink::cocoa, Point(0, -0.235f, 0.346f), Point(0.046f, 0.022f, 0.030f));
            break;
        case Back::gift:
            oval(m, Ink::bag, Point(0, 0, 0.141f), Point(0.283f, 0.249f, 0.184f), {.box = 0.34f, .steps = 28});
            oval(m, Ink::light, Point(0, 0, 0.323f), Point(0.301f, 0.261f, 0.067f), {.box = 0.34f, .steps = 28});
            oval(m, Ink::gold, Point(0, 0, 0.184f), Point(0.055f, 0.268f, 0.218f), {.box = 0.36f});
            oval(m, Ink::gold, Point(0, 0, 0.184f), Point(0.31f, 0.054f, 0.218f), {.box = 0.36f});
            for (const float s : sides) {
                loop(m, Ink::gold, 0.031f, 26, false, [&](float a) -> Point {
                    return Point(0.109f * s + 0.101f * cos(a), 0, 0.478f + 0.056f * sin(a) + 0.047f * s * cos(a));
                });
            }
            bead(m, Ink::red, Point(0, 0, 0.435f), 0.058f);
            break;
        case Back::sack: case Back::sleigh: case Back::snow: case Back::canes: case Back::wreath: case Back::stocking:
            christmasPack(type, m);
            break;
        case Back::teapot: case Back::mail: case Back::stereo: case Back::bouquet: case Back::scope: case Back::bedroll:
            collectionPack(type, m);
            break;
        }
    }
    /// Turn the brim and crown around the same measured attachment used
    /// by hats on folded ears, floppy ears and long-eared pets.
    void collectionHat(Hat type, const Mount &m) {
        switch (type) {
        case Hat::teacup:
            // Shallow saucer, foot ring and a curved porcelain bowl.
            oval(m, Ink::brim, Point(0, 0, 0.031f), Point(0.319f, 0.295f, 0.064f), {.box = 0.68f, .steps = 28});
            oval(m, Ink::milk, Point(0, 0, 0.08f), Point(0.376f, 0.347f, 0.049f), {.steps = 32});
            oval(m, Ink::gold, Point(0, 0, 0.118f), Point(0.139f, 0.139f, 0.056f), {.box = 0.5f});
            loop(m, Ink::gold, 0.030f, 26, false, [&](float a) -> Point { return Point(0.238f + 0.115f * cos(a), 0.0f, 0.248f + 0.081f * sin(a)); });
            loft(5, 36, 18, Ink::hat, [&](float x, float y, float z) -> Point {
                const auto h = raised(z, 0.65f);
                const auto flare = 0.224f + 0.069f * h;
                return m.point(Point(flare * raised(x, 0.68f), flare * raised(y, 0.68f), 0.235f + 0.136f * h));
            });
            oval(m, Ink::milk, Point(0, 0, 0.344f), Point(0.263f, 0.263f, 0.025f), {.box = 0.47f, .steps = 28});
            oval(m, Ink::cocoa, Point(0, 0, 0.365f), Point(0.215f, 0.215f, 0.014f), {.steps = 28});
            pin(m, Ink::milk, Point(-0.023f, -0.217f, 0.246f), 0.070f, true);
            break;
        case Hat::post:
            oval(m, Ink::dark, Point(0, -0.174f, 0.031f), Point(0.373f, 0.352f, 0.048f), {.steps = 30});
            oval(m, Ink::brim, Point(0, 0, 0.082f), Point(0.364f, 0.346f, 0.129f), {.box = 0.46f, .steps = 30});
            oval(m, Ink::hat, Point(0, -0.025f, 0.187f), Point(0.439f, 0.416f, 0.16f), {.box = 0.76f, .steps = 32});
            loop(m, Ink::gold, 0.017f, 40, true, [&](float a) -> Point { return Point(0.365f * cos(a), 0.353f * sin(a) - 0.012f, 0.08f); });
            oval(m, Ink::gold, Point(0, -0.43f, 0.19f), Point(0.105f, 0.036f, 0.091f), {.steps = 24});
            oval(m, Ink::milk, Point(0, -0.462f, 0.19f), Point(0.075f, 0.009f, 0.046f), {.box = 0.24f});
            for (const float s : {-1.f, 1.f})
                rod(m, Ink::red, Point(0, -0.477f, 0.181f), Point(0.067f * s, -0.477f, 0.223f), 0.009f);
            break;
        case Hat::vinyl:
            oval(m, Ink::brim, Point(0, 0, 0.061f), Point(0.363f, 0.334f, 0.109f), {.box = 0.55f, .steps = 28});
            oval(m, Ink::hat, Point(0, 0, 0.113f), Point(0.414f, 0.388f, 0.095f), {.box = 0.69f, .steps = 28});
            oval(m, Ink::dark, Point(0, 0, 0.184f), Point(0.389f, 0.389f, 0.04f), {.box = 0.61f, .steps = 32});
            for (int i = 0; i < 2; i++) {
                const float radius = 0.228f + float(i) * 0.071f;
                loop(m, Ink::navy, 0.009f, 32, true, [&](float a) -> Point { return Point(radius * cos(a), radius * sin(a), 0.217f); });
            }
            oval(m, Ink::gold, Point(0, 0, 0.217f), Point(0.143f, 0.143f, 0.021f), {.steps = 28});
            bead(m, Ink::milk, Point(0, 0, 0.239f), 0.031f);
            // Two eighth notes are attached to the centre post.
            for (const float s : {-1.f, 1.f}) {
                oval(m, Ink::dark, Point(0.105f * s - 0.058f, -0.053f, 0.287f + 0.022f * s), Point(0.079f, 0.044f, 0.06f), {.tilt = -0.34f});
                rod(m, Ink::dark, Point(0.105f * s, -0.051f, 0.295f + 0.022f * s), Point(0.105f * s, -0.051f, 0.492f + 0.022f * s), 0.026f);
            }
            rod(m, Ink::dark, Point(-0.105f, -0.051f, 0.468f), Point(0.105f, -0.051f, 0.516f), 0.043f);
            break;
        case Hat::tulip:
            oval(m, Ink::leaf, Point(0, 0, 0.057f), Point(0.319f, 0.309f, 0.1f), {.steps = 24});
            for (const float s : {-1.f, 1.f})
                oval(m, Ink::leaf, Point(0.254f * s, -0.032f, 0.16f), Point(0.094f, 0.13f, 0.202f), {.tilt = 1.09f * s});
            for (int i = 0; i < 5; i++) {
                const auto a = 2 * round_ * float(i) / 5;
                const auto u = cos(a);
                const auto v = sin(a);
                loft(5, 18, 12, Ink::hat, [&](float x, float y, float z) -> Point {
                    const auto radial = 0.134f + 0.089f * x + 0.057f * z;
                    const auto tangent = 0.185f * y * (1 - 0.24f * z);
                    const auto high = 0.294f + z * 0.213f + 0.028f * x;
                    return m.point(Point(u * radial - v * tangent, u * tangent + v * radial, high));
                });
            }
            oval(m, Ink::gold, Point(0, -0.014f, 0.36f), Point(0.134f, 0.134f, 0.091f));
            break;
        case Hat::planet:
            oval(m, Ink::brim, Point(0, 0, 0.022f), Point(0.248f, 0.234f, 0.092f), {.steps = 24});
            oval(m, Ink::hat, Point(0, 0, 0.246f), Point(0.26f, 0.26f, 0.241f), {.steps = 32});
            for (int i = 0; i < 2; i++) {
                const float w = 0.372f + float(i) * 0.083f;
                const float k = i == 0 ? 0.039f : 0.016f;
                loop(m, i == 0 ? Ink::gold : Ink::milk, k, 44, true, [&](float a) -> Point {
                    return Point(w * cos(a), 0.924f * w * sin(a), 0.237f - 0.382f * w * cos(a));
                });
            }
            bead(m, Ink::sky, Point(-0.366f, -0.212f, 0.378f), 0.074f);
            pin(m, Ink::milk, Point(0.046f, -0.221f, 0.356f), 0.056f);
            break;
        case Hat::trail:
            loft(5, 36, 14, Ink::hat, [&](float x, float y, float z) -> Point {
                return m.point(Point(0.492f * x, 0.483f * y, 0.026f + 0.043f * z + 0.056f * x * x));
            });
            oval(m, Ink::hat, Point(0, 0, 0.174f), Point(0.319f, 0.319f, 0.196f), {.box = 0.7f, .steps = 28});
            oval(m, Ink::leaf, Point(0, 0, 0.105f), Point(0.331f, 0.322f, 0.072f), {.box = 0.47f, .steps = 28});
            oval(m, Ink::gold, Point(-0.058f, -0.304f, 0.136f), Point(0.080f, 0.028f, 0.080f));
            oval(m, Ink::milk, Point(-0.058f, -0.329f, 0.136f), Point(0.057f, 0.017f, 0.057f));
            oval(m, Ink::red, Point(-0.058f, -0.349f, 0.136f), Point(0.017f, 0.009f, 0.047f), {.tilt = 0.55f});
            oval(m, Ink::leaf, Point(0.25f, -0.068f, 0.318f), Point(0.078f, 0.042f, 0.196f), {.tilt = 0.44f});
            rod(m, Ink::wheat, Point(0.161f, -0.105f, 0.137f), Point(0.303f, -0.105f, 0.454f), 0.012f);
            break;
        default:
            break;
        }
    }
    /// The same two straps take the weight of each bundle. The mount
    /// moves with the shoulder, so a back accessory never follows the tail.
    void collectionPack(Back type, const Mount &m) {
        for (const float s : {-1.f, 1.f})
            oval(m, Ink::seam, Point(0.161f * s, 0, -0.016f), Point(0.080f, 0.231f, 0.103f), {.box = 0.61f});
        switch (type) {
        case Back::teapot:
            oval(m, Ink::seam, Point(0, 0, 0.061f), Point(0.243f, 0.204f, 0.077f), {.box = 0.58f});
            loop(m, Ink::bag, 0.044f, 32, false, [&](float a) -> Point { return Point(-0.27f + 0.162f * cos(a), 0, 0.221f + 0.14f * sin(a)); });
            loft(m.bone, 20, 18, Ink::bag, [&](float x, float y, float z) -> Point {
                const auto k = 0.5f + 0.5f * raised(z, 0.68f);
                const auto r = (0.137f - 0.079f * k) * (1 - 0.56f * k + 0.61f * k * k);
                const auto px = 0.143f + 0.345f * k;
                return m.point(Point(px + 0.54f * x * r, y * r, 0.186f + 0.128f * k + 0.147f * k * k - 0.82f * x * r));
            });
            oval(m, Ink::gold, Point(0.471f, 0, 0.426f), Point(0.074f, 0.073f, 0.028f), {.tilt = 0.74f});
            oval(m, Ink::bag, Point(0, 0, 0.213f), Point(0.30f, 0.254f, 0.19f), {.box = 0.92f, .steps = 30});
            oval(m, Ink::milk, Point(0, 0, 0.358f), Point(0.225f, 0.181f, 0.042f), {.steps = 24});
            oval(m, Ink::light, Point(0, 0, 0.396f), Point(0.208f, 0.169f, 0.061f), {.steps = 24});
            bead(m, Ink::gold, Point(0, 0, 0.465f), 0.06f);
            pin(m, Ink::milk, Point(0, 0.25f, 0.235f), 0.105f, true);
            break;
        case Back::mail:
            oval(m, Ink::seam, Point(0, 0, 0.124f), Point(0.349f, 0.202f, 0.176f), {.box = 0.4f, .steps = 26});
            oval(m, Ink::bag, Point(0, 0.076f, 0.126f), Point(0.347f, 0.197f, 0.174f), {.box = 0.4f, .steps = 26});
            // A sealed envelope stands out of the side pocket.
            oval(m, Ink::milk, Point(0.035f, 0.011f, 0.344f), Point(0.258f, 0.04f, 0.157f), {.tilt = 0.161f, .box = 0.24f, .steps = 24});
            for (const float s : {-1.f, 1.f})
                rod(m, Ink::rose, Point(0.035f, 0.056f, 0.319f), Point(0.048f + 0.222f * s, 0.056f, 0.465f - 0.035f * s), 0.012f);
            bead(m, Ink::red, Point(0.035f, 0.05f, 0.323f), 0.047f);
            oval(m, Ink::light, Point(0, 0.238f, 0.219f), Point(0.353f, 0.08f, 0.102f), {.box = 0.49f, .steps = 26});
            oval(m, Ink::seam, Point(0, 0.310f, 0.169f), Point(0.062f, 0.018f, 0.142f), {.box = 0.53f});
            oval(m, Ink::gold, Point(0, 0.323f, 0.137f), Point(0.057f, 0.018f, 0.055f), {.box = 0.39f});
            bead(m, Ink::seam, Point(0, 0.342f, 0.138f), 0.019f);
            break;
        case Back::stereo:
            oval(m, Ink::seam, Point(0, 0, 0.178f), Point(0.377f, 0.172f, 0.207f), {.box = 0.34f, .steps = 30});
            oval(m, Ink::bag, Point(0, 0.051f, 0.185f), Point(0.37f, 0.157f, 0.196f), {.box = 0.38f, .steps = 28});
            for (const float s : {-1.f, 1.f}) {
                const auto x = 0.213f * s;
                oval(m, Ink::dark, Point(x, 0.191f, 0.162f), Point(0.122f, 0.044f, 0.122f), {.steps = 22});
                oval(m, Ink::light, Point(x, 0.22f, 0.162f), Point(0.091f, 0.031f, 0.091f));
                oval(m, Ink::dark, Point(x, 0.241f, 0.162f), Point(0.065f, 0.031f, 0.065f));
                bead(m, Ink::gold, Point(x, 0.26f, 0.162f), 0.034f);
                rod(m, Ink::dark, Point(x, -0.01f, 0.351f), Point(x, -0.01f, 0.48f), 0.031f);
                bead(m, s > 0 ? Ink::rose : Ink::sky, Point(0.282f * s, 0.036f, 0.385f), 0.037f);
            }
            rod(m, Ink::dark, Point(-0.22f, -0.01f, 0.48f), Point(0.22f, -0.01f, 0.48f), 0.032f);
            oval(m, Ink::dark, Point(0, 0.21f, 0.281f), Point(0.083f, 0.015f, 0.044f), {.box = 0.46f});
            rod(m, Ink::sky, Point(-0.051f, 0.229f, 0.289f), Point(0.042f, 0.229f, 0.289f), 0.009f);
            break;
        case Back::bouquet:
            loft(m.bone, 28, 14, Ink::bag, [&](float x, float y, float z) -> Point {
                const auto k = raised(z, 0.41f);
                return m.point(Point((0.295f + 0.06f * k) * raised(x, 0.55f), (0.217f + 0.029f * k) * raised(y, 0.55f), 0.097f + 0.166f * k));
            });
            for (int i = 0; i < 3; i++) {
                const auto n = float(i);
                loop(m, i == 2 ? Ink::seam : Ink::light, 0.023f, 38, true, [&](float a) -> Point {
                    return Point((0.279f + 0.032f * n) * cos(a), (0.214f + 0.015f * n) * sin(a), 0.066f + 0.079f * n);
                });
            }
            for (int i = 0; i < 3; i++) {
                const auto s = float(i) - 1;
                const auto p = Point(0.218f * s, 0.044f * s, 0.498f - 0.102f * abs(s));
                rod(m, Ink::leaf, Point(0.124f * s, -0.055f, 0.137f), p, 0.026f);
                oval(m, Ink::leaf, p + Point(0.06f, 0, -0.092f), Point(0.105f, 0.041f, 0.034f), {.tilt = -0.58f});
                for (int j = 0; j < 5; j++) {
                    const auto a = 2 * round_ * float(j) / 5;
                    const auto q = Point(0.067f * cos(a), 0, 0.067f * sin(a));
                    oval(m, std::array{Ink::red, Ink::milk, Ink::rose}[i], p + q, Point(0.066f, 0.043f, 0.059f), {.steps = 12});
                }
                bead(m, Ink::gold, p + Point(0, 0.035f, 0), 0.049f, 12);
                bead(m, Ink::gold, p - Point(0, 0.035f, 0), 0.049f, 12);
            }
            break;
        case Back::scope: {
            oval(m, Ink::seam, Point(0, 0, 0.08f), Point(0.315f, 0.19f, 0.136f), {.box = 0.48f});
            oval(m, Ink::bag, Point(0, 0.058f, 0.097f), Point(0.308f, 0.182f, 0.121f), {.box = 0.47f});
            pin(m, Ink::gold, Point(0, 0.239f, 0.121f), 0.079f);
            rod(m, Ink::gold, Point(0, 0, 0.125f), Point(0, 0, 0.347f), 0.051f);
            const auto axis = Point(0.895f, 0.0f, 0.446f);
            const auto at = Point(0, 0, 0.354f);
            rod(m, Ink::gold, at - axis * 0.31f, at + axis * 0.20f, 0.091f);
            rod(m, Ink::dark, at - axis * 0.366f, at - axis * 0.311f, 0.101f);
            rod(m, Ink::bag, at - axis * 0.061f, at + axis * 0.277f, 0.124f);
            rod(m, Ink::gold, at + axis * 0.24f, at + axis * 0.294f, 0.142f);
            oval(m, Ink::sky, at + axis * 0.366f, Point(0.042f, 0.109f, 0.109f), {.tilt = -0.462f, .steps = 24});
            bead(m, Ink::milk, at + axis * 0.382f + Point(0, 0.049f, 0.062f), 0.026f);
            break;
        }
        case Back::bedroll:
            oval(m, Ink::bag, Point(0, -0.028f, 0.109f), Point(0.332f, 0.219f, 0.155f), {.box = 0.39f, .steps = 26});
            oval(m, Ink::light, Point(0, 0.148f, 0.109f), Point(0.303f, 0.118f, 0.115f), {.box = 0.43f, .steps = 28});
            oval(m, Ink::wheat, Point(0, -0.02f, 0.321f), Point(0.396f, 0.132f, 0.134f), {.box = 0.56f, .steps = 28});
            for (const float s : {-1.f, 1.f}) {
                oval(m, Ink::cocoa, Point(0.18f * s, -0.02f, 0.32f), Point(0.039f, 0.145f, 0.146f), {.box = 0.60f});
                oval(m, Ink::cocoa, Point(0.18f * s, 0.208f, 0.147f), Point(0.036f, 0.064f, 0.148f), {.box = 0.46f});
                oval(m, Ink::gold, Point(0.18f * s, 0.268f, 0.134f), Point(0.044f, 0.016f, 0.055f), {.box = 0.33f});
                oval(m, Ink::cocoa, Point(0.388f * s, -0.02f, 0.32f), Point(0.009f, 0.073f, 0.075f));
                oval(m, Ink::wheat, Point(0.399f * s, -0.02f, 0.32f), Point(0.011f, 0.052f, 0.054f));
                bead(m, Ink::cocoa, Point(0.402f * s, -0.02f, 0.32f), 0.024f);
            }
            break;
        default:
            break;
        }
    }
    Mount winterHatMount(const Mount &m) {
        return Mount{m.bone, m.at + Point(0, -0.056f, -0.027f), m.scale, 0.056f, 0.174f};
    }
    void holly(const Mount &m, Point p, float k) {
        for (const float s : {-1.f, 1.f}) {
            const auto leaf = p + k * Point(s * 0.064f, 0, 0.047f);
            oval(m, Ink::leaf, leaf, k * Point(0.103f, 0.028f, 0.047f), {.tilt = -0.54f * s});
            bead(m, Ink::red, p + k * Point(0.037f * s, -0.031f, 0), k * 0.045f);
        }
        bead(m, Ink::red, p + k * Point(0, -0.045f, 0.055f), k * 0.039f);
    }
    void christmasHat(Hat type, const Mount &mount) {
        const auto m = winterHatMount(mount);
        const std::array<float, 2> sides{-1, 1};
        switch (type) {
        case Hat::santa: case Hat::elf: {
            const auto elf = type == Hat::elf;
            // A soft stocking cap. The center line bends over the ear,
            // with a short downturned tip under the bell or pom-pom.
            loft(5, 40, 28, Ink::hat, [&](float x, float y, float z) -> Point {
                const auto t = (z + 1) * 0.5f;
                const auto s = (0.413f - 0.376f * t) * pow(max(0.0001f, 1 - z * z), -0.42f);
                const auto h = -0.012f + t * 0.826f - 0.474f * t * t * t * t;
                const float flip = elf ? -1 : 1;
                const auto bend = flip * 0.425f * t * t * t;
                return m.point(Point(x * s + bend, y * s * 0.95f, h - 0.69f * x * s * t * t * flip));
            });
            if (elf) {
                loft(5, 64, 16, Ink::red, [&](float x, float y, float z) -> Point {
                    const auto a = atan2(y, x);
                    const auto points = 0.119f * pow(max(0, cos(8 * a)), 1.4f);
                    const auto r = (0.406f - 0.023f * z) * pow(max(0.016f, 1 - z * z), -0.295f);
                    return m.point(Point(r * x, 0.94f * r * y, 0.074f + 0.085f * z + points * (1 - z * z)));
                });
                for (int i = 0; i < 8; i++) {
                    const auto a = float(i) * round_ / 4;
                    bead(m, Ink::gold, Point(0.406f * sin(a), -0.385f * cos(a), 0.189f), 0.029f, 10);
                }
                bead(m, Ink::gold, Point(-0.419f, -0.024f, 0.314f), 0.107f, 20);
                oval(m, Ink::cocoa, Point(-0.419f, -0.024f, 0.3f), Point(0.11f, 0.108f, 0.014f));
                bead(m, Ink::dark, Point(-0.419f, -0.116f, 0.271f), 0.017f);
            } else {
                loft(5, 64, 16, Ink::milk, [&](float x, float y, float z) -> Point {
                    const auto r = 0.435f + 0.009f * cos(16 * atan2(y, x));
                    return m.point(Point(r * x, 0.95f * r * y, 0.066f + 0.111f * raised(z, 0.67f)));
                });
                bead(m, Ink::milk, Point(0.424f, -0.041f, 0.306f), 0.130f, 24);
                for (int j = 0; j < 8; j++) {
                    const auto a = float(j) * round_ / 4;
                    bead(m, Ink::milk, Point(0.424f + 0.090f * cos(a), -0.056f, 0.306f + 0.088f * sin(a)), 0.052f, 12);
                }
            }
            break;
        }
        case Hat::deer:
            oval(m, Ink::red, Point(0, 0, 0.037f), Point(0.334f, 0.291f, 0.058f), {.box = 0.68f, .steps = 28});
            for (const float s : sides) {
                const auto origin = Point(s * 0.156f, -0.088f, 0.039f);
                const auto fork = Point(s * 0.271f, -0.112f, 0.358f);
                const auto a = Point(s * 0.371f, -0.076f, 0.546f);
                const auto b = Point(s * 0.151f, -0.118f, 0.481f);
                const auto c = Point(s * 0.432f, -0.111f, 0.319f);
                const auto mid = Point(s * 0.231f, -0.103f, 0.235f);
                rod(m, Ink::hat, origin, fork, 0.061f);
                bead(m, Ink::hat, fork, 0.056f);
                rod(m, Ink::hat, fork, a, 0.050f);
                rod(m, Ink::hat, fork, b, 0.048f);
                rod(m, Ink::hat, mid, c, 0.050f);
                for (const auto &tip : {a, b, c})
                    bead(m, Ink::hat, tip, 0.047f);
            }
            holly(m, Point(-0.182f, -0.237f, 0.114f), 0.92f);
            break;
        case Hat::frost:
            oval(m, Ink::brim, Point(0, 0, 0.051f), Point(0.413f, 0.383f, 0.046f), {.steps = 32});
            oval(m, Ink::hat, Point(0, 0, 0.237f), Point(0.263f, 0.249f, 0.209f), {.box = 0.42f, .steps = 32});
            oval(m, Ink::red, Point(0, 0, 0.154f), Point(0.281f, 0.267f, 0.069f), {.box = 0.57f, .steps = 30});
            oval(m, Ink::milk, Point(0, 0, 0.429f), Point(0.263f, 0.249f, 0.052f), {.steps = 26});
            holly(m, Point(0.123f, -0.256f, 0.159f), 0.93f);
            break;
        case Hat::cookie:
            // A gingerbread star with icing and sugar drops.
            for (int i = 0; i <= 1; i++) {
                loft(5, 50, 12, Ink((i == 0 ? Ink::hat : Ink::milk)), [&](float x, float y, float z) -> Point {
                    const auto a = atan2(y, x) - round_ / 2;
                    const float r = (i == 0 ? 0.297f : 0.23f) * (1 + 0.19f * cos(5 * a));
                    return m.point(Point(x * r, -0.044f - float(i) * 0.074f - z * (i == 0 ? 0.092f : 0.042f), 0.264f + y * r));
                });
            }
            for (const float s : sides)
                bead(m, Ink::cocoa, Point(s * 0.073f, -0.151f, 0.278f), 0.028f);
            for (int i = -2; i <= 2; i++) {
                const auto k = float(i);
                bead(m, Ink::cocoa, Point(0.025f * k, -0.158f, 0.202f + 0.005f * k * k), 0.016f, 10);
            }
            holly(m, Point(0.14f, -0.110f, 0.392f), 0.7f);
            break;
        case Hat::pine:
            for (int i = 0; i <= 2; i++) {
                const auto base = float(i) * 0.132f;
                const auto w = 0.402f - float(i) * 0.078f;
                loft(5, 38, 16, Ink((i == 1 ? Ink::brim : Ink::hat)), [&](float x, float y, float z) -> Point {
                    const auto r = w * (0.816f - 0.644f * z);
                    return m.point(Point(r * x, r * y, base + 0.134f + 0.153f * z));
                });
                for (int j = 0; j < (8 - 2 * i); j++) {
                    const auto a = 2 * round_ * float(j) / float(8 - 2 * i) + float(i) * 0.4f;
                    bead(m, std::array{Ink::red, Ink::gold, Ink::sky, Ink::rose}[(j + i)%4], Point(w * sin(a), -w * cos(a), base + 0.075f), 0.042f);
                }
            }
            pin(m, Ink::gold, Point(0, -0.046f, 0.574f), 0.117f);
            break;
        default:
            break;
        }
    }
    void christmasPack(Back type, const Mount &m) {
        const std::array<float, 2> sides{-1, 1};
        switch (type) {
        case Back::sack:
            oval(m, Ink::bag, Point(0, 0, 0.127f), Point(0.343f, 0.285f, 0.234f), {.steps = 26});
            oval(m, Ink::bag, Point(0, 0, 0.343f), Point(0.258f, 0.212f, 0.077f), {.steps = 22});
            loop(m, Ink::gold, 0.028f, 26, true, [&](float a) -> Point { return Point(0.241f * cos(a), 0.212f * sin(a), 0.301f); });
            for (const float s : sides) {
                const auto p = Point(s * 0.132f, 0, 0.415f);
                oval(m, s > 0 ? Ink::sky : Ink::leaf, p, Point(0.107f, 0.101f, 0.131f), {.tilt = s * 0.4f, .box = 0.38f});
                oval(m, Ink::gold, p, Point(0.029f, 0.108f, 0.144f), {.tilt = s * 0.4f, .box = 0.46f});
            }
            bead(m, Ink::gold, Point(0, 0.23f, 0.286f), 0.045f);
            for (const float s : sides)
                rod(m, Ink::gold, Point(0, 0.23f, 0.286f), Point(s * 0.078f, 0.287f, 0.143f), 0.018f);
            break;
        case Back::sleigh:
            oval(m, Ink::bag, Point(0, 0, 0.184f), Point(0.262f, 0.26f, 0.103f), {.box = 0.49f});
            oval(m, Ink::seam, Point(0, 0.212f, 0.23f), Point(0.27f, 0.081f, 0.163f), {.box = 0.51f});
            for (const float s : sides) {
                const auto x = 0.198f * s;
                rod(m, Ink::gold, Point(x, 0.301f, 0.081f), Point(x, -0.264f, 0.081f), 0.036f);
                rod(m, Ink::gold, Point(x, -0.264f, 0.081f), Point(x, -0.32f, 0.175f), 0.031f);
                bead(m, Ink::gold, Point(x, -0.314f, 0.197f), 0.044f);
                const auto p = Point(0.114f * s, -0.014f, 0.312f);
                oval(m, s < 0 ? Ink::leaf : Ink::navy, p, Point(0.120f, 0.119f, 0.104f), {.box = 0.45f});
                oval(m, Ink::milk, p, Point(0.028f, 0.122f, 0.11f), {.box = 0.36f});
            }
            break;
        case Back::snow:
            bead(m, Ink::bag, Point(0, 0, 0.147f), 0.207f, 24);
            bead(m, Ink::bag, Point(0, 0, 0.406f), 0.161f, 24);
            oval(m, Ink::red, Point(0, 0, 0.292f), Point(0.178f, 0.177f, 0.045f));
            oval(m, Ink::navy, Point(0, 0, 0.536f), Point(0.187f, 0.185f, 0.028f));
            oval(m, Ink::navy, Point(0, 0, 0.581f), Point(0.104f, 0.102f, 0.084f), {.box = 0.5f});
            for (const float s : sides) {
                bead(m, Ink::dark, Point(0.064f * s, -0.144f, 0.44f), 0.023f);
                rod(m, Ink::cocoa, Point(0.106f * s, 0, 0.162f), Point(0.273f * s, 0.048f, 0.284f), 0.018f);
                bead(m, Ink::red, Point(0.273f * s, 0.048f, 0.284f), 0.045f);
            }
            oval(m, Ink::orange, Point(0, -0.172f, 0.391f), Point(0.034f, 0.099f, 0.032f));
            break;
        case Back::canes:
            for (const float s : sides) {
                const auto offset = Point(0, -0.047f * s, 0);
                const auto stem = Point(0.11f * s, 0, 0.407f) + offset;
                const auto base = Point(-0.155f * s, 0, 0.047f) + offset;
                rod(m, Ink::bag, base, stem, 0.049f);
                for (int k = 0; k < 4; k++) {
                    const auto t = float(k) / 4;
                    rod(m, Ink::milk, base + (stem - base) * (t + 0.04f), base + (stem - base) * (t + 0.107f), 0.051f);
                }
                for (int i = 0; i <= 10; i++) {
                    const auto a = round_ * float(i) / 10;
                    const auto p = stem + Point(s * 0.126f * (1 - cos(a)), 0, 0.129f * sin(a));
                    bead(m, ((i / 2) % 2 == 0) ? Ink::bag : Ink::milk, p, 0.052f, 12);
                }
            }
            holly(m, Point(0, -0.122f, 0.223f), 1.08f);
            break;
        case Back::wreath:
            for (int j = 0; j < 16; j++) {
                const auto a = float(j) * round_ / 8;
                const auto p = Point(0.273f * cos(a), 0.226f * sin(a), 0.096f);
                bead(m, (j % 2 == 0) ? Ink::seam : Ink::bag, p, 0.113f);
                if ((j % 3 == 0))
                    bead(m, (j % 2 == 0) ? Ink::gold : Ink::red, p + Point(0, 0, 0.099f), 0.048f);
            }
            for (const float s : sides)
                oval(m, Ink::red, Point(s * 0.089f, 0.243f, 0.196f), Point(0.107f, 0.071f, 0.077f), {.tilt = -s * 0.28f, .box = 0.71f});
            bead(m, Ink::gold, Point(0, 0.248f, 0.196f), 0.064f);
            break;
        case Back::stocking:
            oval(m, Ink::bag, Point(0, 0, 0.232f), Point(0.152f, 0.113f, 0.215f), {.tilt = 0.23f, .box = 0.58f});
            oval(m, Ink::bag, Point(-0.137f, 0, 0.116f), Point(0.207f, 0.124f, 0.115f), {.tilt = 0.16f});
            bead(m, Ink::milk, Point(-0.252f, 0, 0.148f), 0.107f);
            oval(m, Ink::milk, Point(0.034f, 0, 0.423f), Point(0.197f, 0.163f, 0.08f), {.tilt = 0.23f, .box = 0.67f});
            holly(m, Point(0.092f, -0.124f, 0.398f), 0.7f);
            break;
        default:
            break;
        }
    }
};
} // namespace
Trim Trim::make(const Finish &f, const SCMesh &mesh, const wstring &who, bool canine) {
    Gear g;
    g.make(f, mesh, who, canine);
    return g;
}
/// A whole set at once. All of it can be changed or taken off again afterwards.
Finish Finish::christmas(ChristmasLook look) {
    Finish f;
    switch (look) {
    case ChristmasLook::santa:
        f.hat = Hat::santa;
        f.clothes = Clothes::claus;
        f.glasses = Eyewear::round;
        f.back = Back::sack;
        break;
    case ChristmasLook::deer:
        f.hat = Hat::deer;
        f.clothes = Clothes::nordic;
        f.glasses = Eyewear::rudolf;
        f.back = Back::sleigh;
        f.wear = Wear::collar;
        f.fabric = 0x148153;
        f.charm = Charm::bell;
        break;
    case ChristmasLook::elf:
        f.hat = Hat::elf;
        f.clothes = Clothes::elf;
        f.back = Back::gift;
        break;
    case ChristmasLook::snow:
        f.hat = Hat::frost;
        f.clothes = Clothes::snow;
        f.back = Back::snow;
        f.wear = Wear::scarf;
        f.fabric = 0xe72335;
        f.pattern = Pattern::plain;
        break;
    case ChristmasLook::ginger:
        f.hat = Hat::cookie;
        f.clothes = Clothes::icing;
        f.glasses = Eyewear::candy;
        f.back = Back::canes;
        break;
    case ChristmasLook::tree:
        f.hat = Hat::pine;
        f.clothes = Clothes::tinsel;
        f.back = Back::wreath;
        f.wear = Wear::bow;
        break;
    }
    return f;
}
} // namespace win
