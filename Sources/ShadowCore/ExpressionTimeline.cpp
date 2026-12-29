// Stateless playback of one drawn feature. The eyelids, nose and mouth may
// each have a different list. The index always addresses the caller's list.
#include "ShadowCore.h"
#include <algorithm>
#include <array>
#include <cmath>

namespace {
constexpr SCExpressionSample none{-1, SCExpressionNeutral, 0};
constexpr int first = SCExpressionSleep;
constexpr int limit = 48;

double phaseFor(int clip, double phase) {
    if (!std::isfinite(phase)) return 0;
    if (sc_clip(clip).loops) return phase - std::floor(phase);
    return std::clamp(phase, 0., 1.);
}

double closure(const SCPortrait &pose) {
    // A single wink should leave the other eye open. Use the pair's
    // common closure, after the rig has finished the squint and wink.
    if (!std::isfinite(pose.blink[0]) || !std::isfinite(pose.blink[1])) return 0;
    return std::clamp(std::min(pose.blink[0], pose.blink[1]), 0.f, 1.f);
}

int occasion(const SCPortrait &pose, double shut, int blinkFrames) {
    switch (pose.expressionClip) {
    case SCSleep:
    case SCDream:
    case SCResettle:
    case SCBelly:
        return SCExpressionSleep;
    case SCMeow:
        return SCExpressionCall; // Same action ID for dog, fox and other voices.
    default:
        // A lone closed-eye drawing holds only around peak closure.
        if (blinkFrames && shut >= (blinkFrames == 1 ? .60 : .24))
            return SCExpressionBlink;
        if (std::isfinite(pose.face.joy) && pose.face.joy >= .45f)
            return SCExpressionJoy;
        return SCExpressionNeutral;
    }
}
} // namespace

SCExpressionSample sc_expression_sample(const SCPortrait *pose, const SCExpressionKey *keys, int32_t count) {
    if (!pose || !keys || count < 1 || count > limit ||
        pose->expressionClip < 0 || pose->expressionClip >= SCClipCount) return none;

    // Keep integer durations, independent of render rate. Interleaved tracks
    // retain their relative order and their original indices.
    std::array<int, SCClipCount - first> total{};
    int blinkFrames = 0;
    for (int i = 0; i < count; ++i) {
        const auto &key = keys[i];
        if (key.track < first || key.track >= SCClipCount || key.ticks < 1 || key.ticks > 100)
            return none;
        total[key.track - first] += key.ticks;
        if (key.track == SCExpressionBlink) ++blinkFrames;
    }
    if (!total[SCExpressionNeutral - first]) return none;

    const int clip = pose->expressionClip;
    const double shut = closure(*pose);
    int track = clip;
    if (!total[track - first]) {
        track = occasion(*pose, shut, blinkFrames);
        if (!total[track - first]) track = SCExpressionNeutral;
    }

    // A blink is a sweep from open to closed, played in reverse as the eyes
    // reopen. A fully closed eyelid must hold the last frame, never wrap.
    double phase = track == SCExpressionBlink ? std::clamp((shut - .24) / .76, 0., 1.)
                                               : phaseFor(clip, pose->expressionPhase);
    // Compare to boundaries as fractions instead of multiplying and
    // truncating. Scrubbing exactly to 58/100 must land on tick 58.
    const int length = total[track - first];
    int end = 0;
    for (int i = 0; i < count; ++i) {
        if (keys[i].track != track) continue;
        end += keys[i].ticks;
        if (end == length || phase < double(end) / length)
            return {i, track, track == SCExpressionNeutral ? 1 : 0};
    }
    return none;
}
