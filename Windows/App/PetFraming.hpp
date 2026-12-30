#pragma once
#include "Ui.hpp"
#include "StudioBounds.hpp"

namespace win {
/// Where he stands in a round picture, so that a whole turn of what he does fits into it. A wagging
/// tail must neither be cut off nor move the camera.
struct Framing {
    uint64_t body = 0;
    int clip = -1;
    bool tall = false;
    int costume = SCFlourishNone, reaction = SCFlourishNone;
    SetSelection pieces{};
    Eyewear glasses = Eyewear::none;
    int headSize = 0, earSize = 0;
    GroomStyle groom;
    StudioBounds detail;
    double yaw = 0, scale = 1;
    Spot middle;
    static double first(int clip) { return clip == SCDuck ? .405 : clip == SCBoth ? .191 : .085; }
    void look(const Cat &c, int what, double to, int replay = SCFlourishNone) {
        // Back pieces use the same extra headroom as the other set props,
        // including when the rest of the outfit is not being worn.
        const auto worn = c.finish.wearing();
        const bool raised = c.finish.tall() || worn[SCSetBack];
        const auto bounds = StudioBounds::forPet(c);
        if (body == c.body && clip == what && yaw == to && tall == raised &&
            costume == c.finish.setAction() && pieces == worn && glasses == c.finish.glasses && reaction == replay &&
            headSize == c.finish.proportions[BodyShape::Head] && earSize == c.finish.proportions[BodyShape::Ears] &&
            groom == c.finish.groom && detail == bounds)
            return;
        detail = bounds;
        groom = c.finish.groom;
        headSize = c.finish.proportions[BodyShape::Head];
        earSize = c.finish.proportions[BodyShape::Ears];
        body = c.body, clip = what, yaw = to, tall = raised;
        costume = c.finish.setAction();
        pieces = worn;
        reaction = replay;
        glasses = c.finish.glasses;
        const int samples = (what == SCBoth || what == SCDuck) && !c.authored ? 1 : 24;
        const double cy = std::cos(to), sy = std::sin(to);
        // The head's contact shadow falls short of the snout and glasses in profile.
        // Use the same allowance in the editor, the outfit tiles and exported poses.
        const bool longNose = c.dachshund();
        const double snout = longNose ? .242 : c.dog ? .108 : 0.;
        const double rim = glasses == Eyewear::none ? 0. : .138;
        const double clearance = std::max(snout, rim) * (.67 + .33 * std::abs(sy));
        // No Take, Only Throw holds a ball .132 forward of the muzzle
        // with a .211 outer radius, including its seam.
        const double noseReach = reaction == SCFlourishFetch ? .36 : pieces[SCSetDetail] == SCFlourishSolo ? .245 : .04;
        double left = 0, right = 0, up = 0, down = 0;
        // A ferret's tail sweeps beyond its idle silhouette during Pretzel Twist.
        // Measure the full replay once per angle so the camera stays still during
        // play, pause and the return to idle. Use a real tile for small accents.
        constexpr int replaySamples = 36;
        const double tile = reaction ? 224. : 1.;
        for (int i = 0; i < samples + (reaction ? replaySamples : 0); i++) {
            SCPortrait p{};
            if (i < samples) {
                const double t = samples == 1 ? first(what) : double(i) / samples;
                sc_model_portrait(c.motion(), what, t, to, tile, &p);
            } else {
                const double t = double(i - samples) / replaySamples;
                sc_model_flourish(c.motion(), reaction, t, -1, first(SCIdle) + t, to, tile, &p);
                for (int j = 0; j < p.markCount; ++j) {
                    const auto &m = p.marks[j];
                    const double r = .71 * m.size * std::max(1., std::abs(m.squash));
                    left = std::max(left, r - m.at.x);
                    right = std::max(right, r + m.at.x);
                    up = std::max(up, r - m.at.y);
                    down = std::max(down, r + m.at.y);
                }
            }
            // A whippet's nose extends beyond the generic head pool. Follow
            // the tip through the sampled turn, including the singer's mic.
            if (c.family == SCSpeciesDog && !c.imported) {
                auto nose = c.nose;
                if (p.reaction == SCFlourishSnoop) {
                    SCMemeFit fit{};
                    fit.kind = p.reaction;
                    fit.tipY = float(nose[1]);
                    nose[1] -= sc_meme_pose(fit, &p);
                }
                if (const auto tip = projectFace(p, {}, nose, -2.)) {
                    const double guard = noseReach * p.span;
                    left = std::max(left, guard - tip->x);
                    right = std::max(right, guard + tip->x);
                }
            }
            for (int j = 0; j < p.poolCount; j++) {
                const double x = p.pools[j][0], y = p.pools[j][1], z = p.pools[j][2], radius = p.pools[j][3] + (j >= 7 ? .20 : .12);
                const double across = x * cy - y * sy, high = z * std::cos(p.elevation) + (x * sy + y * cy) * std::sin(p.elevation);
                const double reach = radius + (j == 2 ? clearance + detail.sides : j < 2 ? detail.back : 0.);
                left = std::max(left, (reach - across) * p.span);
                right = std::max(right, (across + reach) * p.span);
                const double crown = c.longEars() ? (tall ? .882 : .78) : (tall ? .495 : .36);
                up = std::max(up, (high + radius + (j == 2 ? crown + detail.crown : j < 2 ? detail.back : 0.)) * p.span);
                down = std::max(down, (radius - high) * p.span);
            }
        }
        const double most = c.imported ? .68 : c.finish.silhouette() ? .70 : samples == 1 ? 1.10 : .83;
        const double margin = longNose ? .862 : c.dog ? .90 : .92;
        scale = std::min(most, margin * tile / std::max({.001, left + right, up + down}));
        // The animated props also move between pose samples. Reserve a
        // further three percent at each edge for the leaves, lens and ink.
        if (reaction && reaction == costume)
            scale *= .94;
        scale /= c.finish.proportions.headroom(c.longEars());
        scale /= 1. + (groom.head ? .035 : 0) + (groom.tail ? .042 : 0) + groom.fluff * .0005;
        middle = {.5 + (left - right) * scale * .5 / tile, .5 + (up - down) * scale * .5 / tile};
    }
};
} // namespace win
