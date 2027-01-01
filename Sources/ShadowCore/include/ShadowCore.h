#ifndef SHADOW_CORE_H
#define SHADOW_CORE_H
// Plain C ABI for the AppKit and Win32 adapters. No input hooks in this library.
#include <stdint.h>
#include "NewYear.h"
#ifdef __cplusplus
extern "C" {
#endif

enum SCClip {
    SCIdle,
    SCWalk,
    SCRun,
    SCSit,
    SCLoading,
    SCLie,
    SCSleep,
    SCWake,
    SCLeft,
    SCRight,
    SCBoth,
    SCSpin,
    SCPurr,
    SCStretch,
    SCMeow,
    SCRoll,
    SCWobble,
    SCYarn,
    SCListen,
    SCGroom,
    SCLower,
    SCRise,
    SCTiptoe,
    SCTrot,
    SCCanter,
    SCQuick,
    SCGrip,
    SCCarry,
    SCCurl,
    SCUncurl,
    // From here on only the live cat can do it. There are no sheets of these.
    SCYawn,
    SCScratch,
    SCTailChase,
    SCKnead,
    SCDream,
    SCBelly,
    SCResettle,
    SCStalk,
    SCPounce,
    SCType,
    SCGroove,
    SCPerk,
    SCEat,
    SCYum,
    SCLeap,
    SCPeek,
    // Other ways to end a spin.
    SCTrip,
    SCTeeter,
    SCCoin,
    SCCopter,
    SCTimber,
    // Answers to gestures. The first half of each of the six is played by the fingers.
    SCPuff,
    SCTiny,
    SCRear,
    SCDuck,
    SCHuddle,
    SCStar,
    SCBoop,
    SCWonder,
    SCClipCount
};
enum SCButtons { SCPrimary = 1, SCSecondary = 2, SCMiddle = 4 };
// Something picked up inside our own window. Whatever is dragged with the button down needs no
// telling: he holds on to it as he would to a note.
// SCHoldDrag marks a confirmed pointer drag that lacks a reliable press edge.
// It reports SCHoldNote in SCOutput, like an ordinary primary-button drag.
enum SCHold { SCHoldNothing, SCHoldNote, SCHoldBall, SCHoldDrag };
enum { SCRingCount = 3 };
// Sound events have their own namespace. Older adapters only recognize the
// two feline cues and will stay quiet when the pet is a dog.
enum SCVoiceCue {
    SCVoicePurr = SCPurr, SCVoiceMeow = SCMeow, SCVoiceBark = 256, SCVoicePant,
    SCVoiceYip, SCVoiceChuckle, SCVoiceSniff, SCVoiceThump,
    SCVoiceTwitter, SCVoiceTrill, SCVoiceChitter, SCVoicePatter,
    SCVoiceWhistle, SCVoicePeep, SCVoiceDook, SCVoiceRustle,
    SCVoiceHowl, SCVoiceHuff, SCVoiceGrunt, SCVoiceHum
};

typedef struct {
    const char *key;
    const char *title;
    const char *category;
    double seconds;
    int32_t frames, headings, offset, loops;
} SCClipInfo;

// Desktop coordinates increase rightward and downward, with arbitrary origins.
// The adapters use macOS points and Windows physical pixels respectively.
typedef struct {
    double x, y;
} SCPoint;
typedef struct {
    double left, top, width, height;
} SCDisplay;
typedef struct {
    double size;        // his size in logical units. Smaller than the settings allow on a menu
    double speed;       // animation rate
    double sensitivity; // pursuit and gesture scale
    double idleDelay;   // real seconds before sitting
} SCOptions;
// One place the mouse reported on its way.
typedef struct {
    double at; // seconds, on the same clock as SCInput.now
    SCPoint p;
} SCSample;
enum { SCTrailCount = 24 };
typedef struct {
    double now; // monotonic seconds
    SCPoint pointer;
    SCDisplay screen; // display under the pointer
    double scale;     // 1 for AppKit points, monitor DPI / 96 for Windows
    uint32_t held;    // live button bit mask
    uint32_t pressed; // edges, including clicks shorter than the display tick
    double scroll;    // points scrolled since the last step. Positive moves down the page
    int32_t hold;     // SCHold, for something picked up inside our own window
    // Movement since the last step, oldest first, so that a quick shake reads the
    // same on a 60 Hz display as on a 120 Hz one. Used for this step and dropped.
    const SCSample *trail;
    int32_t trailCount;
} SCInput;
// A ring on the floor where a paw landed.
typedef struct {
    SCPoint at;
    SCPoint way;  // unit direction of the paw across the screen
    double age;   // 0..1, or -1 when unused
    double reach; // 1 for one paw, larger for two
} SCRing;
typedef struct {
    SCPoint anchor;
    double tile; // entire common sprite cell, in desktop units
    double velocity;
    double phase;
    double mix;      // alpha of the incoming frame
    double opacity;  // entrance/resume fade
    double nextTick; // seconds until suggested refresh
    int32_t clip, heading, frame, sprite, previous;
    int32_t cue;     // -1 or SCVoiceCue. Consumed once, never replayed on pause.
    SCPoint hotspot; // true system position, never written to
    SCPoint paws;    // where his forepaws reach as drawn. Meets the hotspot at rest
    double marker;   // 0..1 while his paws are away from the pointer
    SCRing rings[SCRingCount];
    // Weight. Apply about the anchor when drawing, with y measured upward from it.
    double shear;    // sideways travel per unit of height
    double stretch;  // vertical scale, close to 1
    double lift;     // desktop units off the floor
    int32_t holding; // SCHold
    double grasp;    // 0..1 as the paws close on it
    double speech;   // 0..1 while a meow is being said out loud
    SCPoint crown;   // just above the ears, for the speech bubble
    // Fast asleep, or listening to music, he does the same thing over and over: after how
    // many seconds that comes round again, and his little signs. 0 at any other time.
    double breath, snore;
    double beat; // and how far apart the pictures of it may be
    int32_t boxed; // 1 while the front of his box is in front of him
} SCOutput;

// What goes on around him, besides the mouse. Tell him whenever any of it changes.
typedef struct {
    int32_t tricks; // 1 lets him do things of his own accord now and then
    int32_t music;  // 1 for player activity, 2 while following a selected live beat
    int32_t tired;  // 1 while the battery is low
    uint32_t typed; // keys pressed so far. How many, never which
} SCWorld;

// Something in our own window that he would rather have than the pointer. He goes for it
// once the mouse lies still, and comes back as soon as it moves.
enum SCLureKind {
    SCLureNone,
    SCLureFood,  // eats until it is gone
    SCLurePrey,  // creeps up on it and pounces
    SCLureWings, // watches it from below, and leaps when it comes near
    SCLureBox    // gets in, and has a look over the edge
};
typedef struct {
    int32_t kind;
    SCPoint at;  // on the floor, or the floor below it
    double high; // how far up in the air it is
} SCLure;

// Another app has the pointer: a game, or one with a cursor of its own. He leaves it alone
// and goes somewhere else, whatever the mouse does. Called back, he runs up to the pointer.
enum SCErrandKind {
    SCErrandNone,
    SCErrandLeave, // runs to `at`, which is out of sight
    SCErrandWatch  // runs to `at`, sits down there and watches
};
typedef struct {
    int32_t kind;
    SCPoint at;      // where his paws are to be
    SCPoint look;    // the middle of what he watches. He turns to it
    SCPoint eye;     // the spot he looks at right now, such as the arrow in it
    uint32_t pressed; // clicks and keys so far. How many, never which
} SCErrand;

// ---- Gestures on a trackpad --------------------------------------------------
// Where one finger is, in millimetres to the right and down. It keeps its number for as
// long as it stays there.
typedef struct {
    int32_t id;
    double x, y;
} SCFinger;
enum SCGestureKind {
    SCGestureNone,
    SCGesturePinch,     // two fingers, apart or together
    SCGestureTwist,     // two fingers, round each other
    SCGestureSwipe,     // three or more, side by side
    SCGestureGather,    // four or more, apart or together
    SCGestureDoubleTap, // two fingers, twice
    SCGestureTripleTap  // three fingers, once
};
typedef struct {
    int32_t kind;
    int32_t live;    // 1 while the fingers are at it
    uint32_t serial; // another one for each gesture
    double at;       // when it began, on the same clock as SCInput.now
    double zoom;     // how much further apart they are, as a natural logarithm
    double turn;     // radians, clockwise
    SCPoint slide;   // millimetres. Either across, or up and down
} SCGesture;
typedef struct SCFingers SCFingers;
SCFingers *sc_fingers_create(void);
void sc_fingers_destroy(SCFingers *);
// All the fingers on the pad, on every report, and once more when there are none left.
void sc_fingers_frame(SCFingers *, double now, const SCFinger *fingers, int32_t count);
// The system scrolls with what they are doing. Then it is nothing else.
void sc_fingers_scrolled(SCFingers *);
SCGesture sc_fingers_read(const SCFingers *);

typedef struct SCCompanion SCCompanion;
SCCompanion *sc_create(uint64_t seed);
void sc_destroy(SCCompanion *);
void sc_reset(SCCompanion *);
// -1 outside a pointer drag. The gesture locks until release. Its next
// style survives a reset. These values don't change stored clip IDs.
enum SCDragStyle { SCDragHangOn, SCDragBellySlide, SCDragLowTug, SCDragTwoPaws, SCDragCount };
int32_t sc_drag_style(const SCCompanion *);
// Choose the next gesture for a rehearsal. Does not change an active grip.
void sc_drag_start_at(SCCompanion *, int32_t style);
// 0 keeps beside the visible arrow, 1 pins the paws to the pointer, 2 follows
// it on a short lead with the arrow hidden. Input always goes to the OS target.
void sc_cursor_mode(SCCompanion *, int mode);
// Change while visible, preserving the current gesture, facing and ground anchor.
void sc_retarget(SCCompanion *, int mode, double size);
void sc_request(SCCompanion *, int32_t clip);
// Normalized output level after a hardware volume event (mute = 0).
// Consecutive events resize the current bubble without replaying the call.
void sc_volume_level(SCCompanion *, double level);
// Live activity is level-triggered. End it as soon as the last load finishes.
// A chase uses the same seated pose but supplies its own orbiting miniatures.
enum SCWaitStyle { SCWaitOff, SCWaitSpinner, SCWaitChase, SCWaitLongDog };
void sc_loading(SCCompanion *, int32_t style);
// Rehearse the balloon trick on his next free step, without a real window close.
// This is a layer on the current stride, so it needs no extra clip in the cat file.
void sc_pop(SCCompanion *);
// True during the burst, for synchronizing a local sound effect.
int sc_pop_visible(const SCCompanion *);
void sc_tell(SCCompanion *, SCWorld); // tricks are on, and all else quiet, until told
// Optional seat clear of a text field, in screen points at the pet's feet.
// Send before each desktop step while wanted. The real pointer stays in SCInput.
void sc_make_room(SCCompanion *, SCPoint seat);
// Total quiet seconds before sleep, including the standing and sitting phases.
// Zero keeps the original coupled timing. SCOptions retains its existing layout.
void sc_nap_after(SCCompanion *, double seconds);
void sc_lure(SCCompanion *, SCLure);  // where it is now, for as long as it is there
void sc_send(SCCompanion *, SCErrand); // until told otherwise
void sc_gesture(SCCompanion *, SCGesture); // the latest there was, on every step
// The next time he appears he comes running in from here, rather than being there at once.
void sc_enter(SCCompanion *, SCPoint from);
// On show, large, in a window of ours. He keeps his place on his feet, has an eye on this
// spot of the glass in front of him, and does something of his own now and then.
void sc_show(SCCompanion *, int on, SCPoint eye);
// Contact on the Pets portrait only. side and up range from -1 to 1
// relative to the face. back ranges from 0 at the cheek to 1 over the hips.
// Renew on each stroke. The animation releases gently when contact stops.
void sc_pet(SCCompanion *, double side, double up, double back);
// Short skeletal overlays. Existing clip IDs, track layouts and SCOutput
// stay stable. A new click, drag or higher-priority action interrupts one.
enum SCFlourish {
    SCFlourishNone, SCFlourishPeek, SCFlourishHook, SCFlourishWave,
    SCFlourishHop, SCFlourishSnuggle, SCFlourishPlay,
    // Values 7–9 are reserved for the three sprint finishes.
    SCFlourishSneeze = 10, SCFlourishCatch, SCFlourishKiss, SCFlourishShow,
    // Wearables stay out of the random greeting deck. Preserve saved numeric IDs.
    SCFlourishGnarp = 14, SCFlourishKeys, SCFlourishBanana, SCFlourishToast,
    SCFlourishGeeble, SCFlourishWow, SCFlourishFetch, SCFlourishSnoop,
    SCFlourishBongo, SCFlourishHuh, SCFlourishSip, SCFlourishBonk,
    SCFlourishSong, SCFlourishDive, SCFlourishPhone, SCFlourishLeaves,
    SCFlourishStack, SCFlourishCarrot, SCFlourishMagic, SCFlourishMoon,
    SCFlourishBamboo, SCFlourishBee, SCFlourishSushi, SCFlourishLantern,
    SCFlourishBin, SCFlourishCookie, SCFlourishSplash, SCFlourishSleuth,
    SCFlourishCheer, SCFlourishSolo, SCFlourishDiver, SCFlourishSpa,
    SCFlourishDisco, SCFlourishTwist,
    SCFlourishScholar, SCFlourishRanger, SCFlourishEmber, SCFlourishDaisy,
    SCFlourishWire, SCFlourishTrick, SCFlourishFloat, SCFlourishTropics,
    SCFlourishForage, SCFlourishRelay, SCFlourishMarshal, SCFlourishRose,
    SCFlourishPicnic, SCFlourishDash, SCFlourishCinema, SCFlourishParade,
    SCFlourishMidnight, SCFlourishWayfinder, SCFlourishBeekeeper, SCFlourishSnug,
    SCFlourishCount
};
double sc_flourish_seconds(int32_t kind);
void sc_flourish(SCCompanion *, int32_t kind, double side);
int32_t sc_flourish_active(const SCCompanion *);

// Voluntary tricks, numbered 1…sc_trick_count() in their own namespace.
// These are shared by all movement families. No clip or costume is required.
// Phase and peak are normalized. The sign of side chooses the leading paw.
enum SCTrick {
    SCTrickNone, SCTrickPeekaboo, SCTrickHighFive, SCTrickTiptoe, SCTrickCurtsy,
    SCTrickStarJump, SCTrickWiggle, SCTrickBalance, SCTrickHeartPaws
};
int32_t sc_trick_count(void);
const char *sc_trick_name(int32_t kind);
double sc_trick_seconds(int32_t kind);
double sc_trick_peak(int32_t kind);
// Request one performance before sc_step. A click, drag or movement takes
// priority. Returns to idle at the end. Active is zero outside the action.
void sc_trick(SCCompanion *, int32_t kind, double side);
int32_t sc_trick_active(const SCCompanion *);
// Audio IDs are stable across both adapters and the offline PCM bank.
enum SCEffectID {
    SCFXNone = 0,
    SCFXPaw, SCFXPaws, SCFXRoll, SCFXSpin, SCFXLand, SCFXPop,
    SCFXNibble, SCFXBoop, SCFXLeap, SCFXStretch, SCFXHighPing, SCFXLowPing,
    SCFXTonic, SCFXThird, SCFXFifth, SCFXSixth, SCFXChord, SCFXSniff,
    SCFXDrumL, SCFXDrumR, SCFXFlam, SCFXQuestion, SCFXClink, SCFXSqueak,
    SCFXYipUp, SCFXYipDown, SCFXSnow, SCFXShutter, SCFXLeaves, SCFXFlip,
    SCFXCrunch, SCFXChime, SCFXDough, SCFXBuzz, SCFXTin, SCFXBubble,
    SCFXRustle, SCFXTwinkle, SCFXClap,
    SCFXCount
};
enum { SCSoundRate = 24000, SCSoundTakes = 3 };
// Zero-initialize per engine. Retain the last sampled phase between ticks.
typedef struct { int32_t kind; double phase; } SCTrickSound;
int32_t sc_sound_trick(const SCCompanion *engine, SCTrickSound *track);
// Mono PCM16. A null output queries the frame count. Zero indicates unavailable
// data, an incompatible cue, or an undersized output buffer.
int32_t sc_sound_effect(const void *bytes, int32_t length, int32_t effect, int32_t take,
                        int16_t *out, int32_t capacity);
int32_t sc_sound_voice(const void *bytes, int32_t length, int32_t family, int32_t cue,
                       const char *pet, double speed, int16_t *out, int32_t capacity);

// Progress for optional sound accents. Values 1–6 and 10–67 are SCFlourish.
// Free Roam reports the equivalent wearable cue and its performance phase
// only when the act has a sound track. It never equips the wearable.
enum { SCBrakeFinish = 7, SCSlideFinish, SCBounceFinish };
int32_t sc_motion_progress(const SCCompanion *, double *phase);
// Start a short trip beyond an outer screen edge. The regular follow
// controller runs out and back. Supply a pose only during the reveal.
int sc_edge_depart(SCCompanion *, SCPoint destination);
void sc_edge_pose(SCCompanion *, int32_t kind, double phase, double side, double idlePhase,
                  SCPoint anchor, double yaw);
void sc_edge_return(SCCompanion *);
int sc_edge_away(const SCCompanion *);
// Vertical zoomies. The adapter controls distance and wraps the same
// surface at the top and bottom. Finish is 0 to run or 1...3 to land.
void sc_sprint_pose(SCCompanion *, double phase, double speed, SCPoint anchor, double yaw,
                    int32_t finish, double endingPhase);
// Carry on from exactly where another companion is, `shift` further along. It lets
// the one in a window and the one on the desktop be the same cat.
void sc_take_over(SCCompanion *, const SCCompanion *from, SCPoint shift);
SCOutput sc_step(SCCompanion *, SCOptions options, SCInput input);
// Drawing app only. Same pursuit and hotspot, no click, yarn, shake or wheel reactions.
SCOutput sc_art_step(SCCompanion *, SCOptions options, SCInput input);
// Play one performance on the spot, eased out of whatever he was doing before.
SCOutput sc_act(SCCompanion *, SCOptions options, int32_t clip, double phase, SCPoint anchor, double yaw,
                double now);
SCOptions sc_defaults(void);
SCOptions sc_sanitize(SCOptions options);
int32_t sc_clip_count(void);
int32_t sc_sheet_count(void); // the first so many of them have sprite sheets
SCClipInfo sc_clip(int32_t clip);
int32_t sc_frame(int32_t clip, double phase);
int32_t sc_sprite(int32_t clip, int32_t heading, int32_t frame);
double sc_pivot_y(void);
int32_t sc_tile_side(void);
int32_t sc_sprite_count(void);
double sc_tile_for_size(double size);
int32_t sc_display_at(SCPoint point, const SCDisplay *displays, int32_t count);
// Extend along the pointer's row and column through adjacent displays. The
// returned rectangle is for edge easing only, never for choosing a monitor.
SCDisplay sc_cursor_bounds(SCPoint point, SCDisplay display, const SCDisplay *displays, int32_t count);
SCPoint sc_tile_origin(SCPoint anchor, double tile);

// ---- Drawing him live ------------------------------------------------------
// Species and skeleton are independent. A fox uses the canine head and
// a rabbit uses the round face, each with its own sounds and acting.
enum SCSpecies {
    SCSpeciesCat, SCSpeciesDog, SCSpeciesFox, SCSpeciesRabbit,
    SCSpeciesRedPanda, SCSpeciesRaccoon, SCSpeciesOtter, SCSpeciesFerret,
    SCSpeciesSquirrel, SCSpeciesSkunk, SCSpeciesHamster, SCSpeciesGuineaPig,
    SCSpeciesWolf, SCSpeciesBear, SCSpeciesCount
};
// A model file holds one cat: his shape, bones, paint and movements. The engine
// poses him from it on every step, and an adapter draws the result with nothing
// more than a skinned mesh, small texture maps and a handful of soft shadows.
typedef struct SCModel SCModel;
typedef struct {
    // In a dyed part, uv holds the colour of this spot instead: 256 times red plus
    // green, and blue, each a whole number from 0 to 255.
    float position[3], normal[3], uv[2];
    uint8_t bones[4], weights[4]; // the weights add up to 255
} SCVertex;
typedef struct {
    uint32_t first, count, paint, unused; // a run of indices, three to a triangle
} SCPart;
// By the angle of the surface, by a map, in one colour, or by the angle and then dyed
// spot by spot. The last two belong to no part: the line around him, and the colour that
// a page of his is painted in, which goes with his eyes.
enum SCPaintKind { SCPaintByAngle, SCPaintByMap, SCPaintFlat, SCPaintDyed, SCPaintOutline, SCPaintPage };
typedef struct {
    uint32_t kind, picture, unused[2];
    float colour[4];
} SCPaint;
typedef struct {
    const char *name;
    const SCVertex *vertices;
    const uint32_t *indices;
    const SCPart *parts;
    const SCPaint *paints;
    const uint8_t *pictures; // square, RGBA, top row first, one after another
    int32_t vertexCount, indexCount, partCount, paintCount, pictureCount, pictureSide, boneCount;
} SCMesh;
SCModel *sc_model_open(const char *utf8path);
// An independent animation guide. A short-tailed actor can animate a body
// with a full brush without changing any shared template.
SCModel *sc_model_actor(const char *utf8path, int32_t tailJoints);
// Authored poses are bounded additions to a family gesture. They never
// change the cursor anchor, rig, clip timing or event priorities.
// 0 = smooth, 1 = linear, 2 = hold. All values are normalized to [-1, 1].
enum SCMotionChannel {
    SCMotionNod, SCMotionTilt, SCMotionLook, SCMotionEarL, SCMotionEarR,
    SCMotionBlink, SCMotionJaw, SCMotionGazeX, SCMotionGazeY, SCMotionTail,
    SCMotionCurl, SCMotionRaise, SCMotionPawL, SCMotionPawR, SCMotionReachL,
    SCMotionReachR, SCMotionFootL, SCMotionFootR, SCMotionBow, SCMotionSway,
    SCMotionRise, SCMotionHop, SCMotionTwist, SCMotionRoll, SCMotionPitch,
    SCMotionSquash, SCMotionChannelCount
};
typedef struct {
    int32_t clip, curve;
    float phase;
    float channel[SCMotionChannelCount];
} SCMotionKey;
// Creates a private, immutable actor and copies the given keys. As with
// sc_model_load, the owner of the source buffer must outlive this actor.
SCModel *sc_motion_actor(const SCModel *source, const SCMotionKey *keys, int32_t count);
int32_t sc_motion_key_count(const SCModel *, int32_t clip);
enum SCSpecies sc_model_species(const SCModel *);
// Choose by body, independent of the selected animation family or nickname.
// A null body preserves the generic behavior for an imported mesh.
int32_t sc_wait_style(const SCModel *body, int32_t requested, int32_t reduced);
// Legacy bit for the canine rig. Foxes use it for the muzzle and eye geometry.
int sc_model_is_dog(const SCModel *);
int32_t sc_tail_joints(const SCModel *);
// Fit a local, already decoded mesh once in the neutral Shadow bind space.
// Existing four-joint weights are retained unless mode is SCBindSolid.
// Quarter turns rotate about Z. A zero weight sum requests automatic binding.
enum SCBindMode { SCBindAuto, SCBindNamed, SCBindSolid };
int sc_model_fit(const SCModel *guide, SCVertex *points, int32_t count,
                 const uint32_t *indices, int32_t indexCount,
                 int32_t mode, int32_t quarterTurns, double scale);
// Lightweight picker lookup. Reads the idle row without loading a mesh.
// 1 for a dog, 0 for a cat, -1 if the row cannot be read.
int sc_model_file_is_dog(const char *utf8path);
int sc_model_is_dog_in(const void *file, uint64_t size); // the same from memory
enum { SCPurrSampleRate = 24000 };
// Signed mono PCM. Returns the required sample count. A null or short buffer
// is left alone. Dogs and files without a purr return zero.
int32_t sc_model_purr(const SCModel *, double speed, int16_t *pcm, int32_t capacity);
// The common input slot with this pet's actual Action title. The title
// stays valid until the model is closed.
SCClipInfo sc_model_clip(const SCModel *, int32_t clip);
// The same from memory, which has to stay there until the model is closed.
SCModel *sc_model_load(const void *file, uint64_t size);
// A verified packed file is decompressed into storage owned by the model.
// -1 retains its own tail, otherwise the tail follows the visible template.
SCModel *sc_model_load_actor(const void *file, uint64_t size, int32_t tailJoints);
void sc_model_close(SCModel *);
SCMesh sc_model_mesh(const SCModel *); // valid until the model is closed
uint32_t sc_model_ink(const SCModel *); // 0xRRGGBB, dominant coat for the pop, before creator dye

// Creator designs share an existing pet's rig, topology and actions. Enumerate
// from 1 through sc_look_count(). Persist key, never the menu position.
typedef struct {
    const char *key, *title, *base;
    uint32_t coat, iris, otherIris, accent, outline;
    int32_t dog;
} SCLookInfo;
int32_t sc_look_count(void);
SCLookInfo sc_look_info(int32_t index);
// Build once per coat change. tint=-1 uses the artist's colour. The output
// has the original ordering, weights and UVs except for the dyed fur parts.
// A mismatched base or a short buffer is untouched and returns zero.
int sc_model_look(const SCModel *, int32_t index, int32_t tint, SCVertex *out, int32_t capacity);
// The colour of his page, 0 to 1 each, without opening the rest of his file. 0 if he has none.
int sc_model_page(const char *utf8path, float rgb[3]);
int sc_model_page_in(const void *file, uint64_t size, float rgb[3]);

enum { SCBoneLimit = 64, SCPoolLimit = 16, SCMarkLimit = 16 };
enum SCMarkKind {
    SCMarkStar,
    SCMarkHeart,
    SCMarkSnooze,
    SCMarkRipple,
    SCMarkWheel,
    SCMarkNote,
    SCMarkBolt,
    SCMarkBattery,
    SCMarkStreak,
    SCMarkPuff,
    SCMarkQuestion,
    SCMarkKindCount
};
typedef struct {
    SCPoint at;    // desktop units from the anchor, y down
    double size;   // side of its square picture
    double squash; // 1, or -1 when mirrored
    double angle;  // radians, clockwise
    double alpha;
    int32_t kind, behind; // behind him, or in front
} SCMark;
// Optional details for the live iris and muzzle material. The matching eye,
// lid and jaw motion is already in the skin matrices on both platforms.
typedef struct {
    float pupil;  // -1 intent, 0 original, 1 dilated
    float glint;  // catchlight, unless the user chose their own
    float joy;    // cheeks and corners of the mouth
    float jaw;    // mouth opening, from the solved performance
    float articulation; // -1 licking, 0 relaxed, 1 rounded call
} SCFace;
typedef struct {
    float skin[SCBoneLimit][12]; // rows of a 3 by 4 for each bone: rest to pose, in model units
    float pools[SCPoolLimit][5]; // shade on the floor: x, y, z, radius, weight
    SCMark marks[SCMarkLimit];
    SCPoint anchor;   // where on the desktop his root stands
    SCPoint head;     // from the anchor. The z's of his sleep go where it goes
    double desk;      // 0..1 as he gets out a keyboard of his own, in front of his paws
    double keys[2];   // 0..1 how far his left and right paw are down on it
    double lift;      // how far he is off the floor. Already part of the pose
    double yaw;       // to turn the model by about its upright, positive to screen right
    double span;      // desktop units to one model unit
    double elevation; // radians the camera looks down from
    int32_t boneCount, poolCount, markCount;
    SCFace face;
    // Short-lived ink splash, in animation seconds from impact. Clients
    // drawing it replace the fallback puff marks while impactAlpha > 0.
    float impactAge, impactAlpha;
    int32_t reaction;     // current wearable reaction, 0 otherwise
    float reactionPhase;  // normalized, no independent renderer clock
    int32_t expressionClip;
    float blink[2];
    double expressionPhase;
} SCPortrait;

// Beat tracking operates on a selected game's audio only, supplied by the adapter.
// No samples retained. Serialize access to a detector, using one monotonic clock.
typedef struct SCRhythm SCRhythm;
typedef struct { double phase, strength, bpm; } SCBeat; // phase 0..1 spans two beats
SCRhythm *sc_rhythm_new(void);
void sc_rhythm_free(SCRhythm *);
void sc_rhythm_audio(SCRhythm *, const float *interleaved, int32_t frames, int32_t channels, double rate, double endTime);
SCBeat sc_rhythm_beat(const SCRhythm *, double now);
void sc_rhythm_pose(const SCModel *, SCBeat beat, double mix, SCPortrait *picture);

// Dogs have a hinged chin and a tongue. Build once from the fitted vertices
// (including any creator look). Release the temporary mesh after GPU upload.
// The original 48 joints and all vertices in the file stay unchanged.
typedef struct SCMuzzle SCMuzzle;
// Native profile of the visible mesh. Alternate movement or a nickname
// never changes its mouth. Values live only in the one-time GPU fit.
enum SCMouthProfile { SCMouthStandard, SCMouthAxolotl, SCMouthGecko, SCMouthTurtle, SCMouthCapybara };
typedef struct { float tipY, reach, width; int32_t profile; } SCSnout;
typedef struct {
    SCSnout fit;
    const SCVertex *vertices;
    const uint32_t *indices; // replacement head first, then lips, lining and tongue
    int32_t vertexCount, headCount, mouthCount;
} SCMuzzleMesh;
SCMuzzle *sc_muzzle_make(const SCModel *, const SCVertex *fitted, int32_t count, SCMuzzleMesh *out);
void sc_muzzle_free(SCMuzzle *);
// Write temporary transforms after the original joints on a drawing copy.
// Never pass the expanded copy back to the motion engine.
void sc_muzzle_pose(SCSnout, SCPortrait *drawing);

// Optional species-specific costumes. Upload once using SCVertex's dyed
// colour channels. Five unweighted prop slots move on a drawing copy only.
typedef struct SCMemeKit SCMemeKit;
typedef struct {
    int32_t kind;
    float crown, width, tipY, back;
} SCMemeFit;
typedef struct {
    SCMemeFit fit;
    const SCVertex *vertices;
    const uint32_t *indices;
    int32_t vertexCount, indexCount;
} SCMemeMesh;

// Celebration accessories use PetTrim's swatches. Cape vertices reserve
// negative uv[1] for distance down the cloth. The caller copies the result
// once into its normal accessory buffer before releasing the owner.
typedef struct SCGala SCGala;
typedef struct {
    uint8_t fireworks, sparkler, year, confetti, firework, clock, tuxBow;
} SCGalaItems;
SCGala *sc_gala_make(const SCMesh *, int32_t canine, SCGalaItems, SCMemeMesh *);
void sc_gala_free(SCGala *);
int32_t sc_meme_species(int32_t kind); // SCSpecies, or -1 for a non-costume gesture
SCMemeKit *sc_meme_make(const SCModel *, int32_t kind, const SCVertex *fitted, int32_t count, SCMemeMesh *);
// Transient drawing tools use the same dyed mesh layout as a costume.
// Copy the buffers before freeing. Bound to the head with no extra joints.
enum SCArtTool { SCArtNone, SCArtBrush, SCArtPencil };
typedef struct SCArtKit SCArtKit;
SCArtKit *sc_art_make(const SCModel *, int32_t tool, const SCVertex *fitted, int32_t count, SCMemeMesh *out);
void sc_art_free(SCArtKit *);

// Creator edits are local to a fitted copy. Zero proportions and -1 pigments
// preserve the original. Apply after sc_model_look, colors before proportions.
typedef struct { int32_t build, chest, belly, hips, legs, paws, tail; } SCBodyShape;
typedef struct {
    int32_t coat, light, dark, head, muzzle, nose, ears, innerEars, chest, belly, back;
    int32_t frontLegs, backLegs, frontPaws, backPaws, tail;
} SCFurColors;
int32_t sc_shape_body(const SCModel *, SCBodyShape, SCVertex *fitted, int32_t count);
int32_t sc_fur_colors(const SCModel *, SCFurColors, SCVertex *fitted, int32_t count);
// Sculpt and paint a fitted built-in coat once after sc_shape_body, before
// fitting the muzzle or costumes. The copy retains its topology and weights.
// Head: original, apple, wedge, square, heart. Tail: original, fan, taper,
// paddle, pom. Pattern: original, tiger, rosettes, saddle, dapple, tuxedo,
// marbled. Pigment: -1 for contrast or 0xRRGGBB. Fluff: 0 to 100.
typedef struct { int32_t head, tail, pattern, pigment, fluff; } SCGroomStyle;
int32_t sc_groom(const SCModel *, SCGroomStyle, SCVertex *fitted, int32_t count);

// Creator. All geometry edits use the selected, groomed template. The fitted
// mesh and pose keep the original joint names, skin indices and world pivot.
typedef struct {
    int32_t cheeks, muzzleWidth, muzzleLength, nose, eyeSpacing, eyeSize, eyeHeight, earSpread, earTilt;
} SCCreatorFace;
typedef struct { SCPoint eyes[2], ears[2], cheeks[2], muzzle[2], nose; } SCFacePoints;
int32_t sc_creator_face(const SCModel *, SCCreatorFace, SCVertex *fitted, int32_t count);
void sc_creator_face_pose(const SCModel *, SCCreatorFace, SCPortrait *drawing);
typedef struct { float eyeX, eyeZ, eyeScale, noseScale, muzzleScale; } SCFaceFit;
SCFaceFit sc_creator_face_fit(const SCModel *, SCCreatorFace);
int32_t sc_creator_face_points(const SCModel *, const SCVertex *fitted, int32_t count, const SCPortrait *, SCFacePoints *out);

// Hit positions are relative to the portrait root, y down. Each hit stores
// the triangle number and the weights of its second and third vertices.
typedef struct SCPaintSurface SCPaintSurface;
typedef struct { int32_t triangle; float u,v; } SCPaintHit;
typedef struct {
    SCPaintHit hit;
    float radius, softness, opacity, angle;
    int32_t color, shape, mirror, erase, layer;
} SCDab;
uint64_t sc_paint_topology(const SCModel *);
SCPaintSurface *sc_paint_make(const SCModel *, const SCVertex *fitted, int32_t count);
void sc_paint_free(SCPaintSurface *);
int32_t sc_paint_pick(SCPaintSurface *, const SCPortrait *, double x, double y, SCPaintHit *);
int32_t sc_paint_project(SCPaintSurface *, const SCPortrait *, SCPaintHit, SCPoint *);
int32_t sc_paint_mirror(SCPaintSurface *, const SCPortrait *, SCPaintHit, SCPoint *);
int32_t sc_paint_accepts(SCPaintSurface *, SCPaintHit);
int32_t sc_paint_detail(SCPaintSurface *, uint8_t *out, int32_t bytes);
int32_t sc_paint_apply(SCPaintSurface *, const SCDab *, int32_t count, uint8_t *rgba, int32_t vertexCount);
// Copy head paint to the split, fitted dog muzzle. The caller keeps the muzzle
// alive until this returns. Tongue and lining stay paint-free.
int32_t sc_muzzle_paint(const SCMuzzle *, const uint8_t *rgba, int32_t count, uint8_t *out, int32_t vertexCount);

enum SCWearMount { SCWearHat=1, SCWearGlasses, SCWearCollar, SCWearBackpack };
enum SCWearShape { SCWearBase=0, SCWearStar, SCWearHeart, SCWearBow, SCWearDisc, SCWearBead, SCWearPanel, SCWearBand };
enum { SCWearLimit=24 };
typedef struct { int32_t mount, shape, color, x, y, depth, size, tilt; } SCWearPart;
typedef struct SCWearKit SCWearKit;
SCWearKit *sc_wear_make(const SCModel *, const SCWearPart *, int32_t partCount, const SCVertex *fitted, int32_t count, SCMemeMesh *out);
void sc_wear_free(SCWearKit *);

// Custom face parts. Zero preserves an original feature, -1 uses ink.
typedef struct { int32_t eyes, nose, mouth, iris, otherIris, noseTint, mouthTint; SCCreatorFace sculpt; } SCFaceParts;
typedef struct SCFaceKit SCFaceKit;
SCFaceKit *sc_face_make(const SCModel *, SCFaceParts, const SCVertex *fitted, int32_t count, SCMemeMesh *out);
void sc_face_free(SCFaceKit *);
void sc_face_pose(const SCModel *, SCFaceParts, SCPortrait *drawing);

// Local face drawing layers. The rasterizer writes premultiplied RGBA.
typedef struct { float x,y; } SCInkPoint;
typedef struct { int32_t first,count,color,erase; float width,opacity; } SCInkStroke;
int32_t sc_face_ink_raster(const SCInkPoint *,int32_t,const SCInkStroke *,int32_t,int32_t width,int32_t height,uint8_t *rgba,int32_t bytes);
typedef struct { float openL,openR,lookX,lookY,jaw,joy,pupil,articulation; } SCInkMotion;
SCInkMotion sc_face_ink_motion(const SCModel *,const SCPortrait *);

// Nonnegative tracks are SCClip values. Run once per edited feature.
enum { SCExpressionNeutral=-1, SCExpressionBlink=-2, SCExpressionJoy=-3, SCExpressionCall=-4, SCExpressionSleep=-5 };
typedef struct { int32_t track, ticks; } SCExpressionKey;
typedef struct { int32_t frame, track, automatic; } SCExpressionSample;
SCExpressionSample sc_expression_sample(const SCPortrait *, const SCExpressionKey *, int32_t count);

// On the render copy, after muzzle and costume transforms. Each value -100..100.
void sc_shape_head(const SCModel *, int32_t head, int32_t ears, SCPortrait *drawing);
// Voluntary paw presentation for the color editor. A phase of one holds the pose.
void sc_model_beans(const SCModel *, double phase, double yaw, double size, SCPortrait *out);
// Independent set pieces. Each nonzero value is an SCFlourish ID belonging
// to this pet. Ordinary garments and dyes use the adapter's wardrobe.
typedef struct {
    int32_t head, detail, back, clothes, neck;
} SCSetParts;
enum SCSetSlot {
    SCSetHead, SCSetDetail, SCSetBack, SCSetClothes, SCSetNeck
};
// Display label, or null if this set has no piece in the requested slot.
const char *sc_set_piece_name(int32_t kind, int32_t slot);
// A full set unlocks its reaction. No stored flag can unlock an incomplete
// outfit. Optional coat colors are independent of the five physical slots.
SCSetParts sc_set_all(int32_t kind);
int sc_set_valid(SCSetParts, int32_t species);
int32_t sc_set_complete(SCSetParts);
// Build a single skinned accessory buffer. Only the action owns moving prop
// joints. A selection of only ordinary clothes or neckwear needs no kit.
SCMemeKit *sc_set_make(const SCModel *, SCSetParts, const SCVertex *fitted, int32_t count, SCMemeMesh *);
void sc_meme_free(SCMemeKit *);
// Apply after any muzzle pass. Result is the extra length of the sniffing
// dog's nose in rest space. All other styles return zero.
float sc_meme_pose(SCMemeFit, SCPortrait *drawing);

// Without a model the companion still moves and decides, but has no pose.
void sc_use_model(SCCompanion *, const SCModel *);
// Enable only on an adapter that can draw a dog bubble instead of "MEOW!".
void sc_dog_bubbles(SCCompanion *, int enabled);
void sc_portrait(const SCCompanion *, SCPortrait *);
// How he will look this many seconds from now if nothing disturbs him, so that a whole
// round can be drawn ahead and played without him. 0 unless `breath` says he is at it.
int sc_foresee(const SCCompanion *, double ahead, SCPortrait *);
// Any moment of any performance, for the sprite sheet and the settings.
void sc_model_portrait(const SCModel *, int32_t clip, double phase, double yaw, double size, SCPortrait *);
// Deterministic photo and preview sample. Phases 0 and 1 exactly match
// idlePhase. Invalid IDs return an empty portrait.
void sc_model_trick(const SCModel *, int32_t kind, double phase, double side, double idlePhase,
                    double yaw, double size, SCPortrait *);
void sc_model_flourish(const SCModel *, int32_t kind, double phase, double side, double idlePhase,
                       double yaw, double size, SCPortrait *);
void sc_model_sprint(const SCModel *, double phase, double speed, double yaw, double size, int32_t finish,
                     double endingPhase, SCPortrait *);

// Motion for a single click-through play area. Points use the same top-left
// coordinates as SCOutput. Window identifiers are opaque and transient.
typedef struct SCRoam SCRoam;
enum SCRoamMove {
    SCRoamWatch, SCRoamWalk, SCRoamJump, SCRoamPerch, SCRoamChase, SCRoamToss,
    SCRoamDive, SCRoamUnder, SCRoamEmerge, SCRoamNap
};
enum SCRoamToy {
    SCRoamNone, SCRoamBall, SCRoamFood, SCRoamBubbles, SCRoamMouse,
    SCRoamFeather, SCRoamLaser, SCRoamButterfly, SCRoamBox
};
typedef struct {
    uintptr_t key;
    SCDisplay box;
    int32_t perch;
} SCRoamSurface;
typedef struct {
    int32_t windows, play, wallpaper, tricks;
    int32_t nextToy; // queued by the playroom, consumed only when play starts
    int32_t visiting;
    SCPoint visitor;
} SCRoamOptions;
typedef struct {
    int32_t move, clip, item;
    uintptr_t ledge;
    SCPoint anchor, ground, toy;
    double size, yaw, phase, age, pace, air, fold, sink, ripple, direction;
    double play, arc, beat, contact, elapsed;
    // A short performance over a standing idle. The clip phase still
    // drives breathing. Hosts can time their own accents to memePhase.
    int32_t meme;
    double memePhase, memeSide;
} SCRoamFrame;
// Free Roam paper presentation, in multiples of frame.size about frame.anchor.
// Display coordinates, right and down positive. Offsets are already signed.
// Keep the clip at the work-area seam (anchor.x + direction * size * .94).
typedef struct {
    double dx, dy;                 // visible pet only
    double pressureX, pressureY;   // travelling silhouette only
    double heading, tread;        // horizontal direction and foot cycle in radians
    double curl, pinch;           // normalized paper lift and inward reach of the tip
} SCRoamPaper;
SCRoamPaper sc_roam_paper(SCRoamFrame frame);
// R8 height, 192 x 160, top down. One unit is frame.size. The patch covers
// [-1.2,1.2] x [-1.2,.8] before pressure translation. Supply SCSpecies and
// set frame.direction to sc_roam_paper(frame).heading for the hidden gait.
// In a dog profile, longEars selects upright ears measured from the body.
int32_t sc_paper_prick_ears(const SCModel *model);
int32_t sc_paper_relief(SCRoamFrame frame, int32_t family, int32_t longEars,
                        int32_t links, uint8_t *height, int32_t count);
// Make a 384 x 320 R8 impression of the visible body on its animation
// rig. The caller retains both models until free and draws serially. Set
// frame.direction to the hidden heading. Position and extent match the
// 192 x 160 family fallback so either map uses the same paper lighting.
typedef struct SCPaperMesh SCPaperMesh;
SCPaperMesh *sc_paper_mesh_make(const SCModel *body, const SCModel *actor);
void sc_paper_mesh_free(SCPaperMesh *);
int32_t sc_paper_mesh_draw(SCPaperMesh *, SCRoamFrame frame, uint8_t *height, int32_t count);
// Offsets are in display points relative to the pet anchor, y down. Twist
// is clockwise, in radians. Opacity and spark multiply the scene fade.
typedef struct {
    SCPoint offset;
    double scale, opacity, twist, spark;
} SCRoamProp;
SCRoamProp sc_roam_prop(SCRoamFrame, const SCPortrait *, int32_t index);
int sc_roam_resting(SCRoamFrame);
SCRoam *sc_roam_create(uint32_t seed);
void sc_roam_destroy(SCRoam *);
double sc_roam_fit(SCDisplay work, double size);
int sc_roam_fits(const SCRoam *, SCDisplay work, double size);
void sc_roam_start(SCRoam *, SCDisplay work, double size, SCPoint origin, double yaw);
void sc_roam_stop(SCRoam *);
int sc_roam_asks(const SCRoam *, double now);
void sc_roam_observe(SCRoam *, const SCRoamSurface *, int32_t count, double now);
void sc_roam_try(SCRoam *, int32_t move);
// Optional. Set the motion family after starting the route. A negative
// species turns performances off. Old adapters never opt in.
void sc_roam_memes(SCRoam *, int32_t species);
// Zero asks for the next preview. A positive ID must match the family.
int sc_roam_try_meme(SCRoam *, int32_t kind);
int32_t sc_roam_meme_count(void);
int32_t sc_roam_meme_species(int32_t kind);
const char *sc_roam_meme_name(int32_t kind);
double sc_roam_meme_seconds(int32_t kind);
void sc_model_roam_meme(const SCModel *, int32_t kind, double phase, double side, double idlePhase,
                        double yaw, double size, SCPortrait *);
SCRoamFrame sc_roam_advance(SCRoam *, double dt, double tempo, SCPoint attention, SCRoamOptions);
SCOutput sc_roam_pose(SCCompanion *, SCRoamFrame, SCOptions, double now, SCPortrait *);

// Packed sprite directory. Initialization reads just the header and index.
// A store may be shared across threads. Call sc_release only after readers exit.
typedef struct SCSprites SCSprites;
typedef struct {
    uint32_t offset, bytes;
    uint16_t x, y, width, height;
} SCRegion;
SCSprites *sc_open(const char *utf8path);
SCRegion sc_region(const SCSprites *, int32_t sprite);
int sc_read(const SCSprites *, int32_t sprite, void *buffer, uint32_t capacity);
void sc_release(SCSprites *);

// Living Desktop and Workshop extensions share the same C ABI.
#include "Living.h"
#include "LivingMotion.h"
#include "StudioDetail.h"

#ifdef __cplusplus
}
#endif
#endif
