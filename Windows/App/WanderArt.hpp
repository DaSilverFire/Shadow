#pragma once
#include "Ui.hpp"
#include "Wander.hpp"

namespace win {
SCOutput poseWander(SCCompanion *, const Wander::Frame &, SCOptions, double now, SCPortrait &);
Studio::Paper paperLayers(const Wander::Frame &, const SCRoamPaper &, Spot, double scale);
bool drawWander(Ui &, const Cat &, const SCPortrait &, const Wander::Frame &, Spot root, const Box &clip);
} // namespace win
