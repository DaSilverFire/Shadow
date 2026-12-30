#ifndef SHADOW_LIVING_MOTION_H
#define SHADOW_LIVING_MOTION_H

// Included by ShadowCore.h after Living.h. One persistent companion per body.
// Bind its model with sc_use_model first. Supply the simulation's monotonic
// clock in seconds, then call sc_portrait normally. Anchor already accounts
// for lift. Carry the physics frame's size in the same units as its anchor.
// Use sc_step directly for a pointer-led pet when frame.driven is zero.
#include "ShadowCore.h"
#ifdef __cplusplus
extern "C" {
#endif
struct SCLivingActor;
SCOutput sc_living_act(SCCompanion *engine, SCOptions options,
                       const struct SCLivingActor *frame, double now);
#ifdef __cplusplus
}
#endif

#endif
