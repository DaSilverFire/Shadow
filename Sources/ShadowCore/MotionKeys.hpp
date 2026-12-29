#pragma once
// Included by Model.cpp. Motion data has no opcodes, scripts, asset references
// or clocks of its own. The ordinary animation state machine owns every slot.
#include "Model.hpp"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace shadow::authored {
inline double tangent(double a, double b) {
    return a * b <= 0 ? 0 : 2 * a * b / (a + b);
}

// A monotone Hermite curve keeps a paw on the intended side of its key.
// Split the two endpoint tangents at a held pose, never overshoot a slider.
inline double sample(const std::vector<SCMotionKey> &keys, int right, int lane, double time) {
    const auto &a = keys[right - 1], &b = keys[right];
    const double v = a.channel[lane], w = b.channel[lane], span = b.phase - a.phase;
    const double t = std::clamp((time - a.phase) / span, 0., 1.);
    if (a.curve == 2)
        return t < 1 ? v : w;
    if (a.curve == 1)
        return v + (w - v) * t;
    const auto slope = [&](int k) {
        const auto &first = keys[k - 1], &last = keys[k];
        return (double(last.channel[lane]) - first.channel[lane]) / (last.phase - first.phase);
    };
    const double mid = (w - v) / span;
    const double lo =
        right > 1 && keys[right - 2].curve != 2 ? span * tangent(slope(right - 1), mid) : 0.;
    const double hi =
        right + 1 < int(keys.size()) && b.curve != 2 ? span * tangent(mid, slope(right + 1)) : 0.;
    return v + (w - v) * t * t * (3. - 2. * t) + t * (1. - t) * (lo * (1. - t) - hi * t);
}
} // namespace shadow::authored

inline void SCModel::Motions::apply(shadow::Pose &p, int slot, double phase, bool looping) const {
    using namespace shadow;
    if (slot < 0 || slot >= SCClipCount)
        return;
    const auto &keys = frames[slot];
    if (keys.empty())
        return;
    const auto it = std::upper_bound(keys.begin(), keys.end(), phase,
                                     [](double t, const SCMotionKey &k) { return t < k.phase; });
    const int right = std::clamp(int(it - keys.begin()), 1, int(keys.size()) - 1);
    // A single-shot gesture lands back in the family's transition. A loop
    // with different end poses crossfades near the seam without a jump.
    const double entry =
        looping ? 1. : detail::eased(0., .055, phase) * (1 - detail::eased(.935, 1., phase));
    const double seam = looping ? detail::eased(.91, 1., phase) : 0.;
    double k[SCMotionChannelCount]{};
    for (int i = 0; i < SCMotionChannelCount; i++) {
        const double x = authored::sample(keys, right, i, phase);
        k[i] = entry * (x + (keys.front().channel[i] - x) * seam);
    }
    if (std::none_of(std::begin(k), std::end(k), [](double v) { return v != 0; }))
        return;
    p.face = p.face + V3{29 * k[SCMotionNod], 31 * k[SCMotionTilt], 44 * k[SCMotionLook]};
    p.gaze.x = std::clamp(p.gaze.x + k[SCMotionGazeX], -1., 1.);
    p.gaze.y = std::clamp(p.gaze.y + k[SCMotionGazeY], -1., 1.);
    p.jaw = std::clamp(p.jaw + k[SCMotionJaw], 0., 1.);
    for (int i = 0; i < 2; i++) {
        const double side = i ? -1. : 1.;
        p.blink[i] = std::clamp(p.blink[i] + k[SCMotionBlink], 0., 1.);
        const double ear = k[SCMotionEarL + i];
        p.ears[i] = p.ears[i] + V3{-36 * ear, side * 21 * ear, -side * 15 * ear};
        const double lift = k[SCMotionPawL + i], reach = k[SCMotionReachL + i];
        auto &paw = p.legs[i];
        const double target = std::max(0., lift) * .659 + std::abs(reach) * .118;
        p.shiftPaw(i, {side * .318 * lift, -.315 * lift - .351 * reach,
                       std::max(std::min(0., .169 - paw.paw.z), target + .23 * std::min(lift, 0.))});
        paw.toe.x -= 82 * lift;
        paw.toe.z += 19 * side * lift;
        const double skip = k[SCMotionFootL + i];
        p.shiftPaw(2 + i, {.069 * side * skip, .129 * skip, std::max(0., skip) * .391});
        p.legs[2 + i].toe.x += 21 * skip;
    }
    const double bow = k[SCMotionBow], sway = k[SCMotionSway], rise = k[SCMotionRise];
    p.shiftHip({-.061 * sway, 0, .073 * rise});
    p.shiftChest({.127 * sway, -.048 * bow, .132 * rise - .145 * bow});
    // A lifted wrist should lead the elbow. Reconstruct the bend from
    // the two bind lengths, with a gentle blend onto the planted gait.
    for (int i = 0; i < 2; i++) {
        const double lift = k[SCMotionPawL + i];
        if (lift <= 0. || upper[i] <= 0. || lower[i] <= 0.)
            continue;
        auto &arm = p.legs[i];
        const auto line = arm.paw - arm.root;
        const double d = std::max(.01, length(line));
        const auto axis = line * (1. / d);
        const double along =
            std::clamp((upper[i] * upper[i] - lower[i] * lower[i] + d * d) / (2 * d), .08 * d, .92 * d);
        const double depth = std::sqrt(std::max(.003, upper[i] * upper[i] - along * along));
        const V3 pole{i ? -.32 : .32, .84, -.47};
        const auto out = pole - axis * dot(axis, pole);
        const V3 elbow = arm.root + axis * along + out * (depth / std::max(.001, length(out)));
        arm.bend = arm.bend + (elbow - arm.bend) * detail::eased(0., .68, lift);
    }
    p.head = p.head + V3{.17 * sway, -.093 * bow, .16 * rise - .179 * bow};
    p.face.x += 11 * bow;
    p.bodyTwist += 12 * sway;
    p.haunchTwist -= 5 * sway;
    p.offset.z += .47 * std::max(0., k[SCMotionHop]);
    // Compensate the lowest contact so a side lean never drives a
    // planted foot into the ground. Keep the original jump height.
    const auto ground = [&](V3 angles) {
        const auto basis = matrix(turnBy(angles.x, angles.y, angles.z));
        double z = 100;
        for (const auto &leg : p.legs)
            z = std::min(z, (basis * (leg.paw - p.pivot)).z);
        return z;
    };
    if (k[SCMotionPitch] || k[SCMotionRoll] || k[SCMotionTwist]) {
        const double from = ground(p.turn);
        p.turn = p.turn + V3{13 * k[SCMotionPitch], 14 * k[SCMotionRoll], 37 * k[SCMotionTwist]};
        p.offset.z += std::clamp(from - ground(p.turn), -.26, .54);
    }
    p.squeeze = std::clamp(p.squeeze + .113 * k[SCMotionSquash], -.09, .16);
    // Rotate each tangent, never an absolute vertex or a stretched tail.
    if (k[SCMotionTail] || k[SCMotionRaise] || k[SCMotionCurl]) {
        V3 prior{}, point{};
        for (int j = 0; j < tailJoints; ++j) {
            const double u = (j + .5) / tailJoints;
            const auto before = p.tail[j];
            const auto bend = matrix(turnBy(32 * k[SCMotionRaise] + 54 * u * k[SCMotionCurl], 0,
                                            47 * k[SCMotionTail] * (.41 + .59 * u)));
            point = point + bend * (before - prior);
            p.tail[j] = point;
            prior = before;
        }
    }
}

