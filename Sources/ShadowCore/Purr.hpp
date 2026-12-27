#pragma once
// One 2.6 s breath, starting from a standing cat. A sustained stroke
// changes which shoulder leads. The root never turns under the hand.
#include "Model.hpp"

namespace shadow {
namespace purr_detail {
constexpr double cycle = 6.283185307179586;

inline double beat(double t, double a, double b, double c, double d) {
    return detail::eased(a, b, t) * (1 - detail::eased(c, d, t));
}
inline double swell(double t, double a, double b, double c) {
    return beat(t, a, b, b, c);
}
inline double limit(double x, double lo = -1) {
    return std::isfinite(x) ? std::clamp(x, lo, 1.) : 0.;
}

// Each shoulder owns one knead. Crossing the nose mid-stroke leaves
// the choice of paw and the contact timing unchanged.
struct Knead {
    double lift, curl, reach, load, press;
    explicit Knead(double t)
        : lift(beat(t, .077, .178, .208, .323)),
          curl(swell(t, .077, .162, .269)),
          reach(swell(t, .143, .231, .323)),
          load(beat(t, .013, .128, .188, .301)),
          press(swell(t, .231, .327, .443)) {}
};
inline int leading(unsigned stroke) {
    return stroke && stroke % 2 == 0 ? ForeRight : ForeLeft;
}
inline double delay(unsigned stroke) {
    return .489 + .017 * std::sin(2.19 * (stroke % 11));
}

// Raise the soft pad near the chest. Uncurl the wrist on the reach,
// then let the shoulder roll over a planted paw on the press.
inline void knead(Leg &leg, double sign, const Knead &k, double energy, double weight) {
    const double open = k.reach;
    leg.paw = leg.paw + V3{sign * (.188 * k.lift + .081 * open), -.118 * k.lift - .264 * open,
                            energy * (.278 * k.lift + .134 * k.curl + .022 * open)};
    leg.toe = leg.toe + V3{-61 * k.curl - 17 * open, sign * (9 * k.lift - 14 * open),
                            sign * (11 * k.lift + 8 * open)};
    leg.root = leg.root + V3{0, -.071 * open - .042 * k.press, .052 * k.curl - .045 * k.press};
    const V3 ray = leg.paw - leg.root;
    const double lengthToPad = std::max(.01, length(ray));
    const V3 along = ray * (1 / lengthToPad);
    const double slide = std::clamp(lengthToPad - .754, 0., .109) * weight;
    leg.root = leg.root + along * slide;
    const double span = lengthToPad - slide;
    const double upper = std::clamp(.5 * span - .015 / span, .364 * span, .481 * span);
    const double curve = std::min(.276, std::sqrt(.005 + std::max(0., .379 * .379 - upper * upper)));
    const V3 pole{.276 * sign, .852, -.692};
    const V3 hinge = pole - along * dot(along, pole);
    const V3 elbow = leg.root + along * upper + hinge * (curve / std::max(.01, length(hinge)));
    leg.bend = leg.bend + (elbow - leg.bend) * weight;
}

// Sweep from the base and let the very end answer separately. Turning
// the local directions keeps the rings the same length on a long plume.
inline void tail(Pose &p, double t, double lead, double follow, double back, double weight) {
    V3 from{}, point{};
    for (int i = 0; i < tailJoints; ++i) {
        const double u = (i + 1.) / tailJoints;
        const double at = t - .094 * u;
        const double sweep = beat(at, .036, .22, .299, .539) - beat(at, .433, .681, .744, .916);
        const double wave = std::sin(cycle * (1.43 * at + .247 * u));
        const double tip = detail::eased(.51, 1, u);
        const double reply = std::sin(cycle * (3.29 * t - .41 * u)) * tip;
        const double bow = lead * (sweep * (16 + 22 * u) + 21 * reply) + 10 * follow;
        const double curl = (9 * wave - 11 * back) * (1 - u) + 26 * tip * (1 + .41 * wave);
        const auto rotate = matrix(turnBy(weight * curl, -weight * bow, .67 * weight * bow));
        const V3 old = p.tail[i];
        point = point + rotate * (old - from);
        from = old;
        p.tail[i] = point;
    }
}
} // namespace purr_detail

inline unsigned purrLifted(double phase, double /* side */, unsigned stroke = 0) {
    using namespace purr_detail;
    if (!(phase > 0 && phase < 1))
        return 0;
    const int first = leading(stroke);
    if (Knead(phase).lift > 0)
        return 1u << first;
    return Knead(phase - delay(stroke)).lift > 0 ? 1u << (1 - first) : 0u;
}

inline void purrPose(Pose &p, const SCModel &m, double phase, double side, double up = 0., double back = 0.,
                     unsigned stroke = 0) {
    if (m.species != SCSpeciesCat || !(phase > 0 && phase < 1))
        return;
    using namespace purr_detail;
    const double t = phase;
    side = limit(side);
    up = limit(up);
    back = limit(back, 0);
    const int hand = leading(stroke);
    const double lead = hand == ForeLeft ? 1. : -1.;
    const double shift = delay(stroke);
    const double variation = std::sin(1.77 * (stroke % 13));
    const double warmth = beat(t, 0, .139, .829, 1);
    const double touch = warmth * (1 - .57 * back);
    const Knead a(t), b(t - shift);
    const double weight = a.load - b.load;
    const double sink = a.press + b.press;
    const double shoulder = lead * (.094 * (a.press - b.press) - .109 * weight);
    // First invite the hand down to the cheek. Thread the chin up
    // under it, glance back through the lashes, offer the other cheek.
    const double invite = swell(t, 0, .096, .191);
    const double first = beat(t, .058, .183, .248, .423);
    const double next = beat(t, .491, .657, .756, .926);
    const double press = first + next;
    const double cheek = lead * (.92 * first - next);
    const double lift = swell(t, .128, .264, .415) + 1.10 * swell(t, .61, .766, .912);
    const double bow = swell(t, .025, .139, .219) + swell(t, .421, .57, .685);
    const double peek = beat(t, .344, .446, .499, .62);
    const double release = swell(t, .792, .903, .997);
    const double strokeX = touch * side, strokeZ = touch * up;
    const double lean = cheek * (1 - .57 * std::abs(side)) + .83 * strokeX;
    const double breath = warmth * std::cos(cycle * (2 * t - .456) + .21 * variation);
    // A very small vibration at the throat, strongest on the exhale.
    // Avoid shaking the entire body or disturbing a foot contact.
    const double buzz = (.42 * warmth + .58 * press) * std::sin(cycle * (21 * t + .046 * breath));

    p.shiftHip({-.056 * lean - .036 * shoulder, -.059 * warmth - .042 * sink,
                -.087 * warmth + .079 * back * warmth - .023 * sink + .017 * breath});
    p.shiftChest({shoulder + .047 * lean, -.116 * warmth - .065 * sink + .043 * lift,
                  -.088 * warmth - .078 * sink + .095 * lift + .023 * strokeZ + .032 * breath});
    p.back = p.back + V3{.031 * shoulder, .014 * sink, .033 * warmth + .131 * back * warmth + .028 * breath};
    p.haunchTwist -= 5 * lead * weight;
    p.bodyTwist += 7 * lean + 8 * lead * (b.lift - a.lift);
    p.head = p.head + V3{.337 * lean + .044 * lead * peek + .043 * strokeX,
                          -.161 * warmth - .068 * press + .071 * lift + .004 * buzz,
                          -.061 * warmth - .142 * bow + .165 * lift - .076 * sink + .068 * strokeZ
                              + .026 * breath + .008 * buzz + .044 * release};
    // Following an upper corner of the face can pull the neck long.
    // Share the last part of the reach with the shoulder girdle.
    const V3 neck = p.head - p.chest;
    const double extent = length(neck);
    if (extent > .692) {
        const double give = .052 * (1 - std::exp((.692 - extent) / .052));
        const V3 adjust = neck * ((extent - .692 - give) / extent);
        p.head = p.head - adjust * .46;
        p.shiftChest(adjust * .54);
    }
    p.face = p.face + V3{7 * invite + 9 * bow - (22 + 1.8 * variation) * lift - 10 * strokeZ
                              + .53 * buzz + 6 * release,
                          23 * lean + 6 * lead * (a.curl - b.curl) - 7 * lead * peek,
                          -9 * lean + 11 * lift + 4 * strokeX + 9 * lead * peek};
    p.squeeze += .034 * press - .017 * lift + .007 * buzz;
    p.gaze = p.gaze + V3{.86 * strokeX - .46 * lead * peek, .61 * invite + .78 * peek, .59 * warmth};
    for (int i = 0; i < 2; ++i) {
        const double s = i == ForeLeft ? 1. : -1.;
        const bool early = i == hand;
        const double when = t - (early ? 0 : .023);
        const double close = beat(when, .023, .128, .785, .964);
        const double glance = beat(when, .337, .43, .477, .587);
        const double open = (early ? .87 : .69) + .059 * variation;
        const double eyelid = close * (1 - open * glance);
        p.blink[i] += (1 - p.blink[i]) * eyelid;
        // Relax the near ear against the hand first. A little reply
        // in the far ear outlasts the pressure on the chin.
        const double fold = early ? first : next;
        const double twitch = swell(when, .371, .434, .526) + swell(when, .787, .877, .963);
        p.ears[i] = p.ears[i] + V3{7 * warmth - 11 * fold + 9 * twitch,
                                    s * (12 * warmth + 15 * fold - 8 * lift + 6 * back * warmth),
                                    s * (18 * twitch - 7 * fold) - 6 * lean};
        knead(p.legs[i], s, early ? a : b, (early ? .94 : 1.03) + .069 * variation, warmth);
    }
    tail(p, t, lead, side, back, warmth);
}
} // namespace shadow
