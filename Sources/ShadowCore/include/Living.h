#ifndef SHADOW_LIVING_H
#define SHADOW_LIVING_H

// Pure scene simulation. No window titles, input hooks, clocks, I/O or callbacks.
// All arrays belong to the caller for the duration of sc_living_step only.
#include "ShadowCore.h"
#ifdef __cplusplus
extern "C" {
#endif

enum { SCLivePetLimit=3, SCLivePropLimit=12, SCLiveScreenLimit=8, SCLiveWindowLimit=64 };
enum SCLivingPersonality {
    SCLiveNatural, SCLiveShy, SCLiveEnergetic, SCLiveChaotic, SCLiveAffectionate, SCLiveLazy, SCLiveCurious
};
enum SCLivingFurniture {
    SCLiveEmpty, SCLiveBedItem, SCLivePostItem, SCLiveFoodItem, SCLiveTunnelItem,
    SCLiveToyBoxItem, SCLiveBoxItem
};
enum SCLivingMove {
    SCLiveRest, SCLiveWalk, SCLiveRun, SCLiveAir, SCLiveHeld, SCLivePerch, SCLiveFollow
};
enum SCLivingEvent {
    SCLiveNone, SCLivePet, SCLiveLift, SCLiveToss, SCLiveJump, SCLiveFall,
    SCLiveChase, SCLiveWrestle, SCLiveCuddle, SCLiveGroom, SCLiveSteal, SCLiveSleepTogether,
    SCLiveKnock, SCLiveDizzy, SCLiveStartle, SCLiveCompete, SCLiveMimic, SCLiveZoomies,
    SCLiveBoxNap, SCLiveBed, SCLiveScratch, SCLiveEat, SCLiveTunnel, SCLiveToy, SCLiveTag,
    SCLiveHighFive, SCLiveLeapfrog, SCLiveLedgePeek, SCLiveBalance, SCLivePounce, SCLiveOrbit,
    SCLiveClimb, SCLiveSlide, SCLiveDuet, SCLiveBoop, SCLiveEventCount
};
enum SCLivingRoutine {
    SCLiveAdaptive, SCLivePlayful, SCLiveCozy, SCLiveSocial, SCLiveClassic
};
enum SCLivingFlags {
    SCLivePerches=1, SCLiveAutoEvents=2, SCLiveInteract=4, SCLivePointerPlay=8, SCLiveReduced=16
};

// Stable nonzero keys for identities. A zero key disables that slot. Slots
// 1 and 2 are free companions. Slot 0 normally mirrors the pointer follower.
typedef struct {
    uintptr_t key;
    SCPoint anchor; // preferred initial foot position in safe desktop space
    double size;
    int32_t species, personality; // SCSpecies, SCLivingPersonality
} SCLivingPet;
typedef struct {
    uintptr_t key, ledge; // ledge 0 = desktop, otherwise SCRoamSurface.key
    SCPoint anchor; // absolute bottom center. Resend unchanged while riding.
    double size;
    int32_t kind, tint; // SCLivingFurniture, RGB or -1 for default
} SCLivingItem;

typedef struct SCLivingActor {
    SCPoint anchor, ground, velocity; // anchor.y = ground.y - lift
    double lift, yaw, size, phase, eventPhase, side, opacity;
    uintptr_t ledge, prop;
    int32_t visible, driven, clip, move, event, partner, species, personality;
    int32_t lead; // 1 for the initiating actor (including solo events), 0 otherwise
} SCLivingActor;
typedef struct {
    uintptr_t key, ledge;
    SCPoint anchor;
    double size, angle, opacity, phase; // clockwise radians, 0..1, occupied event phase
    int32_t visible, kind, tint, actor, falling; // actor is -1 when unoccupied
} SCLivingProp;
typedef struct {
    double now; // monotonic seconds
    SCPoint pointer;
    uint32_t held, pressed, button; // SCButtons bits, button 0 disables pickup
    int32_t paused, flags; // SCLivingFlags. Omit unsafe displays entirely.
    const SCOutput *primary; // optional real or simulated follower
    double primaryYaw;
    const SCDisplay *screens;
    int32_t screenCount;
    const SCRoamSurface *windows; // stable key and box, perch != 0 for a usable top
    int32_t windowCount;
    const SCLivingPet *pets;
    int32_t petCount;
    const SCLivingItem *items;
    int32_t itemCount;
} SCLivingInput;

typedef struct SCLivingWorld SCLivingWorld;
SCLivingWorld *sc_living_new(uint64_t seed);
void sc_living_free(SCLivingWorld *);
void sc_living_reset(SCLivingWorld *);
// Preferences come from the host and are keyed to a particular pet in a slot.
// A zero pet key clears the slot. A zero favorite means no preferred object.
// Adaptive uses local hour 0...23. Without a host hint use the classic odds.
// Explicit requests and disabled spontaneous actions always take priority.
void sc_living_habit(SCLivingWorld *, int32_t slot, uintptr_t petKey, uintptr_t favorite,
                     int32_t routine, int32_t hour);
// Queue a single demonstration. Select -1 for an automatic partner, 0 for
// an automatic prop. Missing prerequisites leave the scene unchanged.
void sc_living_force(SCLivingWorld *, int32_t event, int32_t actor, int32_t partner, uintptr_t prop);
// Supply 3 actor and 12 prop outputs, indexed exactly like pets and items.
// Slot 0 driven=0 keeps the caller's primary output unchanged. Otherwise
// render via sc_living_act. Returned suggested time to next step is seconds.
double sc_living_step(SCLivingWorld *, const SCLivingInput *, SCLivingActor *actors, SCLivingProp *props);
#ifdef __cplusplus
}
#endif
#endif