static std::unique_ptr<SCModel> borrowActor(const SCModel *source) {
    // A draft actor only needs the immutable bind data and motion tables,
    // not a fresh decode of the same ten megabyte body on every edit.
    auto m = std::make_unique<SCModel>();
    m->data = source->data;
    m->size = source->size;
    std::memcpy(m->name, source->name, sizeof m->name);
    m->dog = source->dog;
    m->species = source->species;
    m->speciesVersion = source->speciesVersion;
    m->rig = source->rig;
    m->clips = source->clips;
    m->tracks = source->tracks;
    m->purr = source->purr;
    m->samples = source->samples;
    m->mesh = source->mesh;
    m->mesh.name = m->name;
    m->tailLength = source->tailLength;
    m->earDrop = source->earDrop;
    m->earFold = source->earFold;
    m->earCrown = source->earCrown;
    m->standing = source->standing;
    m->riseAt = source->riseAt;
    m->strideMiddle = source->strideMiddle;
    return m;
}

SCModel *sc_motion_actor(const SCModel *source, const SCMotionKey *keys, int32_t count) {
    if (!source || !keys || count < 2 || count > 4096)
        return nullptr;
    auto bank = std::make_unique<SCModel::Motions>();
    for (int i = 0; i < 2; ++i) {
        if (source->rig.arm[i] >= 0)
            bank->upper[i] = source->rig.length[source->rig.arm[i]];
        if (source->rig.forearm[i] >= 0)
            bank->lower[i] = source->rig.length[source->rig.forearm[i]];
    }
    for (int i = 0; i < count; i++) {
        const auto &key = keys[i];
        if (key.clip < 0 || key.clip >= SCClipCount || key.curve < 0 || key.curve > 2 ||
            !(key.phase >= 0 && key.phase <= 1))
            return nullptr;
        auto &values = bank->frames[key.clip];
        if (values.size() >= 181 || (!values.empty() && key.phase - values.back().phase < .0001f))
            return nullptr;
        for (const float v : key.channel)
            if (!(v >= -1.f && v <= 1.f))
                return nullptr;
        values.push_back(key);
    }
    for (const auto &track : bank->frames)
        if (!track.empty() && (track.size() < 2 || track.front().phase != 0 || track.back().phase != 1))
            return nullptr;
    auto m = borrowActor(source);
    m->edits = std::move(bank);
    return m.release();
}
int32_t sc_motion_key_count(const SCModel *m, int32_t clip) {
    if (!m || !m->edits || clip < 0 || clip >= SCClipCount)
        return 0;
    return int32_t(m->edits->frames[clip].size());
}
