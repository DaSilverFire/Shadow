#include "Acting.hpp"
#include "Balloon.hpp"
#include "Expressions.hpp"
#include "Follow.hpp"
#include "DragActing.hpp"
#include "Flourishes.hpp"
#include "LongDog.hpp"
#include "LivingPerformance.hpp"
#include "IdleVariations.hpp"
#include "Model.hpp"
#include "Purr.hpp"
#include "RoamActs.hpp"
#include "RoamMotion.hpp"
#include "Sprint.hpp"
#include "Transitions.hpp"
#include "TrailActing.hpp"
#include "Tricks.hpp"
#include "WindowClosures.hpp"
#include <cstring>
#include <new>
#include <utility>
using namespace shadow;
namespace {
double sane(double x, double a, double b, double fallback) {
    return std::isfinite(x) ? std::clamp(x, a, b) : fallback;
}
constexpr double southWest = -pi / 4;

// What he is doing. Turning that into a picture is the last thing that happens.
enum class Mode { Stand, Sit, Lie, Sleep, Wake, Load, Roll, Fall, Purr, Aside, Stalk, Pounce, Type, Groove, Eat, Leap, Boxed, Watch, Held };
bool asleepOrSettling(Mode m) {
    return m == Mode::Sit || m == Mode::Lie || m == Mode::Sleep;
}

// Time the lip shape to the raised muzzle in both the live act and its preview.
Expression roamingFace(const Pose &p, const SCModel &model, int kind, double phase, double idle) {
    auto face = Expression::take(p, model.dog, SCIdle, idle);
    if (kind == 52 || kind == 53 || kind == 55) {
        const auto pulse = [&](double a,double b,double c,double d) {
            return ramp(a,b,phase)*(1.-ramp(c,d,phase));
        };
        if (kind == 52) face.articulation = .92*(pulse(.209,.266,.319,.374)+pulse(.555,.613,.688,.736));
        if (kind == 53) face.articulation = .91*(pulse(.174,.25,.311,.37)+pulse(.386,.448,.694,.786));
        if (kind == 55) face.articulation = -pulse(.397,.458,.619,.681);
    }
    if (kind == 19 || kind == 21) {
        const auto note = [&](double a,double b,double c,double d) {
            return ramp(a,b,phase)*(1-ramp(c,d,phase));
        };
        if (kind == 19) face.articulation = .91*(note(.22,.31,.55,.63)+note(.66,.73,.77,.83));
        else {
            face.joy = .77*note(.14,.25,.69,.84);
            face.articulation = .67*note(.21,.32,.65,.75);
        }
    }
    return face;
}

/// What he does while fingers on the trackpad have him, and after they let go. See hands.py.
struct Grip {
    int clip;
    double held;  // the fingers play it up to here. After that it runs by itself
    double yaw;   // the way round it looks best
    double swell; // how much larger he gets, as a natural logarithm
};
constexpr Grip grips[] = {
    {SCPuff, .8 / 2.2, -1.12, .38},   {SCTiny, .8 / 1.9, -.62, -.60}, {SCRear, .8 / 2., -.42, .04},
    {SCDuck, .8 / 2.5, -.62, 0.},     {SCHuddle, .8 / 2.1, -.62, -.14}, {SCStar, .8 / 2.1, -.24, .12},
    {SCBoop, 0., -.12, .42},          {SCWonder, 0., -.30, 0.},
};

} // namespace

SCOptions sc_defaults() {
    return {108., 1., 1., 1.};
}
SCOptions sc_sanitize(SCOptions v) {
    auto d = sc_defaults();
    return {sane(v.size, 20., 132., d.size), sane(v.speed, .5, 2., d.speed),
            sane(v.sensitivity, .45, 2.25, d.sensitivity), sane(v.idleDelay, .5, 60., d.idleDelay)};
}

struct SCCompanion {
    uint64_t random, whims;
    explicit SCCompanion(uint64_t seed) : random(seed ? seed : 91372817), whims(random * 2862933555777941757u + 1) {}
    static double roll(uint64_t &die) {
        die ^= die << 13;
        die ^= die >> 7;
        die ^= die << 17;
        return double(die >> 11) * (1. / 9007199254740992.);
    }
    double chance() { return roll(random); }

    const SCModel *model = nullptr;
    bool dogBubbles = false;
    bool dog() const { return model && model->dog; }
    bool wild() const { return model && model->species != SCSpeciesCat && model->species != SCSpeciesDog; }
    int affection() const {
        if (model && model->species == SCSpeciesSquirrel) return SCVoiceTwitter;
        if (model && model->species == SCSpeciesSkunk) return SCVoiceRustle;
        if (model && model->species == SCSpeciesHamster) return SCVoicePeep;
        if (model && model->species == SCSpeciesGuineaPig) return SCVoiceTrill;
        if (model && model->species == SCSpeciesWolf) return SCVoiceHuff;
        if (model && model->species == SCSpeciesBear) return SCVoiceHum;
        if (model && model->species == SCSpeciesOtter) return SCVoicePeep;
        if (model && model->species == SCSpeciesFerret) return SCVoiceRustle;
        if (model && model->species == SCSpeciesRedPanda) return SCVoiceTrill;
        if (model && model->species == SCSpeciesRaccoon) return SCVoicePatter;
        if (wild()) return dog() ? SCVoiceChuckle : SCVoiceThump;
        return dog() ? SCVoicePant : SCVoicePurr;
    }
    int pointerMode = 0;
    bool placed = false;
    double now = 0, last = -1, appeared = 0;
    double scale = 1, size = 0, unit = 1; // desktop units, and per standard point

    // The pointer, and what the hand seems to mean by it.
    SCPoint pointer{}, home{};
    double movedAt = -10, quiet = 0, grace = 0;
    Track track;
    Strokes strokes;
    Strokes::Reading shake;
    Shake answer = Shake::None;
    double shookAt = -10, calmFrom = -10, purrFrom = -10;
    bool armed = true, answered = false;
    double held = 0; // how firmly a shake is keeping him in place
    SCPoint heldAt{};
    uint32_t buttons = 0;
    // The button is down, and the mouse has gone somewhere with it: moving a window, carrying a
    // file, marking text or pulling a slider. It is all the same to him. He holds on.
    bool pulling = false;
    DragActing drag;
    SCPoint pressedAt{};
    double pressedWhen = 0;
    double wheel = 0, wheelPace = 0, wheelUntil = -10, demoUntil = -10;
    double lastNotch = -10;
    int wheelWay = 1, request = -1;

    Body body;
    Vec hand{};
    int holding = SCHoldNothing, carrying = SCHoldNothing;
    double grasp = 0, handLift = 0;

    Mode mode = Mode::Stand;
    double phase = 0; // of what he is doing, where 1 is its end
    double since = 0; // when he began with it
    bool longWake = false;
    int fall = SCSpin; // which way it goes wrong this time
    unsigned fallsDone = 0;
    int wantedFall = -1;
    double loadUntil = -10;
    int liveWait = SCWaitOff;
    LongDogSpin longDog;
    bool loadingNow() const { return liveWait != SCWaitOff || now < loadUntil; }
    Wheel tumble;
    Posture posture;
    Attention attention;
    uint64_t curiosity = random ^ 0x38bf1a85e702cd29ULL;
    SCPoint purrAt{};
    double purrSpan = 0, purrAway = 0;
    double purrReturn = 0;
    double lastStroke = -10, cheek = 0, chin = 0, wobbleAt = -10;
    unsigned petting = 0; // breaths after the initial turn
    int aside = SCListen;
    Mode back = Mode::Stand; // what an aside goes over into
    bool asided = false;
    double asideAt = 0;

    SCWorld world{1, 0, 0, 0};
    shadow_desktop::WindowClosures windows;
    CloseChance closeChance{random ^ 0xa47a3123a8823d71ULL};
    Balloon balloon;
    bool desktopTick = false, rehearsePop = false;
    // Things he does of his own accord, and when it is time for the next one.
    double trickDue = -1, anticDue = -1, anticPause = 0;
    double napAfter = 0;
    bool quietVoice = false;
    unsigned tricksDone = 0, anticsDone = 0;

    // A pointer that creeps along after lying still is asking for it.
    double pounceDue = -1, creepAt = -10, stalked = 0, stalkFor = 0, leapt = 0;
    bool landing = false;
    SCPoint creepFrom{};
    Vec leapFrom{}, leapAt{};

    // Keys being pressed somewhere. Each paw is 0 on its key, and 1 at the top.
    uint32_t typedSeen = 0;
    bool counting = false, called = false;
    double typedAt = -10, typedRun = 0, desk = 0;
    struct Writing {
        SCPoint asked{}, seat{};
        Vec from{};
        double progress = 0, seconds = 0;
        bool wanted = false, away = false, returning = false;
        bool walking() const { return away && progress < 1; }
    } writing;
    std::array<double, 2> lift{}, struck{-10, -10};
    int nextPaw = 0;

    // Something better than the pointer. He goes after it with a pointer of his own, which
    // moves no faster than a cat can run.
    SCLure lure{};
    bool after = false, astray = false;
    SCPoint lureWas{};
    double lureStill = 0, watched = 0, leapAgain = 0, boxedFor = 0, wantedAt = -10;
    Vec bait{}, baitPace{};
    enum { LeapUp, LeapIn, LeapOut };
    int leaping = LeapUp, eyedLast = 0;
    bool within = false;

    // Sent off, as another app has the pointer. What he follows then is the place he is
    // sent to, and the edges of the display don't hold him.
    SCErrand errand{}, sent{};
    bool roaming = false, entering = false;
    SCPoint entry{}, arrow{};
    // Watching. How lively it gets over there, and what he does in between.
    uint32_t pressedSeen = 0;
    bool pressing = false;
    double bustle = 0, sleepy = 0, dozedAt = 0, amuseDue = -1, alongDue = -1, alongUntil = -1;
    int plan = -1; // something he turns round for first, as it is best seen from the front
    int swats = 0;
    double swatAt = 0;
    SCPoint eyeWas{}, glance{};
    double eyeMoved = -10, glanceUntil = -1;
    bool atYou = false;

    // On show in a window of ours, with an eye on the pointer in front of the glass.
    bool posing = false;
    SCPoint glass{};
    struct Stroke {
        bool pending = false, active = false;
        V3 point{}, pressure{};
        double began = 0;
    } stroke;
    // Positive IDs are legacy flourishes. Negative IDs are voluntary
    // tricks. Never expose the latter through costume or sound APIs.
    struct Greeting {
        int request = 0, active = 0;
        double side = 1, target = 1, phase = 0, previous = 0;
        SCPoint from{};
    } greeting;
    struct IdleBeat {
        double phase = -1, side = 1;
        SCPoint from{};
    } idleBeat;
    Expression expression;
    EarFollow earFollow;
    unsigned littleTricks = 0;
    struct EdgeVisit {
        bool away = false;
        int pose = 0;
        double phase = 0, side = 1, idle = 0, yaw = 0;
        SCPoint anchor{};
        bool sprint = false;
        int finish = 0;
        double speed = 0, endingPhase = 0;
    } edgeVisit;
    double cameraReturn = 0;

    // Fingers on the trackpad, and how far he goes along with them.
    SCGesture touch{};
    uint32_t touchSeen = 0;
    bool touchKnown = false; // or it is an old one, from before he was there
    int gripped = 0;         // which of the grips
    double grip = 0;
    bool letting = false; // they let go, and the rest runs by itself
    double swell = 0, swellPace = 0;
    double twistFrom = 0;
    bool twisting = false, sliding = false;
    double slid = 0, slidePace = 0; // the desktop slides away under his feet, points a second
    Vec under{};                    // and so does the floor

    // Music, and a battery that runs low.
    double grooved = 0, singing = 0, droop = 0, gazing = 0;
    int heard = 0;

    struct Strike {
        int side = SCLeft;
        double t = 0;
        bool on = false, landed = false, chained = false;
        Vec at{}; // where on the floor it came down
    } strike;
    double strikeMoving = 0;
    std::array<int, 3> queue{};
    int queued = 0;
    bool afterDash = false; // clicks are waiting for a sprint to finish
    std::array<SCRing, SCRingCount> rings{};
    double meow = -1;
    bool volumeVoice = false;
    // One continuous size envelope per volume gesture, on the desktop
    // clock. Playback speed changes only the vocal pose.
    struct VolumeCall {
        double next = -1, last = -10, size = 0, target = 0;
        bool showing = false;
        void approach(double dt, double now) {
            if (!showing) return;
            const double goal = now-last < .79 ? target : 0;
            size += (goal-size)*closing(dt, goal>0 ? .070 : .089);
            if (goal==0 && size<.009) *this = {};
        }
    } volumeCall;

    enum { Still, Walking, Running };
    int gait = Still;
    Stride strideMix;
    double effort = 0, lagging = 0, hurrying = 0, foot = 0, reachOut = 1, release = 0;
    double floating = 0, hop = 0, startle = 0, idling = 0;

    Easing easing;
    Weight weight;
    Feet feet;
    RoamMotion traveller;
    living_pose::Performance living;
    TrailActing trailActing;
    Vec leaning{}; // how far his chest goes along with a paw that reaches
    Pose drawn;
    Bones bones{};
    static constexpr double snoreSeconds = 2.2;
    double snooze = 0, snoozing = 0; // the clock of his little z's, and how plain they are
    double breath = 0;               // seconds to a breath while he is fast asleep, or 0
    int acting = -1; // a performance asked for by name, rather than by the mouse
    int actingMeme = 0;
    double actingAt = 0, actingMemeAt = 0;
    int cue = -1;
    double marker = 0, waiting = 0, waitTurn = 0;
    std::array<double, 4> margin{};

    // ---- Modes -------------------------------------------------------------
    /// Out of the box by whatever way, and nothing is in front of him any more.
    void stepOut() {
        if (mode != Mode::Leap && mode != Mode::Boxed)
            within = false;
    }
    /// Go over to something else. He is eased out of whatever is on screen, and a
    /// turn that was part of it becomes the way he faces.
    /// Asleep, or up to something in his sleep.
    bool sleeping(Mode m) const { return m == Mode::Sleep || (m == Mode::Aside && back == Mode::Sleep); }
    void play(Mode next, double over, double from = 0) {
        const bool dreaming = (mode == Mode::Lie || sleeping(mode)) && (sleeping(next) || next == Mode::Wake);
        const auto seated = [](Mode m) { return m == Mode::Sit || m == Mode::Watch || m == Mode::Load; };
        if (mode == Mode::Stand && seated(next) && gait == Still) {
            posture.begin(SCLower);
            over = .16;
        } else if (seated(mode) && next == Mode::Stand && (!posture.active() || posture.t > .58)) {
            posture.begin(SCRise);
            over = .11;
        } else {
            posture = {};
        }
        if (mode != Mode::Stand && !dreaming) {
            body.face(body.yaw + easing.takeTurn());
            body.turning = 0;
        }
        if (mode == Mode::Purr && (next == Mode::Stand || next == Mode::Roll) && !dog() && !posing) {
            // Only the dot followed the pointer during the rub. Rejoin it
            // with a real stride, including in the normally pinned mode.
            hand = floorOf(pointer);
            if (length(body.paws(size) - hand) > 2. * unit) {
                purrReturn = 1;
                if (length(hand - body.root) > body.reach(size) + 22. * unit)
                    body.startDash(hand, size);
            }
        }
        mode = next;
        idleBeat = {};
        greeting.active = 0;
        if (next != Mode::Purr) {
            petting = 0;
            cheek = chin = 0;
            stroke = {};
        }
        attention = {};
        phase = from;
        since = now;
        easing.begin(over);
        gait = Still;
        strideMix = {};
        idling = 0;
    }
    void still() {
        quiet = 0;
        home = pointer;
        grace = 0;
    }
    /// Get to his feet from any rest. A brisk wake follows the pointer at once,
    /// and a slow one takes its time over a stretch.
    void rouse(bool brisk) {
        const double risen = model ? model->riseAt : .36;
        switch (mode) {
        case Mode::Aside:
            if (back == Mode::Sleep) {
                // He can be facing away midway through finding a new spot.
                // Give that turn time to unwind under the rising shoulders.
                play(Mode::Wake, aside == SCResettle ? .245 : .16);
                longWake = !brisk;
                if (brisk)
                    startle = 1;
                break;
            }
            [[fallthrough]];
        case Mode::Sit:
        case Mode::Watch:
        case Mode::Load:
        case Mode::Roll:
        case Mode::Type:
        case Mode::Groove:
        case Mode::Stalk:
        case Mode::Eat:
        case Mode::Held:
            play(Mode::Stand, .17);
            break;
        case Mode::Purr:
            play(Mode::Stand, .14);
            break;
        case Mode::Lie:
            if (phase < .166) {
                play(Mode::Stand, .17);
                break;
            }
            [[fallthrough]];
        case Mode::Sleep:
            play(Mode::Wake, mode == Mode::Sleep ? .05 : .12);
            longWake = !brisk;
            if (brisk)
                startle = 1;
            break;
        case Mode::Wake:
            if (brisk && longWake) {
                if (phase > risen)
                    play(Mode::Stand, .16);
                else {
                    longWake = false;
                    easing.begin(.103);
                }
            }
            break;
        default:
            break;
        }
    }
    void tap(int side) {
        if (mode == Mode::Purr)
            play(Mode::Stand, .12);
        else if (mode != Mode::Stand && mode != Mode::Fall)
            // The paw does not wait for him to get up.
            play(Mode::Stand, .13);
        posture = {};
        if (!strike.on) {
            strike = {side, 0., true, false, false, {}};
            queued = 0;
        } else if (queued < 3) {
            queue[queued++] = side;
        } else {
            queue[2] = side;
        }
    }
    void click(int side) {
        body.orbit.active = false;
        still();
        if (mode == Mode::Fall || mode == Mode::Boxed || mode == Mode::Leap || holding)
            return; // out of the box first
        if (body.dash.active || afterDash) {
            if (!afterDash) {
                rouse(true);
                queued = 0;
            }
            afterDash = true;
            queue[std::min(queued, 2)] = side;
            queued = std::min(queued + 1, 3);
            return;
        }
        tap(side);
    }
    void grab(int what) {
        if (mode == Mode::Fall || holding == what)
            return;
        body.orbit.active = false;
        if (strike.on) { // the paw is still on its way, and goes on from there
            feet.letGo(striking());
            easing.begin(.14);
        }
        strike.on = false;
        queued = 0;
        afterDash = false;
        grace = 0;
        if (mode != Mode::Stand)
            play(Mode::Stand, .16);
        holding = carrying = what;
    }
    void perform(Shake kind) {
        strike.on = false;
        queued = 0;
        afterDash = false;
        // A shake wins over the last wheel notch. Starting the tuck again
        // halfway through a roll would fold the tail into the floor.
        wheelUntil = demoUntil = -10;
        body.orbit.active = body.dash.active = false;
        const auto centre = held > 0 ? heldAt : pointer;
        if (kind == Shake::Hard && wantedFall < 0)
            fall = deal({SCSpin, SCTrip, SCTeeter, SCCoin, SCCopter, SCTimber}, fallsDone);
        else if (kind == Shake::Hard)
            fall = wantedFall;
        wantedFall = -1;
        play(kind == Shake::Hard ? Mode::Fall : Mode::Purr, .10);
        if (kind == Shake::Gentle) {
            purrAt = centre;
            purrSpan = shake.count ? shake.span : 40.;
            purrAway = 0;
            petting = 0;
            lastStroke = now;
            armed = true;
            cue = affection();
        }
        answered = true;
        meow = -1;
    }

    // ---- Senses ------------------------------------------------------------
    void notice(const Strokes::Reading &r) {
        if (!shake.building() && r.building() && r.seconds > .10 && r.span < 109. && mode == Mode::Stand)
            wobbleAt = now;
        shake = r;
        if (r.building())
            shookAt = now;
        if (mode == Mode::Purr && r.kind == Shake::Gentle)
            lastStroke = now;
        if (r.kind == Shake::None || mode == Mode::Fall || holding || !armed || now < calmFrom)
            return;
        if (r.kind == Shake::Gentle && (answered || now < purrFrom || mode == Mode::Purr))
            return;
        answer = r.kind;
        armed = false;
    }
    void moved(SCPoint to, double at, double gain, bool drawing) {
        const double step = distance(to, pointer) / scale;
        if (step <= 0)
            return;
        // A long hop after a pause is the pointer turning up elsewhere.
        const bool elsewhere = step > 150. && at - movedAt > .07;
        pointer = to;
        if (elsewhere) {
            strokes.clear();
            track.clear();
            // It did not travel there, so there is no path to follow.
            if (mode != Mode::Purr || dog()) {
                hand = floorOf(pointer);
                body.startDash(hand, size);
            }
        }
        track.add(at, pointer);
        if (!drawing && !elsewhere && strokes.add(at, {pointer.x / scale, pointer.y / scale}))
            notice(strokes.read(at, gain));
        movedAt = at;
    }
    void sense(const SCInput &in, const SCOptions &opt, bool drawing) {
        // Brush marks follow the usual pointer path. Keep the pen down for
        // wake and idle logic, but never turn a stroke into a toy or shake.
        if (drawing) {
            strokes.clear();
            shake = {};
            answer = Shake::None;
            held = 0;
            wobbleAt = -10;
        }
        const double gain = std::sqrt(opt.sensitivity);
        if (in.trail)
            for (int i = 0, n = std::clamp(in.trailCount, 0, int(SCTrailCount)); i < n; i++) {
                const auto &s = in.trail[i];
                // Only what is new, recent and on this clock.
                if (std::isfinite(s.p.x) && std::isfinite(s.p.y) && s.at > movedAt && s.at <= now &&
                    now - s.at < .30)
                    moved(s.p, s.at, gain, drawing);
            }
        moved(in.pointer, now, gain, drawing);
        const auto down = in.held & 7u;
        if (const auto clicks = (in.pressed & 7u) | (down & ~buttons); clicks && !drawing) {
            if ((clicks & SCMiddle) || (clicks & 3u) == 3u)
                click(SCBoth);
            else
                click(clicks & SCPrimary ? SCLeft : SCRight);
        }
        if (drawing || !(down & SCPrimary))
            pulling = false;
        else if ((in.pressed & SCPrimary) || !(buttons & SCPrimary)) {
            pulling = false;
            pressedAt = pointer;
            pressedWhen = now;
        } else if (!pulling) // a hand that slips a little while it clicks pulls nothing
            pulling = distance(pointer, pressedAt) > 4. * scale && now - pressedWhen > .08;
        buttons = down;
        const bool object = in.hold == SCHoldNote || in.hold == SCHoldBall;
        const bool normal = !drawing && !object && (pulling || in.hold == SCHoldDrag);
        if (object)
            grab(in.hold);
        else if (normal)
            grab(SCHoldNote);
        else
            holding = SCHoldNothing;
        drag.follow(normal && holding == SCHoldNote);
        if (!drawing && std::isfinite(in.scroll) && std::abs(in.scroll) > .001) {
            wheel += std::clamp(in.scroll, -600., 600.);
            wheelWay = in.scroll > 0 ? 1 : -1;
            // A detented wheel can report just five times a second. Bridge
            // those gaps only once the second notch establishes the cadence.
            const double gap = now - lastNotch;
            wheelUntil = now + (gap < .24 ? std::clamp(gap + .052, .16, .24) : .16);
            lastNotch = now;
        }
        if (volumeCall.next >= 0) {
            auto &v = volumeCall;
            const auto level = std::exchange(v.next, -1.);
            if (mode != Mode::Fall && !balloon.playing()) {
                if (!v.showing || now-v.last > 1.22) {
                    say();
                    volumeVoice = true;
                    v.size = .01;
                }
                v.last = now;
                v.showing = true;
                v.target = .27 + .73 * level;
            }
        }
        if (request >= 0) {
            const int what = request;
            request = -1;
            still();
            grace = 24;
            switch (what) {
            case SCTrip:
            case SCTeeter:
            case SCCoin:
            case SCCopter:
            case SCTimber:
                wantedFall = what;
                [[fallthrough]];
            case SCSpin:
                answer = Shake::Hard;
                break;
            case SCPurr:
                answer = Shake::Gentle;
                break;
            case SCRoll:
                wheelWay = 1;
                wheelUntil = demoUntil = now + 1.6;
                break;
            case SCLoading:
                loadUntil = now + 4.;
                break;
            case SCMeow:
                volumeCall = {};
                say();
                break;
            case SCListen:
                if (mode == Mode::Stand && gait == Still)
                    begin(SCListen, Mode::Stand);
                break;
            case SCLeft:
            case SCRight:
            case SCBoth:
                click(what);
                break;
            case SCSleep:
                if (mode != Mode::Fall && gait == Still && !holding && !sleeping(mode) && mode != Mode::Lie)
                    play(Mode::Lie, mode == Mode::Sit ? .12 : .34);
                break;
            case SCDream:
            case SCBelly:
            case SCResettle:
                if (mode == Mode::Sleep)
                    begin(what, Mode::Sleep);
                break;
            case SCPounce:
                if (mode != Mode::Fall && gait == Still && !holding)
                    stalk();
                break;
            case SCPuff:
            case SCTiny:
            case SCRear:
            case SCDuck:
            case SCHuddle:
            case SCStar:
            case SCBoop:
            case SCWonder:
                if (mode != Mode::Fall && mode != Mode::Boxed && mode != Mode::Leap && !holding) {
                    take(what);
                    letting = true; // nobody plays it, so all of it runs by itself
                }
                break;
            case SCPerk:
                if (mode != Mode::Fall && gait == Still && !holding)
                    begin(what, Mode::Stand);
                break;
            default:
                if (mode != Mode::Fall && gait == Still && !holding)
                    begin(what, Mode::Sit);
                break;
            }
        }
    }
    void say(bool spontaneous = false) {
        if (mode == Mode::Fall)
            return;
        if (mode == Mode::Lie || sleeping(mode) || mode == Mode::Wake)
            play(Mode::Stand, .16);
        volumeVoice = false;
        quietVoice = spontaneous;
        if (!quietVoice)
            still();
        meow = 0;
        if (model && model->species == SCSpeciesSquirrel) cue = SCVoiceChitter;
        else if (model && model->species == SCSpeciesSkunk) cue = SCVoiceSniff;
        else if (model && model->species == SCSpeciesHamster) cue = SCVoiceTwitter;
        else if (model && model->species == SCSpeciesGuineaPig) cue = SCVoiceWhistle;
        else if (model && model->species == SCSpeciesWolf) cue = SCVoiceHowl;
        else if (model && model->species == SCSpeciesBear) cue = SCVoiceGrunt;
        else if (model && model->species == SCSpeciesOtter) cue = SCVoiceWhistle;
        else if (model && model->species == SCSpeciesFerret) cue = SCVoiceDook;
        else if (model && model->species == SCSpeciesRedPanda) cue = SCVoiceTwitter;
        else if (model && model->species == SCSpeciesRaccoon) cue = SCVoiceChitter;
        else cue = wild() ? (dog() ? SCVoiceYip : SCVoiceSniff) : (dog() ? SCVoiceBark : SCVoiceMeow);
        // Nobody should miss it, so he turns round if his back is to the viewer.
        if (mode == Mode::Stand && gait == Still && !body.orbit.active && std::cos(body.yaw) < .45)
            body.orbit = {comfortable(), 7.9, true};
    }
    void begin(int what, Mode then) {
        if (mode != Mode::Aside)
            back = then;
        play(Mode::Aside, then == Mode::Stand ? .16 : .20);
        aside = what;
        back = then;
        asided = true;
    }
    /// One of these that he hasn't done lately.
    int deal(std::initializer_list<int> of, unsigned &done) {
        const int n = int(of.size());
        int k;
        do
            k = std::min(n - 1, int(roll(whims) * n));
        while (done >> k & 1);
        done |= 1u << k;
        if (done == (1u << n) - 1)
            done = 1u << k; // all of them, so start again, but not with this one
        return of.begin()[k];
    }

    // ---- What else goes on -------------------------------------------------
    void stalk() {
        body.orbit.active = false;
        play(Mode::Stalk, .16);
        stalked = 0;
        stalkFor = .62 + .42 * roll(whims);
        creepAt = -10;
    }
    /// After a rest the pointer creeps a little way, slowly. He gets up to follow it as
    /// ever, and then thinks better of it.
    void suspect(bool moved, double speed) {
        if (moved && quiet > 1.1 && !buttons) {
            creepAt = now;
            creepFrom = home;
        }
        if (creepAt < 0)
            return;
        const double since = now - creepAt, far = distance(pointer, creepFrom) / scale;
        if (since > .9 || speed > 125. || far > 80. || buttons || holding || held > 0 || meow >= 0)
            creepAt = -10;
        else if (since > .20 && far > 7. && speed > 14. && now > pounceDue && world.tricks && pointerMode == 2 &&
                 !world.tired && (mode == Mode::Stand || mode == Mode::Sit) && !strike.on && !body.dash.active)
            stalk();
    }
    /// The desktop can offer a place beside the field. This is a walk of his own.
    /// Never feed its path back to pointer tracking, clicks, drags or shake detection.
    void makeRoom(const SCInput &in) {
        auto &w = writing;
        const bool offer = std::exchange(w.wanted, false) && w.asked.x >= screen.left &&
                           w.asked.x <= screen.left + screen.width && w.asked.y >= screen.top &&
                           w.asked.y <= screen.top + screen.height;
        if (errand.kind != SCErrandNone || roaming || posing) {
            w = {};
            return;
        }
        const bool free = !in.held && !in.pressed && !in.hold && std::abs(in.scroll) < .001 &&
                          !touch.live && !strike.on && !holding && !after && !balloon.busy() &&
                          mode != Mode::Fall && mode != Mode::Roll && mode != Mode::Purr;
        if (!offer || !free) {
            if (w.away) {
                w.away = false;
                rouse(true);
                still();
                body.orbit = {};
                hand = floorOf(in.pointer);
                body.startDash(hand, size, .32);
                w.returning = true;
            }
            return;
        }
        if (w.away && distance(w.asked, w.seat) < 1.5 * scale)
            return;
        w.away = true;
        w.returning = false;
        w.seat = w.asked;
        w.from = body.root;
        w.progress = 0;
        const auto path = floorOf(w.seat) - w.from;
        const double travel = std::hypot(path.x, .72 * path.z);
        w.seconds = std::clamp(.16 + travel / (170 * unit), .39, 1.45);
        body.orbit = {};
        body.dash = {};
        rouse(true);
        still();
    }

    void walkToDesk(double dt) {
        auto &w = writing;
        const Vec to = floorOf(w.seat), path = to - w.from;
        const Vec before = body.root;
        // The first steps turn towards the empty spot. Ease the last one down
        // as he turns to face the keyboard. Leg phasing uses actual floor speed.
        if (mode == Mode::Stand && w.walking()) {
            w.progress = std::min(1., w.progress + dt / w.seconds);
            constexpr double edge = .16;
            const double x = std::min(w.progress, 1. - w.progress);
            const double s = (x < edge ? x * x / (2 * edge) : x - edge / 2) / (1 - edge);
            body.root = w.from + path * (w.progress < .5 ? s : 1. - s);
            still();
        }
        const double goal = w.progress < .81 && length(path) > 6 * unit ? bearing(path) : -.24;
        const double error = wrap(goal - body.yaw);
        const double turn = std::clamp(error * closing(dt, .072), -10 * dt, 10 * dt);
        body.turning = dt > 0 ? turn / dt : 0;
        body.face(std::abs(error) < .002 ? goal : body.yaw + turn);
        body.velocity = dt > 0 ? (body.root - before) * (1 / dt) : Vec{};
        hand = aim = body.paws(size);
    }

    /// Someone is typing, and he joins in. He knows that a key went down, and no more.
    void type(bool moved, const SCOptions &opt) {
        const uint32_t fresh = world.typed - typedSeen;
        const int hits = counting && fresh < 40 ? int(std::min<uint32_t>(fresh, 12)) : 0; // or it was reset
        typedSeen = world.typed;
        counting = true;
        if (hits) {
            typedRun = now - typedAt > 1.4 ? hits : typedRun + hits;
            typedAt = now;
        }
        // A shortcut or two is not typing.
        const bool busy = typedRun >= 4 && now - typedAt < (writing.away ? 2.25 : 1.5);
        if (writing.walking() || writing.returning) {
            called = false;
            return;
        }
        if (mode == Mode::Type) {
            for (int i = 0; i < std::min(hits, 2); i++) {
                struck[nextPaw] = now;
                nextPaw ^= 1;
            }
            if (moved)
                rouse(true);
            else if (now - typedAt > 2.4 || (watching() && now > alongUntil)) {
                play(Mode::Sit, .30);
                quiet = opt.idleDelay;
                alongDue = now + 45 + 70 * roll(whims);
            }
            return;
        }
        const bool free = mode == Mode::Stand ? gait == Still && !strike.on && !body.dash.active && meow < 0 &&
                                                   quiet > (writing.away ? .06 : .45)
                          : watching()        ? mode == Mode::Watch
                                              : asleepOrSettling(mode) || mode == Mode::Groove || sleeping(mode) ||
                                                    (mode == Mode::Aside && back == Mode::Sit) || mode == Mode::Wake;
        // While he watches, he only plays along now and then.
        called = busy && !moved && !holding && !buttons && free && (!watching() || (now > alongDue && plan < 0));
        if (!called)
            return;
        // Round to the front first, where both paws can be seen.
        const double front = -.24;
        const auto root = screenOf(floorOf(pointer) - facing(front) * body.reach(size));
        const bool room = root.y - screen.top > 70. * unit;
        if (writing.away && std::abs(wrap(front - body.yaw)) > .10)
            return;
        if (room && std::abs(wrap(front - body.yaw)) > .10) {
            if (mode != Mode::Stand)
                play(Mode::Stand, .22);
            if (!body.orbit.active || std::abs(wrap(body.orbit.to - front)) > .01)
                body.orbit = {front, 5.2, true};
        } else if (!body.orbit.active) {
            play(Mode::Type, .26);
            struck = {-10, -10};
            alongUntil = now + 9 + 8 * roll(whims);
        }
    }

    // ---- Toys --------------------------------------------------------------
    Vec target() const { return after ? bait : floorOf(pointer); }
    void leap(int how) {
        leaping = how;
        leapFrom = body.root;
        play(Mode::Leap, .08);
    }
    void covet(bool moved, double dt) {
        const bool was = after;
        const double lurch = distance(lure.at, lureWas) / scale / std::max(dt, 1e-3);
        lureWas = lure.at;
        lureStill = lurch < 45. ? lureStill + dt : 0.;
        leapAgain = std::max(0., leapAgain - dt);
        // Once he has it in his teeth, or has made himself comfortable, a twitch of the
        // mouse won't get him away from it.
        const bool settled = mode == Mode::Eat || mode == Mode::Boxed || mode == Mode::Leap || mode == Mode::Pounce;
        const bool called_ = moved || buttons || holding || meow >= 0 || strike.on;
        const bool busy = mode == Mode::Fall || mode == Mode::Purr || mode == Mode::Roll || mode == Mode::Load ||
                          mode == Mode::Held;
        if (called_)
            wantedAt = now;
        if (mode == Mode::Boxed && (called_ || lure.kind != SCLureBox)) {
            after = false;
            leap(LeapOut);
            return;
        }
        if (mode == Mode::Eat && (lure.kind != SCLureFood || distance(lure.at, screenOf(bait)) / scale > 30.)) {
            after = false;
            begin(SCYum, Mode::Stand);
            still();
            return;
        }
        if (settled)
            return;
        const double patience = was ? .05 : lure.kind == SCLureBox ? 1.5 : .55;
        after = lure.kind != SCLureNone && !busy && !called_ && now - std::max(movedAt, wantedAt) > patience &&
                pointerMode != 0;
        if (!after) {
            if (mode == Mode::Stalk && was)
                play(Mode::Stand, .09);
            return;
        }
        astray = true;
        if (!was) {
            bait = body.paws(size);
            baitPace = {};
            if (mode != Mode::Stand)
                rouse(true);
        }
        quiet = 0;
        // Run up to it, and slow down in time.
        const Vec prize = floorOf(lure.at);
        const double off = lure.kind == SCLurePrey ? 34. : lure.kind == SCLureWings ? 26. : 0.;
        Vec gap = prize - bait;
        double far = length(gap) / unit;
        if (off > 0 && far > 1e-6) {
            gap = gap * (std::max(0., far - off) / far);
            far = length(gap) / unit;
        }
        const double fastest = lure.kind == SCLureWings ? 260. : 620., wanted = std::min(fastest, far * 5.5);
        const Vec pace = far > .5 ? gap * (wanted / far) : Vec{};
        baitPace = baitPace + (pace - baitPace) * closing(dt, .07);
        bait = bait + baitPace * dt;
        if (mode != Mode::Stand || body.dash.active)
            return;
        const bool there = far < 3. && length(bait - body.paws(size)) < 9. * unit;
        switch (lure.kind) {
        case SCLureFood:
            if (there)
                play(Mode::Eat, .20);
            break;
        case SCLurePrey:
            if (far < 74. && lureStill > .12)
                stalk();
            break;
        case SCLureWings:
            watched = far < 34. ? watched + dt : 0;
            if (watched > .35 && lure.high < 86. * unit && leapAgain <= 0) {
                leap(LeapUp);
                leapAgain = 1.6 + 1.8 * roll(whims);
            }
            break;
        case SCLureBox:
            if (far < 60.)
                leap(LeapIn);
            break;
        default:
            break;
        }
    }

    // ---- In your hands -----------------------------------------------------
    /// Fingers on the trackpad do something, and he goes along with it.
    void handle(double dt) {
        const bool fresh = touchKnown && touch.serial != touchSeen && now - touch.at < .7;
        touchKnown = true;
        touchSeen = touch.serial;
        // He has his paws full, or is upside down, or is none of your business just now.
        const bool deaf = mode == Mode::Fall || mode == Mode::Boxed || mode == Mode::Leap || mode == Mode::Pounce ||
                          holding || held > 0 || roaming || errand.kind != SCErrandNone;
        if (fresh && !deaf) {
            twisting = sliding = false;
            switch (touch.kind) {
            case SCGestureTwist:
                twisting = true;
                break;
            case SCGestureSwipe:
                sliding = touch.slide.x != 0;
                slid = 0;
                if (!sliding)
                    take(touch.slide.y < 0 ? SCRear : SCDuck);
                break;
            case SCGesturePinch:
                take(touch.zoom > 0 ? SCPuff : SCTiny);
                break;
            case SCGestureGather:
                take(touch.zoom > 0 ? SCStar : SCHuddle);
                break;
            case SCGestureDoubleTap:
                take(SCBoop);
                break;
            case SCGestureTripleTap:
                take(SCWonder);
                break;
            default:
                break;
            }
            if (twisting || sliding) {
                still();
                strike.on = false;
                queued = 0;
                if (mode != Mode::Stand)
                    play(Mode::Stand, .16);
                twistFrom = body.yaw;
            }
        }
        if (deaf)
            twisting = sliding = false;
        if (twisting) {
            quiet = 0;
            // Round the pointer he goes, a little further than the fingers.
            body.orbit = {twistFrom - 1.5 * touch.turn, 13., true};
            twisting = touch.live;
        }
        // The desktop goes by under his feet, so he has to run to stay where he is.
        double pace = 0;
        if (sliding) {
            quiet = 0;
            if (dt > 0)
                pace = std::clamp((touch.slide.x - slid) / dt * 6.5, -1500., 1500.);
            slid = touch.slide.x;
            sliding = touch.live;
        }
        // After a flick it takes a moment to come to rest.
        slidePace += (pace - slidePace) * closing(dt, sliding ? .045 : .20);
        if (std::abs(slidePace) < 12 && !sliding)
            slidePace = 0;
        if (std::abs(slidePace) > 60 && mode == Mode::Stand && !deaf) {
            quiet = 0;
            body.orbit = {slidePace > 0 ? -1.32 : 1.32, 15., true};
        }
        under = mode == Mode::Stand && !deaf ? Vec{slidePace * unit, 0} : Vec{};
    }
    void take(int clip) {
        for (int i = 0; i < int(std::size(grips)); i++)
            if (grips[i].clip == clip)
                gripped = i;
        body.orbit.active = body.dash.active = false;
        strike.on = false;
        queued = 0;
        afterDash = false;
        meow = -1;
        play(Mode::Held, .12);
        still();
        grace = 24;
        grip = 0;
        letting = grips[gripped].held <= 0;
    }
    /// How far the fingers want him to go, from 0 to 1. The first bit of the way counts most.
    double wanted() const {
        const auto much = [](double v, double most) { return 1 - std::exp(-2.6 * std::max(0., v) / most); };
        switch (grips[gripped].clip) {
        case SCPuff:
            return much(touch.zoom, 1.5);
        case SCTiny:
            return much(-touch.zoom, 1.5);
        case SCStar:
            return much(touch.zoom, .9);
        case SCHuddle:
            return much(-touch.zoom, .9);
        case SCRear:
            return much(-touch.slide.y, 44.);
        default:
            return much(touch.slide.y, 44.);
        }
    }
    void beHeld(double dt, const SCOptions &opt, bool moved, double strayed) {
        const auto &g = grips[gripped];
        quiet = 0;
        if (!letting) {
            // Through the middle and out on the other side.
            const bool both = g.clip == SCPuff || g.clip == SCTiny || g.clip == SCStar || g.clip == SCHuddle;
            if (both && grip < .05 && (touch.zoom > 0) != (g.clip == SCPuff || g.clip == SCStar)) {
                const double was = grip;
                const int other = g.clip == SCPuff ? SCTiny : g.clip == SCTiny ? SCPuff : g.clip == SCStar ? SCHuddle : SCStar;
                for (int i = 0; i < int(std::size(grips)); i++)
                    if (grips[i].clip == other)
                        gripped = i;
                grip = was;
            }
            grip += (wanted() - grip) * closing(dt, .032);
            phase = grips[gripped].held * grip;
            if (!touch.live) {
                letting = true;
                if (grip < .22) {
                    play(Mode::Stand, .24); // hardly worth it
                    still();
                    return;
                }
                if (grip < .97)
                    easing.begin(.14);
                phase = grips[gripped].held;
            }
            return;
        }
        advance(dt, opt, g.clip);
        if (moved && strayed > 24.) {
            play(Mode::Stand, .17);
        } else if (phase >= 1.) {
            play(Mode::Stand, .14);
            still();
        }
    }
    /// How large he is just now, compared with his own size.
    void breathe(double dt) {
        double to = 0;
        bool firm = false;
        if (mode == Mode::Held) {
            const auto &g = grips[gripped];
            const double s = phase * sc_clip(g.clip).seconds;
            if (g.clip == SCBoop) {
                to = g.swell * ramp(.14, .40, s) * (1 - ramp(.92, 1.24, s));
                firm = true;
            } else if (g.held > 0 && s < .86) {
                to = g.swell * std::min(1., phase / g.held);
                firm = s < .8;
            }
            to *= posing ? .3 : 1.; // there is only so much room on a page
        }
        if (firm) {
            const double was = swell;
            swell += (to - swell) * closing(dt, .030);
            if (dt > 0)
                swellPace += ((swell - was) / dt - swellPace) * closing(dt, .05);
            return;
        }
        // Let go, he springs back, and then some.
        const int steps = std::max(1, int(std::ceil(dt / .004)));
        for (int i = 0; i < steps && dt > 0; i++) {
            const double h = dt / steps;
            swellPace += ((to - swell) * 330. - swellPace * 13.) * h;
            swell += swellPace * h;
        }
        if (std::abs(swell) < .0015 && std::abs(swellPace) < .02)
            swell = swellPace = 0;
    }

    // ---- Making way --------------------------------------------------------
    bool watching() const { return errand.kind == SCErrandWatch; }
    /// 0 while nothing happens over there, and 1 in the thick of it.
    double heat() const { return std::min(1., bustle); }
    /// He has been sent somewhere, or called back. Either way he runs, whatever he was at.
    void setOff(SCPoint to) {
        const bool home_ = errand.kind == SCErrandNone;
        const bool news = errand.kind != sent.kind || entering ||
                          (!home_ && distance(errand.at, sent.at) > 24. * unit);
        sent = errand;
        if (!news)
            return;
        strokes.clear();
        track.clear();
        shake = {};
        answer = Shake::None;
        strike.on = false;
        queued = swats = 0;
        afterDash = after = astray = called = false;
        body.orbit.active = false;
        holding = SCHoldNothing;
        held = 0;
        meow = creepAt = -10;
        plan = request = -1;
        wheelUntil = demoUntil = loadUntil = -10;
        pointer = home = to;
        hand = floorOf(to);
        movedAt = now;
        quiet = grace = 0;
        if (mode == Mode::Fall || (mode == Mode::Aside && back != Mode::Sleep))
            play(Mode::Stand, .18);
        else
            rouse(true);
        const double far = std::max(0., length(hand - body.root) / unit);
        if (!entering && !home_ && mode == Mode::Stand)
            startle = 1; // what was that?
        body.startDash(hand, size, home_ ? .40 : std::clamp(far / 1900., .70, 1.3));
        roaming = true;
        entering = false;
        bustle = sleepy = 0;
        pressing = false;
        amuseDue = now + 12 + 16 * roll(whims);
        alongDue = now + 16 + 24 * roll(whims);
        eyeMoved = now;
        glance = {};
        atYou = false;
    }
    /// The way he sits to watch: toward it, but round to the front far enough to be seen.
    double vantage() const {
        const double x = errand.look.x - shownAt.x, y = errand.look.y - shownAt.y;
        const double to = std::atan2(x, y), side = std::sin(to);
        const double open = std::clamp(std::abs(to) - .80 * std::sqrt(std::abs(side)), 0., pi - .46);
        return std::copysign(open, std::abs(side) > .08 ? side : body.yaw);
    }
    /// Where he does his tricks: the nearest way round that shows his face.
    double stage() const { return body.yaw < -.35 && body.yaw > -1.25 ? wrap(body.yaw) : southWest; }
    /// What he has his eyes on: the arrow over there, or whatever else goes on.
    void lookAbout() {
        if (distance(errand.eye, eyeWas) > 3. * scale) {
            eyeMoved = now;
            glance = {};
            atYou = false;
        } else if (now - eyeMoved > .8 && now > glanceUntil) {
            const double wide = 2 * roll(whims) - 1, high = 2 * roll(whims) - 1;
            glance = {wide * 420. * unit, high * 170. * unit};
            atYou = roll(whims) < .14;
            glanceUntil = now + (atYou ? .9 : .5 + 2.4 * roll(whims) * (1.2 - heat()));
        }
        eyeWas = errand.eye;
    }
    Vec spotted() const {
        if (atYou)
            return body.root + facing(0) * (9 * size);
        // His eyes go there, but his head only so far that his face can still be seen.
        const Vec there = floorOf({errand.eye.x + glance.x, errand.eye.y + glance.y});
        const double off = wrap(bearing(there - body.root) - body.yaw), out = body.yaw > 0 ? 1 : -1;
        return body.root + facing(body.yaw + (off * out > 0 ? out * std::min(.30, .40 * off * out) : off)) * (9 * size);
    }
    /// How much is going on over there. All he knows is how often something is pressed.
    void follow(double dt) {
        const uint32_t fresh = errand.pressed - pressedSeen;
        pressedSeen = errand.pressed;
        if (pressing && fresh < 400)
            bustle += .055 * fresh;
        pressing = true;
        bustle = std::min(1.3, bustle * std::exp(-dt / 4.));
    }
    /// Something to do in between, now that he has watched for a while.
    void amuse() {
        amuseDue = now + 13 + 27 * roll(whims);
        const double r = roll(whims);
        if (heat() > .30 && r < .55) {
            if (r < .20) {
                begin(SCPerk, Mode::Stand); // well played
            } else { // he wants to have a go, too
                play(Mode::Stand, .16);
                swats = 2 + int(3 * roll(whims));
                swatAt = now + .22;
            }
        } else if (world.tricks) {
            plan = world.tired ? int(SCYawn)
                               : deal({SCYawn, SCScratch, SCTailChase, SCKnead, SCGroom, SCStretch}, tricksDone);
            play(Mode::Stand, .20);
        }
    }

    // ---- Decisions ---------------------------------------------------------
    static constexpr double lowerRate = 1.384;
    bool scheduled() const { return napAfter > 0 && !watching() && !posing && errand.kind == SCErrandNone; }
    double lieAfter(const SCOptions &opt) const {
        if (!scheduled())
            return opt.idleDelay * 1.35 + .85;
        // Sleep at the requested time, even if a slower pet takes longer to lie down.
        return std::max(opt.idleDelay + .5, napAfter - sc_clip(SCLie).seconds / (lowerRate * opt.speed));
    }
    void advance(double dt, const SCOptions &opt, int clip, double rate = 1) {
        phase += dt * opt.speed * rate / sc_clip(clip).seconds;
        if (sc_clip(clip).loops)
            phase -= std::floor(phase);
    }
    void restful(double &at, int clip, double dt, const SCOptions &opt) {
        at += dt * opt.speed * attention.rate / sc_clip(clip).seconds;
        if (at >= 1) {
            at -= std::floor(at);
            if (scheduled())
                attention.next([&] { return roll(curiosity); });
        }
    }
    void decide(double dt, const SCOptions &opt) {
        const double strayed = distance(pointer, home) / scale;
        const auto v = track.velocity(now);
        const double speed = std::hypot(v.x, v.y) / scale;
        const double least = std::max(grace, mode == Mode::Lie || sleeping(mode) ? 5.
                                             : mode == Mode::Sit                      ? 3.5
                                                                                      : 2.5);
        const bool moved = strayed > least;
        const bool loading = loadingNow();
        quiet += dt;
        if (now - shookAt > .35) {
            shake = {};
            if (now > calmFrom && mode != Mode::Fall && mode != Mode::Purr) {
                armed = true;
                answered = false;
            }
        }
        if (holding || grasp > .01)
            quiet = 0;
        if (stroke.pending) {
            stroke.pending = false;
            if (posing && !holding && !strike.on && !body.dash.active && !entering &&
                (mode == Mode::Stand || mode == Mode::Sit || mode == Mode::Aside || stroke.active)) {
                if (!stroke.active) {
                    const auto point = stroke.point;
                    play(Mode::Purr, .16);
                    stroke.active = true;
                    stroke.began = now;
                    stroke.point = point;
                    purrAt = pointer;
                    petting = 1;
                    meow = -1;
                    // A dog greets the first stroke with a bark. Further
                    // samples continue this gesture without retriggering it.
                    cue = model && model->species == SCSpeciesDog ? SCVoiceBark : affection();
                }
                lastStroke = now;
                amuseDue = now + 9;
            }
        }
        if (answer != Shake::None) {
            const auto kind = answer;
            answer = Shake::None;
            if (!(kind == Shake::Gentle && mode == Mode::Fall))
                perform(kind);
        }
        if (dt > 0) {
            const double turned = now < demoUntil ? 1800. : std::abs(wheel) / dt;
            wheelPace += (turned - wheelPace) * closing(dt, .14);
        }
        wheel = 0;
        const bool scrolling = now < wheelUntil;
        if (scrolling && mode != Mode::Roll && mode != Mode::Fall && mode != Mode::Held && !strike.on && !afterDash &&
            !holding) {
            play(Mode::Roll, mode == Mode::Stand && gait == Still ? .09 : .15);
            tumble.begin(wheelWay);
            meow = -1;
            const double side = std::sin(body.yaw) > 0 ? 1. : -1.;
            if (!body.dash.active && effort < 23.2)
                body.orbit = {side * 65 * pi / 180, 6.2, true};
        }

        const auto brisk = [&] { return strayed > 26. || speed > 260. || loading; };
        if (watching()) {
            follow(dt);
            lookAbout();
        }
        handle(dt);
        covet(moved, dt);
        suspect(moved, speed);
        type(moved, opt);
        // Playback activity is already debounced by the host. A new session
        // must not inherit the spent dance budget or an overdue nap. Otherwise
        // a sleeping pet enters Groove and immediately lies down on this tick.
        if (world.music && (!heard || (world.music == 2 && heard != 2))) {
            grooved = 0;
            if (!moved && !posing && !loading && !holding && !strike.on &&
                (mode == Mode::Lie || sleeping(mode) || (mode == Mode::Sit && !watching()))) {
                if (scheduled()) quiet = 0;
                play(Mode::Groove, .45);
            }
        }
        heard = world.music;
        switch (mode) {
        case Mode::Fall:
            advance(dt, opt, fall);
            still();
            if (phase >= 1.) {
                play(Mode::Stand, .12);
                calmFrom = now + 1.2;
                armed = false;
                if (length(floorOf(pointer) - body.root) > body.reach(size) + 35. * unit)
                    body.startDash(floorOf(pointer), size);
            }
            break;
        case Mode::Purr:
            advance(dt, opt, SCPurr);
            still();
            if (!dog()) {
                // A distant pointer stops asking for another breath. It
                // cannot cut the current performance (or its audio) short.
                if (phase >= 1.) {
                    const bool near = stroke.active || distance(pointer, purrAt) / scale < std::max(93., 1.2 * purrSpan);
                    if (near && now - lastStroke < .34) {
                        phase -= 1.;
                        ++petting;
                        cue = affection();
                    } else {
                        play(Mode::Stand, .16);
                        purrFrom = now + 1.2;
                    }
                }
            } else if (stroke.active) {
                if (!posing || (now - lastStroke > .51 && now - stroke.began > .86)) {
                    play(Mode::Stand, .29);
                } else if (phase >= 1.) {
                    phase -= 1.;
                    ++petting;
                }
            } else {
                purrAway = length(floorOf(pointer) - floorOf(purrAt)) / scale > std::max(93., purrSpan * 1.2)
                               ? purrAway + dt : 0;
                if (phase >= 1. || purrAway > .14) {
                    play(Mode::Stand, .14);
                    purrFrom = now + 1.2;
                }
            }
            break;
        case Mode::Wake: {
            const double risen = model ? model->riseAt : .36;
            if (longWake) {
                advance(dt, opt, SCWake);
                if (strayed > std::max(26., grace) || (speed > 260. && strayed > grace + 8.))
                    rouse(true);
                else if (phase >= 1.) {
                    play(Mode::Stand, .05);
                    still();
                }
            } else {
                // On his feet after a quarter of a second, wherever he was going to end up.
                phase += dt * std::max(1., opt.speed) * risen / .26;
                if (phase >= risen) {
                    play(Mode::Stand, .18);
                    still();
                }
            }
            break;
        }
        case Mode::Watch:
            // His tail gives away how exciting it is.
            advance(dt, opt, SCSit, 1 + 1.1 * heat());
            sleepy += dt * (heat() < .15 ? 1. : .45);
            if (!watching() || std::abs(wrap(vantage() - body.yaw)) > .55)
                play(Mode::Stand, .18); // it is somewhere else now
            else if (sleepy > 270.) {
                plan = SCLie;
                play(Mode::Stand, .22);
            } else if (world.music && (world.music == 2 || (grooved < 40. && now - since > 5.))) {
                play(Mode::Groove, .30);
            } else if (now > amuseDue)
                amuse();
            break;
        case Mode::Sit:
            if (posing && !moved && !loading) {
                advance(dt, opt, SCSit);
                if (now - since > 1.1)
                    play(Mode::Stand, .22);
                break;
            }
            if (watching() && !moved) {
                advance(dt, opt, SCSit);
                const double sat = now - since;
                if (plan < 0) {
                    if (sat > .8)
                        play(Mode::Stand, .20); // and back to the game
                } else if (sat > .5) {
                    if (plan == SCLie)
                        play(Mode::Lie, .12);
                    else
                        begin(plan, Mode::Sit);
                    plan = -1;
                }
                break;
            }
            restful(phase, SCSit, dt, opt);
            if (moved || loading)
                rouse(brisk());
            else if (scheduled() && quiet >= lieAfter(opt))
                play(Mode::Lie, .15);
            else if (world.music && quiet > std::min(.65, opt.idleDelay + .25) && (grooved < 180. || world.music == 2))
                play(Mode::Groove, .24);
            else if (scheduled()) {
                // Let him settle into the seated loop before any fidget. Keep
                // enough time for the longest trick and a quiet breath afterwards.
                if (world.tricks && now > trickDue && quiet > opt.idleDelay + sc_clip(SCSit).seconds / opt.speed &&
                    lieAfter(opt) - quiet > 4.1 / opt.speed) {
                    begin(world.tired ? int(SCYawn)
                                      : deal({SCYawn, SCScratch, SCTailChase, SCKnead, SCGroom, SCStretch}, tricksDone),
                          Mode::Sit);
                }
            }
            else if (!asided && quiet > opt.idleDelay + .40 && now > trickDue && world.tricks) {
                // Now and then something of his own, before he lies down.
                begin(world.tired ? int(SCYawn)
                                  : deal({SCYawn, SCScratch, SCTailChase, SCKnead, SCGroom, SCStretch}, tricksDone),
                      Mode::Sit);
            } else if (!asided && quiet > opt.idleDelay + .55 && lieAfter(opt) - quiet > 3.2) {
                // With a longer wait there is time to be a cat about it.
                asided = true;
                if (const double r = chance(); r < .6)
                    begin(r < .35 ? SCGroom : SCStretch, Mode::Sit);
            } else if (quiet > lieAfter(opt))
                play(Mode::Lie, .12);
            break;
        case Mode::Groove:
            advance(dt, opt, SCGroove);
            grooved += dt;
            if (moved || loading)
                rouse(brisk());
            else if (scheduled() && quiet >= lieAfter(opt) && world.music != 2)
                play(Mode::Lie, .30);
            else if (!world.music || (world.music != 2 && grooved > (watching() ? 40. : 180.))) {
                play(Mode::Sit, .26);
                if (!scheduled())
                    quiet = opt.idleDelay;
            }
            break;
        case Mode::Type:
            break;
        case Mode::Held:
            beHeld(dt, opt, moved, strayed);
            break;
        case Mode::Stalk: {
            advance(dt, opt, SCStalk);
            stalked += dt * opt.speed;
            quiet = 0;
            const double gap = length((after ? floorOf(lure.at) : floorOf(pointer)) - body.paws(size)) / unit;
            if (after ? gap > 150. || lure.kind != SCLurePrey : speed > 520. || gap > 300.) {
                play(Mode::Stand, .09); // that is no longer creeping
                pounceDue = now + 12 + 20 * roll(whims);
            } else if (stalked > stalkFor) {
                leapFrom = body.root;
                leapAt = after ? floorOf(lure.at) : floorOf(pointer);
                astray = true; // he may land where it was
                play(Mode::Pounce, .06);
            }
            break;
        }
        case Mode::Pounce: {
            const double before = phase;
            advance(dt, opt, SCPounce);
            quiet = 0;
            landing = before < .57 && phase >= .57; // got it
            if (phase >= 1.) {
                play(Mode::Stand, .12);
                still();
                pounceDue = now + 30 + 45 * roll(whims);
                bait = body.paws(size);
                baitPace = {};
            }
            break;
        }
        case Mode::Eat:
            advance(dt, opt, SCEat);
            quiet = 0;
            break;
        case Mode::Leap:
            advance(dt, opt, SCLeap);
            quiet = 0;
            if (leaping != LeapUp && phase > .44)
                within = leaping == LeapIn; // over the edge
            if (phase >= 1. || (leaping == LeapIn && phase > .80)) {
                if (leaping == LeapIn) {
                    play(Mode::Boxed, .22);
                    boxedFor = 0;
                } else {
                    play(Mode::Stand, .12);
                    still();
                    bait = body.paws(size);
                    baitPace = {};
                }
            }
            break;
        case Mode::Boxed:
            // Three good looks, and then it is as good a bed as any.
            boxedFor += dt;
            advance(dt, opt, boxedFor < 12. ? SCPeek : SCSleep);
            break;
        case Mode::Lie:
            advance(dt, opt, SCLie, lowerRate);
            if (moved || loading)
                rouse(brisk());
            else if (phase >= 1.) {
                play(Mode::Sleep, .05);
                dozedAt = now;
                sleepy = 0;
                anticPause = 45;
                anticDue = now + 25 + 30 * roll(whims);
            }
            break;
        case Mode::Sleep:
            advance(dt, opt, SCSleep);
            if (moved || loading)
                rouse(brisk());
            else if (posing)
                rouse(false);
            else if (watching() && now - dozedAt > (heat() > .5 ? 45. : 330.)) {
                rouse(false); // did he miss anything?
                amuseDue = now + 25 + 20 * roll(whims);
            } else if (now > anticDue && world.tricks)
                begin(deal({SCDream, SCBelly, SCResettle}, anticsDone), Mode::Sleep);
            break;
        case Mode::Load:
            advance(dt, opt, SCLoading);
            if (moved)
                play(Mode::Stand, .16);
            else if (!loading) {
                play(Mode::Sit, .20);
                quiet = std::max(quiet, opt.idleDelay);
            }
            break;
        case Mode::Aside:
            advance(dt, opt, aside);
            if (moved)
                rouse(back != Mode::Sleep || brisk());
            else if (phase >= 1.) {
                play(back, .16);
                if (back == Mode::Sit) {
                    trickDue = now + (scheduled() ? 14 + 15 * roll(whims) : 35 + 55 * roll(whims));
                    quiet = std::min(quiet, lieAfter(opt) - .8); // he doesn't lie down at once
                } else if (back == Mode::Sleep) {
                    // The longer he sleeps the less he stirs, or he would never let the Mac rest.
                    anticDue = now + anticPause * (.8 + .5 * roll(whims));
                    anticPause = std::min(900., anticPause * 1.6);
                }
            }
            break;
        case Mode::Roll: {
            quiet = 0;
            const double wanted = scrolling ? wheelWay * mix(1.15, 3., ramp(250., 4500., wheelPace)) : 0.;
            if (scrolling && tumble.part == Wheel::Stumble) {
                tumble.begin(wheelWay);
                easing.begin(.13);
            } else if (tumble.resumed(scrolling)) {
                easing.begin(.12);
            }
            const double slice = since == now ? std::min(.033, dt) : dt;
            const auto before = tumble.part;
            if (tumble.advance(phase, slice, opt.speed, wanted)) {
                play(Mode::Stand, .10);
                still();
            } else if (before != Wheel::Stumble && tumble.part == Wheel::Stumble) {
                easing.begin(.095);
            }
            break;
        }
        case Mode::Stand:
            break;
        }
        if (moved && mode != Mode::Wake && mode != Mode::Held) {
            still();
            asided = false;
            grooved = 0;
            if (mode != Mode::Purr)
                body.orbit.active = false;
        }
        if (strike.on || body.dash.active)
            quiet = std::min(quiet, .05);
        if (meow >= 0 && !quietVoice)
            quiet = std::min(quiet, .1);
    }

    // ---- Movement ----------------------------------------------------------
    /// The resting direction that needs the least turning, looks out at the viewer
    /// over his right shoulder, and keeps him on the screen.
    double comfortable() const {
        const double yaw = wrap(body.yaw);
        const auto off = [&](double angle) {
            const auto root = screenOf(floorOf(pointer) - facing(angle) * body.reach(size));
            const double x = (root.x - screen.left) / unit, wide = screen.width / unit;
            const double y = (root.y - screen.top) / unit, high = screen.height / unit;
            return .052 * std::max({0., 23. - x, x - (wide - 23.)}) + (y > 70. && y < high ? 0. : 50.);
        };
        if (yaw > -1.35 && yaw < -.5 && off(yaw) == 0)
            return yaw;
        double best = southWest, least = 1e9;
        for (int i = -20; i <= 20; i++) {
            const double angle = i * pi / 20;
            const double cost = std::abs(wrap(angle - yaw)) +
                                3 * std::abs(wrap(angle - std::clamp(angle, -1.10, -.75))) + off(angle);
            if (cost < least) {
                least = cost;
                best = angle;
            }
        }
        return best;
    }
    void move(double dt, const SCOptions &opt) {
        if (writing.away) {
            walkToDesk(dt);
            return;
        }
        if (writing.returning && !body.dash.active &&
            (pointerMode != 1 || length(body.paws(size) - floorOf(pointer)) < 1.5 * unit))
            writing.returning = false;
        const bool shaking = !holding && shake.building() && mode != Mode::Fall && mode != Mode::Purr;
        if (shaking) {
            const SCPoint middle{shake.middle.x * scale, shake.middle.y * scale};
            if (held < .02)
                heldAt = middle;
            heldAt.x += (middle.x - heldAt.x) * closing(dt, .1);
            heldAt.y += (middle.y - heldAt.y) * closing(dt, .1);
            if (distance(pointer, heldAt) / scale > shake.span * 1.25 + 46.)
                shake = {};
        }
        held += ((shaking ? 1. : 0.) - held) * closing(dt, .05);
        if (held < .003)
            held = 0;
        // Whatever he carries rests on the floor, so its middle is above his paws.
        handLift += ((holding == SCHoldBall ? .165 * size : 0.) - handLift) * closing(dt, .06);
        const auto v = track.velocity(now);
        Vec speed = floorOf(v), goal = floorOf({pointer.x, pointer.y + handLift});
        if (held > 0) {
            goal = goal + (floorOf(heldAt) - goal) * held;
            speed = speed * (1 - held);
        }
        if (mode == Mode::Purr) {
            if (!dog()) {
                body.rest(dt);
                body.orbit = {};
                body.dash = {};
                hand = aim = body.paws(size);
                return;
            }
            goal = floorOf(purrAt);
            speed = {};
        }
        if (after) {
            goal = mode == Mode::Stalk || mode == Mode::Pounce ? floorOf(lure.at) : bait;
            speed = baitPace;
        } else if (astray && mode == Mode::Stand) {
            // Back to the pointer, on his own four feet.
            astray = false;
            hand = goal;
            if (length(goal - body.root) > body.reach(size) + 50. * unit)
                body.startDash(goal, size);
        }
        // Something else is his pointer now. It didn't travel here from the old one.
        const int eyed = !after ? 0 : mode == Mode::Stalk || mode == Mode::Pounce ? 1 : 2;
        if (eyed != eyedLast)
            hand = goal;
        eyedLast = eyed;
        aim = goal;
        const bool idle = mode == Mode::Stand && gait == Still && !holding && grasp <= 0 && !strike.on &&
                          !queued && !swats && !body.dash.active && held <= 0;
        if (idle && !greeting.active && !called && !body.orbit.active && meow < 0 && quiet > (loadingNow() || watching() ? .2 : .5)) {
            const double to = !watching() ? comfortable() : plan >= 0 ? stage() : vantage();
            if (std::abs(wrap(to - body.yaw)) > (watching() ? .10 : .25))
                body.orbit = {to, watching() ? 4.2 : 2.27, true};
        }
        if (body.orbit.active && (std::abs(wrap(body.orbit.to - body.yaw)) < .03 || strike.on))
            body.orbit.active = false;
        if (purrReturn > 0 && !body.dash.active) {
            purrReturn *= std::exp(-dt / .047);
            if (purrReturn < .008) purrReturn = 0;
        }
        body.slack = pointerMode == 1 && !roaming && !writing.returning ? purrReturn : 1.;
        body.extra = pointerMode == 0 && errand.kind == SCErrandNone ? .20 : 0.;
        body.grip = std::sqrt(opt.sensitivity);
        if (mode == Mode::Fall) {
            // Come round to the front during the turns, so that he always lands where
            // his face can be seen.
            if (const double s = phase * sc_clip(fall).seconds; s > .18 && s < 1.05 && dt > 0)
                body.face(body.yaw + wrap(southWest - body.yaw) * std::min(1., dt * opt.speed / (1.05 - s)));
            body.rest(dt);
        } else if (mode == Mode::Held) {
            // Round to where it can be seen best, with his paws where they are.
            const double off = wrap(grips[gripped].yaw - body.yaw);
            const auto was = body.root;
            body.turning += (std::clamp(off * 13., -9., 9.) - body.turning) * closing(dt, .04);
            body.face(body.yaw + body.turning * dt);
            body.root = body.root + (goal - facing(body.yaw) * body.reach(size) - body.root) * closing(dt, .05);
            body.velocity = dt > 0 ? (body.root - was) * (1 / dt) : Vec{};
        } else if (mode == Mode::Stalk) {
            // Down and back a little, with an eye on it.
            const double off = wrap(bearing(goal - body.root) - body.yaw);
            body.face(body.yaw + std::clamp(off, -3.4 * dt, 3.4 * dt));
            body.rest(dt);
            const double sneak = 30. * unit * (ramp(0., .30, stalked) - ramp(0., .30, stalked - dt));
            body.root = body.root - facing(body.yaw) * sneak;
        } else if (mode == Mode::Pounce) {
            const auto was = body.root;
            const double u = std::clamp((phase - .12) / .44, 0., 1.);
            // In the air there is only so much he can do about where he comes down.
            if (const auto off = goal - leapAt; u < 1 && length(off) > 1e-6)
                leapAt = leapAt + off * std::min(1., 260. * unit * dt / length(off));
            const auto to = leapAt - facing(body.yaw) * body.reach(size);
            body.root = leapFrom + (to - leapFrom) * ramp(0., 1., u);
            body.velocity = dt > 0 ? (body.root - was) * (1 / dt) : Vec{};
            leapt = 4 * u * (1 - u) * (13. + .10 * std::min(200., length(to - leapFrom) / unit));
        } else if (mode == Mode::Leap) {
            const auto was = body.root;
            const double u = std::clamp((phase - .16) / .52, 0., 1.), v = ramp(0., 1., u);
            if (leaping == LeapUp) {
                // Under it, or near enough to be sure of missing.
                const auto to = floorOf(lure.at) - facing(body.yaw) * (.30 * body.reach(size));
                Vec by = to - leapFrom;
                if (const double far = length(by); far > 46. * unit)
                    by = by * (46. * unit / far);
                body.root = leapFrom + by * v;
            } else {
                const bool in = leaping == LeapIn;
                const double faces = in ? -.52 : std::cos(body.yaw) > .3 ? body.yaw : southWest;
                body.face(body.yaw + wrap(faces - body.yaw) * closing(dt, .07));
                const auto to = in ? floorOf(lure.at) - facing(faces) * (.06 * size)
                                   : floorOf(pointer) - facing(body.yaw) * body.reach(size);
                body.root = leapFrom + (to - leapFrom) * v;
                leapt = 4 * u * (1 - u) * 26.;
            }
            body.velocity = dt > 0 ? (body.root - was) * (1 / dt) : Vec{};
        } else if (mode == Mode::Eat) {
            body.rest(dt);
            // His mouth to it, and not his paws.
            const auto to = bait - facing(body.yaw) * (.475 * size);
            body.root = body.root + (to - body.root) * closing(dt, .09);
        } else if (mode == Mode::Boxed) {
            body.rest(dt);
        } else if (asleepOrSettling(mode) || mode == Mode::Watch || (mode == Mode::Wake && (longWake || roaming)) ||
                   (mode == Mode::Aside && (back != Mode::Stand || aside == SCYum)) || mode == Mode::Type ||
                   mode == Mode::Groove) {
            body.rest(dt);
        } else if (dt > 0) {
            body.follow(dt, hand, goal, speed, size, held);
        }
        if (body.slack <= 0)
            body.root = goal - facing(body.yaw) * body.reach(size);
        hand = goal;
    }
    Vec aim{}; // where on the floor his paws are wanted

    // ---- Legs --------------------------------------------------------------
    Feet::Stance stance() const {
        Feet::Stance s;
        s.root = body.root;
        s.yaw = body.yaw;
        s.size = size;
        s.velocity = body.velocity - under;
        s.turning = body.turning;
        s.still = gait == Still;
        s.running = gait == Running;
        s.effort = effort;
        s.hurry = release;
        return s;
    }
    /// Begin a stride at the moment that best suits where his paws already are.
    double nearestStep(int clip) const {
        double best = 0, least = 1e9;
        const auto s = stance();
        for (int i = 0; model && i < 24; i++) {
            const double cost = feet.fit(model->at(clip, i / 24.), s);
            if (cost < least) {
                least = cost;
                best = i / 24.;
            }
        }
        return best;
    }
    double strideOf(int g) const {
        const int clip = g == Running ? SCRun : SCWalk;
        const double own = model ? model->clips[clip].stride : 0;
        return (own > 0 ? own : g == Running ? 3.33 : 1.33) * 34.94; // points at the standard size
    }
    // A bound lingers over the two airborne beats of a gallop. Sampling
    // this only once per display frame can skip an entire beat at 30 Hz.
    // Integrate a continuous seconds-per-stride curve through both beats.
    // Their eased shoulders preserve the original time spent aloft.
    void bound(double dt, double speed, double excess, double quickest, double direction) {
        const double fast = ramp(1., 2., excess);
        const double ground = 1 / (quickest * mix(1., 1.45, fast));
        const double glide = 1 / mix(quickest, 2.7, fast);
        const double lift = 10.4 * ramp(1., 2.4, excess);
        const auto rate = [&](double u) {
            const double flight = ramp(.32, .36, u) - ramp(.40, .44, u)
                                + ramp(.78, .82, u) - ramp(.948, .988, u);
            return direction / mix(ground, glide, flight);
        };
        // The most a substep can cover is a quarter of a shoulder.
        const int steps = std::max(1, int(std::ceil(dt * speed * 720 - 1e-9)));
        const double h = dt * speed / steps, settle = closing(dt / steps, .03);
        for (int i = 0; i < steps; ++i) {
            double middle = foot + .5 * h * rate(foot);
            middle -= std::floor(middle);
            foot += h * rate(middle);
            foot -= std::floor(foot);
            const double x = middle < .6 ? (middle - .38) / .04 : (middle - .884) / .084;
            const double rise = std::max(0., 1. - x * x);
            // Both the rise and its velocity vanish on contact.
            floating += (lift * rise * rise * (1 + (4. / 3) * x * x) - floating) * settle;
        }
    }
    void walk(double dt, double clock, const SCOptions &opt) {
        const auto ahead = facing(body.yaw);
        const Vec over = body.velocity - under; // the floor, which may be going somewhere itself
        const double along = dot(over, ahead) / unit;
        const double across = (over.x * ahead.z - over.z * ahead.x) / unit;
        if (length(under) > 0)
            feet.carry(under * dt);
        effort += (std::hypot(along, .45 * across) - effort) * closing(dt, .045);
        const double pace = effort * std::hypot(ahead.x, .72 * ahead.z);

        if (afterDash && (!body.dash.active || body.arrival(floorOf(pointer), size) < .07)) {
            afterDash = false;
            const auto queueing = queue;
            const int n = std::exchange(queued, 0);
            for (int i = 0; i < n; i++)
                tap(queueing[i]);
        }
        const int was = gait;
        if (mode == Mode::Stand) {
            if (holding && gait == Running)
                gait = Walking;
            lagging = pace < 10.4 ? lagging + dt : 0;
            if (gait == Running) {
                if (pace < 150.8)
                    gait = pace < 23.2 ? Still : Walking;
            } else if (pace > 214.6 && !holding && (hurrying += dt) > .07 * (1 - ramp(220., 336., pace)))
                gait = Running;
            else if (gait == Walking) {
                if (lagging > .05)
                    gait = Still;
            } else if (pace > 23.2 && (!body.orbit.active || length(under) > 40. * unit))
                gait = Walking;
            if (pace <= 214.6)
                hurrying = 0;
        } else {
            gait = Still;
            hurrying = lagging = 0;
        }
        if (gait != was) {
            attention = {};
            if (gait == Still) {
                idling = 0;
                strideMix = {};
                easing.begin(.17);
            } else {
                foot = nearestStep(gait == Running ? SCRun : SCWalk);
                if (!posture.active() || was != Still)
                    easing.begin(was == Still ? .13 : .11);
            }
        }
        if (mode == Mode::Stand && gait == Still)
            restful(idling, SCIdle, scheduled() ? clock : dt, opt);

        // His legs turn over exactly as fast as the floor goes by. In a hurry he takes
        // longer steps first, then quicker ones, and past that he bounds.
        release = 0;
        reachOut = 1;
        if (gait != Still) {
            const bool run = gait == Running;
            strideMix.move(run, effort, dt);
            const double stride = strideOf(gait) * strideMix.lengthScale(), quickest = run ? 4.7 : 4.2;
            // The appearance of depth comes from projection. A step away
            // from us gets faster, without making the legs any longer.
            reachOut = std::clamp(effort / (stride * (run ? 3.05 : 2.75)), 1., run ? 1.08 : 1.11);
            const double floor = length(over) / unit;
            // Fade through a sidestep instead of instantly stopping the
            // foot clock as the direction crosses the side of the body.
            const double forward = ramp(.29, .51, std::abs(along) / std::max(floor, 1e-9));
            double cycles = along * forward / (stride * reachOut);
            const double excess = std::abs(cycles) / quickest;
            if (run)
                release = ramp(1., 1.25, excess);
            const double speed = std::max(1., opt.speed);
            if (run && excess > 1) {
                bound(dt, speed, excess, quickest, std::copysign(1., cycles));
                return;
            }
            cycles = std::clamp(cycles, -quickest, quickest);
            if (run && std::abs(cycles) < 1.6)
                cycles = mix(cycles, 1.6, ramp(-.8, 0., cycles));
            foot += cycles * dt * speed;
            foot -= std::floor(foot);
        }
        floating *= std::exp(-dt / .03);
    }
    /// A paw comes down on the pointer, and the floor shows it.
    void ripple(double reach) {
        const auto way = screenOf(facing(body.yaw));
        const double along = std::hypot(way.x, way.y);
        std::rotate(rings.begin(), rings.end() - 1, rings.end());
        rings[0] = {after ? lure.at : pointer, {way.x / along, way.y / along}, 0., reach};
    }
    void swat(double dt, const SCOptions &opt) {
        for (auto &r : rings)
            if (r.age >= 0 && (r.age += dt / .5) >= 1)
                r.age = -1;
        if (landing)
            ripple(1.4);
        landing = false;
        if (!strike.on)
            return;
        const double seconds = sc_clip(strike.side).seconds;
        const double hurry = queued ? 1.7 : 1.;
        strike.t += dt / seconds * opt.speed * (strike.t < .4 ? hurry : hurry * 1.25);
        if (strike.t >= .4 && !strike.landed) {
            strike.landed = true;
            strike.at = aim;
            ripple(strike.side == SCBoth ? 1.4 : 1.);
        } else if (queued && strike.landed && strike.t > .48) {
            feet.letGo(striking());
            strike = {queue[0], .1, true, false, true, {}};
            std::rotate(queue.begin(), queue.begin() + 1, queue.end());
            --queued;
            easing.begin(.07);
        }
        if (strike.t >= 1) {
            strike.on = false;
            quiet = 0;
        }
    }
    void settle(double dt, const SCOptions &opt) {
        volumeCall.approach(dt, now);
        if (meow >= 0) {
            const double next = meow + dt * opt.speed / sc_clip(SCMeow).seconds;
            // The first call can hold its vowel. A late repeat never seeks
            // a jaw animation backwards or starts a second sound.
            meow = volumeCall.showing && now-volumeCall.last < .36 && meow <= .34
                ? std::min(next, .34) : next;
            if (meow >= 1) meow = -1;
        }
        const bool near = length(floorOf({pointer.x, pointer.y + handLift}) - body.root) <
                          body.reach(size) + 40. * unit;
        grasp += ((holding && mode == Mode::Stand && near ? 1. : 0.) - grasp) * closing(dt, .075);
        if (grasp < .01 && !holding)
            grasp = 0;
        if (drag.active >= 0 || drag.airborne() || drag.low > 0) {
            const auto v = track.velocity(now);
            drag.step(dt,opt.speed,effort,body.turning,grasp,std::hypot(v.x,v.y)/unit,mode==Mode::Stand && near);
        }
        startle = std::max(0., startle - dt / .3);
        const bool loading = loadingNow();
        waiting += ((loading ? 1. : 0.) - waiting) * closing(dt, .06);
        if (waiting < .004)
            waiting = waitTurn = 0;
        else
            waitTurn += dt;
        snooze += dt / snoreSeconds;
        const double plain = sleeping(mode) || (mode == Mode::Boxed && boxedFor > 12.5) ? 1.
                             : mode == Mode::Lie                                       ? ramp(.84, 1., phase)
                                                                                       : 0.;
        snoozing += (plain - snoozing) * closing(dt, plain > snoozing ? .05 : .09);
        if (snoozing < .004)
            snoozing = 0;
        singing += ((mode == Mode::Groove ? 1. : 0.) - singing) * closing(dt, .07);
        if (singing < .004)
            singing = 0;
        if (mode != Mode::Pounce && mode != Mode::Leap)
            leapt *= std::exp(-dt / .03);
        // Up, and down on the key at once. The other one is already on its way up.
        desk += ((mode == Mode::Type ? 1. : 0.) - desk) * closing(dt, .055);
        if (desk < .004)
            desk = 0;
        for (int i = 0; i < 2; i++) {
            const bool brisk = now - typedAt < .45;
            const double want = mode != Mode::Type || now - struck[i] < .075 ? 0. : !brisk ? .0 : i == nextPaw ? 1. : .35;
            lift[i] += (want - lift[i]) * closing(dt, want < lift[i] ? .017 : .045);
        }
        droop += ((world.tired && gait == Still && !strike.on ? 1. : 0.) - droop) * closing(dt, .35);
        if (greeting.active || greeting.request < 0 || mode != Mode::Stand || gait != Still || called ||
            strike.on || queued || afterDash || body.dash.active || body.orbit.active || held > 0 ||
            holding || grasp > 0 || meow >= 0)
            return;
        if (posing && !loading) {
            if (now > amuseDue && quiet > 4.) {
                amuseDue = now + 12 + 16 * roll(whims);
                if (world.tricks)
                    begin(deal({SCYawn, SCScratch, SCTailChase, SCKnead, SCGroom, SCStretch, SCListen}, tricksDone),
                          Mode::Sit);
            }
            return;
        }
        if (errand.kind != SCErrandNone) {
            if (watching() && swats > 0) {
                if (now > swatAt) {
                    tap(roll(whims) < .5 ? SCLeft : SCRight);
                    swatAt = now + .18;
                    swats--;
                    quiet = 0;
                }
            } else if (watching() && !after && quiet > .32) {
                if (std::abs(wrap((plan >= 0 ? stage() : vantage()) - body.yaw)) < .14)
                    play(plan >= 0 ? Mode::Sit : Mode::Watch, .34);
            }
            return;
        }
        if (loading) {
            if (quiet > .22)
                play(Mode::Load, .30);
        } else if (world.music && quiet > .65 && (grooved < 180. || world.music == 2)) {
            // A long personal sit delay should not look like a missed song.
            play(Mode::Groove, .32);
        } else if (quiet > opt.idleDelay) {
            play(Mode::Sit, .34);
            asided = false;
        } else if (!asided && opt.idleDelay > 4. && (!scheduled() || world.tricks)) {
            const double first = scheduled() ? sc_clip(SCIdle).seconds / opt.speed + .55 : 0.;
            const double reserve = scheduled() ? sc_clip(SCListen).seconds / opt.speed + .35 : 1.9;
            if (quiet < .2)
                asideAt = first + 2.2 + 1.9 * chance();
            else if (quiet > std::max(first, asideAt) && opt.idleDelay - quiet > reserve) {
                asided = true;
                const double r=chance();
                if (r<.33 && scheduled() && model && !writing.away && !greeting.request &&
                    opt.idleDelay-quiet>idle_act::duration(*model)/opt.speed+.32) {
                    idleBeat={0.,r<.165?-1.:1.,pointer};
                } else if (r < .55)
                    begin(SCListen, Mode::Stand);
                else if (r < .70)
                    say(scheduled());
                else if (scheduled() && model && !greeting.request && !writing.away &&
                         opt.idleDelay - quiet > 2.32 / opt.speed + .4) {
                    // Use the quiet window already reserved for a little trick.
                    // Keep the owner's sit and bedtime, even at half speed.
                    greeting.request = deal({SCFlourishSneeze, SCFlourishCatch, SCFlourishKiss,
                                             SCFlourishShow}, littleTricks);
                    greeting.target = roll(whims) < .5 ? -1. : 1.;
                }
            }
        }
    }

    // ---- The picture --------------------------------------------------------
    /// The clip that says most about what he is doing, and how far through it he is.
    std::pair<int, double> showing() const {
        if (acting >= 0)
            return {acting, actingAt};
        switch (mode) {
        case Mode::Fall:
            return {fall, phase};
        case Mode::Purr:
            return {SCPurr, phase};
        case Mode::Sit:
        case Mode::Watch:
            return {SCSit, phase};
        case Mode::Lie:
            return {SCLie, phase};
        case Mode::Sleep:
            return {SCSleep, phase};
        case Mode::Load:
            return {SCLoading, phase};
        case Mode::Wake:
            return {SCWake, phase};
        case Mode::Aside:
            return {aside, phase};
        case Mode::Stalk:
            return {SCStalk, phase};
        case Mode::Pounce:
            return {SCPounce, phase};
        case Mode::Eat:
            return {SCEat, phase};
        case Mode::Leap:
            return {SCLeap, phase};
        case Mode::Held:
            return {grips[gripped].clip, phase};
        case Mode::Boxed:
            return {boxedFor < 12. ? SCPeek : SCSleep, phase};
        case Mode::Groove:
            return {SCGroove, phase};
        case Mode::Type:
            return {SCType, lift[0] > lift[1] ? .25 * lift[0] : .5 + .25 * lift[1]};
        case Mode::Roll:
            if (tumble.part == Wheel::Stumble)
                return {SCIdle, tumble.time / sc_clip(SCIdle).seconds};
            return {SCRoll, phase - std::floor(phase)};
        default:
            break;
        }
        if (strike.on)
            return {strike.side, strike.t};
        if (grasp > .28)
            return {carrying == SCHoldNote ? SCGrip : SCCarry, foot};
        if (gait != Still)
            return {gait == Running ? SCRun : SCWalk, foot};
        if (meow >= 0)
            return {SCMeow, meow};
        return {SCIdle, idling};
    }
    static void lean(V3 &v, V3 a, V3 b, double by) { v = v + (a - b) * by; }
    /// Lay a paw strike over whatever else he is doing.
    void strikeOver(Pose &p, double dt) {
        strikeMoving += ((gait == Still ? 0. : 1.) - strikeMoving) * closing(dt, .05);
        const Pose m = model->at(strike.side, strike.t), d = model->at(strike.side, 0);
        const double f = (strike.chained ? 1. : ramp(0, .1, strike.t)) * (1 - ramp(.76, 1., strike.t));
        const double v = strikeMoving;
        const unsigned mask = striking();
        p.shiftHip((m.hip - d.hip) * (1 - .55 * v));
        p.shiftChest((m.chest - d.chest) * (1 - .3 * v));
        const double most = 1 - .15 * v;
        lean(p.head, m.head, d.head, most);
        lean(p.back, m.back, d.back, most);
        lean(p.face, m.face, d.face, most);
        lean(p.gaze, m.gaze, d.gaze, most);
        lean(p.offset, m.offset, d.offset, 1 - .6 * v);
        lean(p.tailRoot, m.tailRoot, d.tailRoot, most);
        p.bodyTwist += (m.bodyTwist - d.bodyTwist) * most;
        p.haunchTwist += (m.haunchTwist - d.haunchTwist) * most;
        p.squeeze += (m.squeeze - d.squeeze) * most;
        for (int s = 0; s < 2; s++) {
            lean(p.ears[s], m.ears[s], d.ears[s], most);
            p.blink[s] = std::clamp(p.blink[s] + (m.blink[s] - d.blink[s]) * most, 0., 1.);
        }
        for (int i = 0; i < tailJoints; i++)
            lean(p.tail[i], m.tail[i], d.tail[i], most);
        for (int i = 0; i < 4; i++) {
            auto &leg = p.legs[i];
            const auto &a = m.legs[i], &b = d.legs[i];
            if (mask >> i & 1) {
                const V3 root = leg.root;
                leg.paw = leg.paw + (a.paw - leg.paw) * f;
                leg.toe = leg.toe + (a.toe - leg.toe) * f;
                leg.bend = leg.bend + (a.bend - leg.bend) * f;
                leg.hock = leg.hock + (a.hock - leg.hock) * f;
                leg.root = root + ((a.root - m.chest) - (root - p.chest)) * f;
            } else {
                p.shiftPaw(i, (a.paw - b.paw) * (1 - v));
            }
        }
    }
    unsigned striking() const {
        if (!strike.on)
            return 0;
        return strike.side == SCLeft ? 1u : strike.side == SCRight ? 2u : 3u;
    }
    /// Reach for the very spot, though he may not be standing quite right for it.
    /// Tells how far his chest should come along.
    Vec reachFor(Pose &p, unsigned mask, V3 spot, Vec target, double amount) {
        const Facing f(body.yaw, spanFor(size));
        Vec off = target - (body.root + f.floor(spot));
        const double far = length(off), most = 30.2 * unit;
        if (far > most)
            off = off * (most / far);
        off = off * amount;
        for (int i = 0; i < 2; i++)
            if (mask >> i & 1) {
                p.shiftPaw(i, f.rig(off));
                feet.reaching(i, off);
            }
        return off * .25;
    }
    /// Only a gentle, repeated motion gets this small preparatory sway. The
    /// planted feet stay under the body until the full gesture is recognized.
    void wobble(Pose &p) const {
        const double at = (now - wobbleAt) / sc_clip(SCWobble).seconds;
        if (at <= 0 || at >= 1 || strike.on || holding || body.dash.active)
            return;
        const Pose m = model->at(SCWobble, at, false), start = model->at(SCWobble, 0, false);
        const double f = .61 * (1 - ramp(.61, 1., at));
        p.shiftChest((m.chest - start.chest) * f);
        p.shiftHip((m.hip - start.hip) * f);
        lean(p.head, m.head, start.head, f);
        lean(p.face, m.face, start.face, f);
        for (int i = 0; i < 2; ++i)
            lean(p.ears[i], m.ears[i], start.ears[i], f);
        if (model->edits) model->edits->apply(p, SCWobble, at, false);
    }
    void nuzzle(Pose &p, double dt) {
        // A nearby hand can guide the cheek. Fade that pressure to neutral
        // when it leaves, while the paws keep working at the same tempo.
        const Facing f(body.yaw, spanFor(size));
        const double near = 1 - ramp(32., 94., distance(pointer, purrAt) / scale);
        const double across = f.rig(floorOf(pointer) - floorOf(purrAt)).x;
        const double up = (purrAt.y - pointer.y) / f.span;
        const double x = stroke.active ? stroke.pressure.x : near * soften(across, .75);
        const double y = stroke.active ? stroke.pressure.y : near * soften(up, .65);
        cheek += (x - cheek) * closing(dt, .079);
        chin += (y - chin) * closing(dt, .112);
        p = model->standing;
        purrPose(p, *model, phase, cheek, chin, stroke.active ? stroke.pressure.z : 0., petting);
        if (model->edits) model->edits->apply(p, SCPurr, phase, model->clips[SCPurr].loops);
    }
    void scritch(Pose &p, double dt) {
        stroke.pressure = stroke.pressure + (stroke.point - stroke.pressure) * closing(dt, .082);
        const double side = stroke.pressure.x, up = stroke.pressure.y, back = stroke.pressure.z;
        const double seconds = now - stroke.began;
        if (wild()) {
            p = model->at(SCPurr, phase);
            p.head = p.head + V3{.071 * side, -.028 * back, .031 * up};
            p.face = p.face + V3{-5 * up, -9 * side, 6 * side};
        } else if (dog()) {
            // Use this dog's own tail shape and wag, with a little bounce
            // through the shoulders. Keep four paws down under the hand.
            p = model->at(SCIdle, seconds * .37);
            const double sway = std::sin(tau * 1.35 * seconds);
            const double breath = std::sin(tau * .77 * seconds);
            const double peek = ramp(.35, .43, phase) * (1 - ramp(.49, .58, phase));
            p.shiftChest({.068 * side, -.045, .024 * sway + .018 * breath});
            p.head = p.head + V3{.129 * side, -.045, .063 * up + .023 * sway};
            p.face = p.face + V3{-13 - 9 * up, -17 * side + 5 * sway, 8 * side};
            p.jaw = .38 + .18 * sway;
            for (int i = 0; i < 2; ++i) {
                p.blink[i] = std::max(p.blink[i], .98 - .65 * peek);
                p.ears[i] = p.ears[i] + V3{7 * sway, (i ? -1. : 1.) * (15 + 6 * breath), 7 * side};
            }
            if (model->edits) model->edits->apply(p, SCPurr, phase, model->clips[SCPurr].loops);
        } else {
            nuzzle(p, dt);
            return;
        }
        p.back.z += .088 * back;
        p.shiftHip({.048 * back * side, 0, .066 * back});
        p.ears[side < 0 ? 1 : 0].x += 6 * std::sin(17 * seconds) * (1 - back);
    }
    void greet(double dt, const SCOptions &opt, const SCInput &in) {
        auto &g = greeting;
        const int ask = std::exchange(g.request, 0);
        const bool free = model && !in.held && !in.pressed && !in.scroll && !touch.live && !strike.on &&
                          !holding && grasp <= .01 && !queued && !body.dash.active && !balloon.busy() &&
                          !roaming && !writing.away && !writing.returning && !after && meow < 0 &&
                          errand.kind == SCErrandNone && gait == Still;
        if (ask && free && fitsSpecies(model, ask)) {
            if (ask < 0) {
                if (loadingNow()) return;
                if (asleepOrSettling(mode) || mode == Mode::Aside)
                    rouse(true);
                if (mode == Mode::Wake || (mode == Mode::Stand && posture.active())) {
                    // Keep the same request through the rise. A real input
                    // still cancels it on the very next step.
                    g.request = ask;
                    still();
                    return;
                }
            }
            if (memeSeconds(ask) && !posing && asleepOrSettling(mode))
                rouse(true);
            if (posing && (stroke.active || mode == Mode::Aside || mode == Mode::Sit))
                play(Mode::Stand, .16);
            if (mode == Mode::Stand) {
                if (g.active)
                    easing.begin(.14);
                g.active = ask;
                if (ask < 0) still();
                g.side = g.target;
                g.phase = 0;
                g.from = in.pointer;
                body.orbit.active = false;
                amuseDue = now + 9;
            }
        }
        if (!g.active)
            return;
        if (!free || mode != Mode::Stand || distance(in.pointer, g.from) > 3.5 * scale ||
            (g.active < 0 && loadingNow())) {
            g.active = 0;
            if (mode == Mode::Stand)
                easing.begin(.13);
            return;
        }
        const double duration = g.active < 0 ? tricks::entry(-g.active).seconds : flourishSeconds(g.active);
        g.previous = g.phase;
        g.phase += dt * opt.speed / duration;
        if (g.phase >= 1)
            g.active = 0;
    }
    // Allow clearance for long plumes on turns and tall ears when hanging.
    // Shift the local origin, then counter-shift the anchor on screen so
    // every world position (including the grip) stays the same.
    SCPoint gripFrame{};
    SCPoint gripCamera{};
    void frameGrip() {
        if (mode != Mode::Stand || (grasp <= 0 && !(buttons & SCPrimary)))
            return;
        const Facing view(body.yaw,1);
        double far = 0;
        for (int i=0;i<model->tailLength;++i) {
            const auto joint = model->rig.tail[i];
            if (joint<0) break;
            const auto &b = bones[joint];
            const double end = view.floor(b.at + b.axes.y * (b.stretch.y * model->rig.length[joint])).x;
            if (std::abs(end)>std::abs(far)) far=end;
        }
        // Reserve room for the fur and the outline on both sides.
        const double shift = std::copysign(std::clamp(std::abs(far)-1.84,0.,.275),far);
        const double down = .124 * drag.suspended();
        if (!shift && !down) return;
        const auto translation = view.rig({-shift,down / depth});
        for(int i=0;i<model->rig.count;++i) bones[i].at = bones[i].at + translation;
        gripFrame = {shift * spanFor(size),-down * spanFor(size)};
    }
    void act(double dt) {
        // Frame offsets belong to one tick. The pose solver replaces each
        // animated joint, but leaves the costume attachment slots untouched.
        if (gripFrame.x || gripFrame.y) bones = {};
        gripFrame = {};
        const double spring = mode == Mode::Stand ? 5.2 * ramp(9., 15., std::abs(body.turning)) : 0.;
        hop = floating + 12.8 * std::sin(pi * startle) + spring + leapt;
        const bool attentive = mode == Mode::Stand || mode == Mode::Watch;
        const double lively = attentive ? 1. : mode == Mode::Sit || mode == Mode::Load ? .25 : 0.;
        weight.move(dt, (body.velocity - under) * (1 / unit), body.turning, lively);
        const auto v = track.velocity(now);
        const bool elsewhere = watching() && !body.dash.active && !after && !strike.on;
        const bool shows = posing && !body.dash.active && !strike.on && mode == Mode::Stand;
        const Vec eyed = after       ? floorOf(lure.at)
                         : elsewhere ? spotted()
                         : shows     ? body.root + Vec{glass.x - shownAt.x, 1.5 * size}
                                     : floorOf(pointer) + floorOf(v) * .12;
        weight.watch(dt, (eyed - body.root) * (1 / body.reach(size)), body.yaw, attentive, strike.on);
        const double above = shows ? (shownAt.y - .62 * size - glass.y) / (1.6 * size)
                                   : (shownAt.y - errand.look.y) / (4.5 * size);
        gazing += ((after && lure.kind == SCLureWings && attentive ? 1.
                    : shows                                       ? std::clamp(above, -.45, 1.)
                    : elsewhere && mode == Mode::Watch && !atYou  ? std::clamp(above, -.45, .55)
                                                                  : 0.) -
                   gazing) *
                  closing(dt, .12);
        if (!model)
            return;

        const auto [clip, at] = showing();
        Pose p;
        if (mode == Mode::Type)
            p = typing();
        else if (mode == Mode::Roll)
            p = tumble.pose(*model, at, body.yaw);
        else if (mode == Mode::Wake && !longWake)
            // The ears react first. The run takes over at the first full
            // extension, leaving the slower stretch to a gentle wake.
            p = model->at(SCQuick, .732 * at / model->riseAt);
        else if (mode == Mode::Sit)
            p = attention.pose(*model, SCSit, at);
        else if (mode != Mode::Stand)
            p = model->at(clip, at);
        else if (gait == Still)
            p = attention.pose(*model, SCIdle, idling);
        else {
            p = strideMix.sample(*model, gait == Running, foot);
            if (reachOut > 1)
                for (int i = 0; i < 4; i++) {
                    const double off = p.legs[i].paw.y - model->strideMiddle[gait == Running][i];
                    p.shiftPaw(i, {0, off * (reachOut - 1), 0});
                }
        }
        posture.apply(p, *model, gait != Still);
        if (stroke.active)
            scritch(p, dt);
        else if (mode == Mode::Purr && !dog() && !wild())
            nuzzle(p, dt);
        if (mode == Mode::Stand) {
            wobble(p);
            if (strike.on)
                strikeOver(p, dt);
            if (grasp > 0) {
                holdOver(p);
                if (naturalGrip()) drag.apply(p,*model,grasp);
            }
        }
        if (meow >= 0) {
            // Natural calls are layered on top of locomotion. Apply a saved
            // take after composing them so its paws, gaze and jumps survive.
            const Pose m = model->at(SCMeow, meow, false), d = model->at(SCMeow, 0, false);
            p.shiftHip(m.hip - d.hip);
            p.shiftChest(m.chest - d.chest);
            lean(p.head, m.head, d.head, 1);
            lean(p.face, m.face, d.face, 1);
            p.squeeze += m.squeeze - d.squeeze;
            p.jaw = std::max(p.jaw, m.jaw);
            for (int s = 0; s < 2; s++) {
                lean(p.ears[s], m.ears[s], d.ears[s], 1);
                p.blink[s] = std::max(p.blink[s], m.blink[s]);
            }
            for (int i = 0; i < tailJoints; i++)
                lean(p.tail[i], m.tail[i], d.tail[i], 1);
            if (model->edits) model->edits->apply(p, SCMeow, meow, false);
        }
        if (std::abs(gazing) > .01) { // up at something with wings, or down at a display below
            p.face.x -= 17 * gazing;
            p.head.z += .035 * gazing;
            p.gaze.y = mix(p.gaze.y, std::copysign(.9, gazing), std::abs(gazing));
            p.gaze.z = std::max(p.gaze.z, .8 * gazing);
        }
        for (double &b : p.blink) // half asleep on his feet
            b = std::max(b, .44 * droop);
        if (idleBeat.phase>=0)
            idle_act::play(p,*model,idleBeat.phase,idleBeat.side);
        unsigned freePads = 0;
        Expression thought;
        if (greeting.active < 0) {
            const auto result = tricks::perform(p, *model, -greeting.active, greeting.phase, greeting.side, at);
            thought = result.face;
            freePads = result.lifted;
        } else {
            if (greeting.active) {
                flourish(p, *model, greeting.active, greeting.phase, greeting.side);
                freePads = flourishLifted(greeting.active, greeting.phase, greeting.side);
            }
            thought = Expression::take(p, dog(), clip, at, greeting.active, greeting.phase,
                                       greeting.side, stroke.active, after);
        }
        trailActing.animate(p,thought,*model,dt,effort,body.turning,gait!=Still,
            mode==Mode::Stand && !strike.on && !holding && !grasp && !greeting.active &&
            !stroke.active && !balloon.busy() && meow<0 && !posing && !posture.active() &&
            idleBeat.phase<0 && (!model->edits || model->edits->frames[clip].empty()));
        // The cached sleep and music loops are sampled out of order. Their
        // expression must be a function of phase alone, including act(0).
        if (clip == SCGroove || clip == SCSleep)
            expression = thought;
        else
            expression.follow(thought, closing(dt, .034));
        expression.perform(p, *model);
        easing.apply(p, dt);
        weight.apply(p, body.yaw);
        earFollow.apply(p, *model, dt, body.turning, p.gaze.x,
                        sleeping(mode) || clip == SCGroove || mode == Mode::Lie || mode == Mode::Fall);
        p.offset.z += hop / 34.94;

        auto s = stance();
        s.grounded = hop < 1.4 && release < .65 && (mode == Mode::Stand || mode == Mode::Sit || mode == Mode::Watch ||
                                   mode == Mode::Load || mode == Mode::Held);
        s.lifted = mode == Mode::Stand ? striking() | (grasp > .02 ? 3u : 0u) : 0u;
        if (mode == Mode::Stand && drag.airborne() && naturalGrip()) s.lifted |= 15u;
        if (idleBeat.phase>=0)
            s.lifted |= idle_act::lifted(*model,idleBeat.phase,idleBeat.side);
        s.lifted |= freePads;
        if (mode == Mode::Purr && !dog() && !wild())
            s.lifted |= purrLifted(phase, cheek, petting);
        feet.place(p, dt, s);
        Vec along{};
        if (mode == Mode::Stand && grasp > .02) {
            const V3 spot = (p.legs[0].paw + p.legs[1].paw) * .5;
            const double hanging = naturalGrip() ? drag.suspended() : 0.;
            along = reachFor(p, 3, {spot.x, spot.y, 0}, aim, grasp * (1. - hanging));
        } else if (strike.on) {
            const Pose hit = model->at(strike.side, .4);
            const unsigned mask = striking();
            V3 spot = hit.legs[mask == 2 ? 1 : 0].paw;
            if (mask == 3)
                spot.x = 0;
            const double amount = ramp(.12, .4, strike.t) * (1 - ramp(.56, .86, strike.t));
            along = reachFor(p, mask, spot, strike.landed ? strike.at : aim, amount);
        }
        leaning = leaning + (along - leaning) * closing(dt, .02);
        if (length(leaning) > .01 * unit)
            p.shiftChest(Facing(body.yaw, spanFor(size)).rig(leaning));
        if (easing.busy() && mode != Mode::Fall)
            Feet::keepAbove(p);
        if (balloon.playing())
            balloon.pose(p, model->standing, model->speciesVersion && model->tailLength >= 10,
                         model->species == SCSpeciesWolf, model->species == SCSpeciesDog && !std::strcmp(model->name,"Brie"));
        drawn = p;
        solve(model->rig, drawn, bones);
        expression.finish(model->rig, drawn, bones);
        frameGrip();
    }
    /// Both paws where the keys have them.
    Pose typing() const {
        const Pose down = model->at(SCType, 0), left = model->at(SCType, .25), right = model->at(SCType, .75);
        Pose p = down;
        double *v = p.values();
        const double *d = down.values(), *l = left.values(), *r = right.values();
        for (int k = 0; k < Pose::channels; k++)
            v[k] = d[k] + (l[k] - d[k]) * lift[0] + (r[k] - d[k]) * lift[1];
        const double blink = std::fmod(now, 3.7);
        for (double &b : p.blink)
            b = std::max(b, blink < .16 ? std::sin(pi * blink / .16) : 0.);
        return p;
    }
    bool naturalGrip() const {
        return carrying == SCHoldNote && (!model->edits || model->edits->frames[SCGrip].empty());
    }
    /// Take hold of something from our own window, with his weight over it.
    void holdOver(Pose &p) {
        const Pose m = model->at(carrying == SCHoldNote ? SCGrip : SCCarry, foot);
        p.shiftHip((m.hip - p.hip) * (.85 * grasp));
        p.shiftChest((m.chest - p.chest) * (.9 * grasp));
        lean(p.head, m.head, p.head, .9 * grasp);
        lean(p.face, m.face, p.face, .9 * grasp);
        lean(p.gaze, m.gaze, p.gaze, .9 * grasp);
        lean(p.back, m.back, p.back, .9 * grasp);
        for (int s = 0; s < 2; s++)
            lean(p.ears[s], m.ears[s], p.ears[s], grasp);
        for (int i = 0; i < tailJoints; i++)
            lean(p.tail[i], m.tail[i], p.tail[i], .9 * grasp);
        for (int i = 0; i < 2; i++) {
            auto &leg = p.legs[i];
            const auto &to = m.legs[i];
            leg.paw = leg.paw + (to.paw - leg.paw) * grasp;
            leg.toe = leg.toe + (to.toe - leg.toe) * grasp;
            leg.bend = leg.bend + (to.bend - leg.bend) * grasp;
            leg.root = leg.root + ((to.root - m.chest) - (leg.root - p.chest)) * grasp;
        }
    }

    // ---- Presentation ------------------------------------------------------
    /// How far he reaches from his root on screen: left, top, right, bottom.
    std::array<double, 4> extent() const {
        const double span = spanFor(size);
        std::array<double, 4> e{.6 * span, 1.9 * span, .6 * span, .3 * span};
        if (!model)
            return e;
        const Facing f(body.yaw, span);
        e = {0, 0, 0, 0};
        const auto add = [&](int bone, double radius, double along = 0) {
            if (bone < 0)
                return;
            const auto &b = bones[bone];
            const V3 at = b.at + b.axes.y * (along * b.stretch.y);
            const auto v = f.floor(at);
            const double x = v.x, y = v.z * depth - at.z * upright * span, r = radius * span;
            e[0] = std::max(e[0], r - x), e[2] = std::max(e[2], r + x);
            e[1] = std::max(e[1], r - y), e[3] = std::max(e[3], r + y);
        };
        const auto &rig = model->rig;
        add(rig.head, .62);
        if (waiting > .02 && rig.head >= 0) {
            const V3 head = bones[rig.head].at;
            const double up = head.z * upright * span - depth * f.floor(head).z;
            e[1] = std::max(e[1], std::min(up + .319 * sc_tile_for_size(size), .705 * sc_tile_for_size(size)));
        }
        add(rig.pelvis, .42);
        add(rig.chest, .42);
        for (int s = 0; s < 2; s++) {
            add(rig.ear[s], .10, .62);
            add(rig.hand[s], .20, .12);
            add(rig.foot[s], .20, .12);
        }
        for (int i = 3; i < model->tailLength; i += 2)
            add(rig.tail[i], .10, .15);
        return e;
    }
    SCDisplay screen{};
    SCPoint keepIn(SCPoint p, const std::array<double, 4> &m) const {
        const double right = screen.left + screen.width, bottom = screen.top + screen.height;
        const auto fit = [](double v, double lo, double hi) {
            return lo > hi ? (lo + hi) / 2 : std::clamp(v, lo, hi);
        };
        return {fit(p.x, screen.left + m[0], right - m[2]), fit(p.y, screen.top + m[1], bottom - m[3])};
    }
    SCOutput output(const SCOptions &opt, double dt) {
        SCPoint anchor = screenOf(body.root);
        const bool arriving = now - appeared < .01;
        const auto want = roaming ? std::array<double, 4>{-9 * size, -9 * size, -9 * size, -9 * size} : extent();
        for (int i = 0; i < 4; i++)
            margin[i] += (want[i] - margin[i]) * (arriving || roaming ? 1. : closing(dt, .09));
        // Slide the hanging body under the cursor by its rendered hand
        // positions. Do not feed this camera adjustment back into pursuit.
        SCPoint adjustment{};
        if (model && drag.hang > 0 && mode == Mode::Stand && naturalGrip() && grasp > .01) {
            const auto &rig = model->rig;
            const auto wrist = (bones[rig.hand[0]].at + bones[rig.hand[1]].at) * .5;
            const double span = spanFor(size);
            const auto projected = screenOf(Facing(body.yaw,span).floor(wrist));
            const auto goal = screenOf(aim-body.root);
            const double w = ramp(0.,.65,drag.hang);
            adjustment = {w*(goal.x-projected.x-gripFrame.x), w*(goal.y-projected.y+upright*span*wrist.z-gripFrame.y)};
        }
        // A roll or a click can interrupt the hang before its natural
        // release. Ease the remaining offset rather than dropping it.
        const double residual = distance(adjustment,gripCamera);
        const double cap = 940. * unit * std::min(dt,.05);
        if (residual > cap && residual > .001) {
            const auto k = cap / residual;
            adjustment = {gripCamera.x+(adjustment.x-gripCamera.x)*k,
                          gripCamera.y+(adjustment.y-gripCamera.y)*k};
        }
        gripCamera = adjustment;
        adjustment.x += gripFrame.x;
        adjustment.y += gripFrame.y;
        anchor.x += adjustment.x;
        anchor.y += adjustment.y;
        const auto free = anchor;
        anchor = keepIn(anchor, margin);
        const bool nudged = distance(anchor, free) > 1.5 * scale;
        shownAt = anchor;

        const auto ahead = facing(body.yaw);
        SCPoint contact = screenOf(ahead * body.reach(size));
        contact = {contact.x + anchor.x - adjustment.x, contact.y + anchor.y - handLift - adjustment.y};
        const double miss = distance(contact, pointer) / scale;
        const double enough = nudged ? 12. * unit / scale
                              : mode == Mode::Fall || mode == Mode::Purr || mode == Mode::Held ? 16.
                                                                         : 70.;
        const bool lost = pointerMode != 0 && errand.kind == SCErrandNone && miss > enough && !(holding && grasp > .5);
        marker += ((lost ? 1. : 0.) - marker) * closing(dt, lost ? .1 : .06);
        if (marker < .02 && !lost)
            marker = 0;

        const auto [clip, at] = showing();
        SCOutput out{};
        out.anchor = anchor;
        out.tile = sc_tile_for_size(size);
        out.velocity = std::hypot(body.velocity.x, body.velocity.z * depth);
        out.phase = at;
        out.mix = 1;
        out.opacity = pointerMode ? 1. : ramp(0., .139, now - appeared);
        out.clip = clip;
        // The nearest drawing, for an adapter that plays sprites.
        const int skip = 32 / sc_clip(clip).headings;
        const int facing32 = (int(std::lround(wrap(body.yaw) / tau * -32.)) % 32 + 32) % 32;
        out.heading = ((facing32 + skip / 2) / skip * skip) % 32;
        out.frame = sc_frame(clip, at);
        out.sprite = sc_sprite(clip, out.heading, out.frame);
        out.previous = -1;
        out.cue = cue;
        out.hotspot = arrow;
        out.paws = contact;
        out.marker = (balloon.playing() || writing.away || writing.returning) && pointerMode ? 1. : marker;
        std::copy(rings.begin(), rings.end(), out.rings);
        out.stretch = 1;
        out.lift = hop * unit;
        out.holding = holding || grasp > 0 ? carrying : SCHoldNothing; // until his paws let go
        out.grasp = grasp;
        if (volumeCall.showing && (!dog() || dogBubbles)) {
            out.speech = volumeCall.size;
        } else if (!volumeVoice && meow >= 0 && !wild()) {
            if (!dog())
                out.speech = ramp(.06, .15, meow) * (1 - ramp(.80, .93, meow));
            else if (dogBubbles) {
                // The two yaps are separate, with a quick breath in between.
                out.speech = ramp(.09, .175, meow) * (1 - ramp(.69, .81, meow)) *
                             (1 - .31 * ramp(.25, .38, meow) * (1 - ramp(.40, .50, meow)));
            }
        }
        out.crown = {anchor.x + ahead.x * .17 * size, anchor.y - (.80 - .06 * ahead.z) * size};
        if (model && model->rig.head >= 0) {
            const V3 head = bones[model->rig.head].at;
            const auto v = Facing(body.yaw, spanFor(size)).floor(head);
            out.crown = {anchor.x + v.x, anchor.y + v.z * depth - (head.z + .86) * upright * spanFor(size)};
        }
        // Nothing about him may still be settling, or it would settle again in every round.
        const bool asleep = mode == Mode::Sleep && snoozing > .995, listening = mode == Mode::Groove && singing > .995;
        const bool deep = (asleep || listening) && model && !stirring() && weight.restlessness() < .05 &&
                          std::abs(hop) < .01 && length(leaning) < .01 * unit && (droop < .001 || droop > .999);
        breath = deep ? sc_clip(clip).seconds / opt.speed : 0.;
        out.breath = breath;
        out.snore = deep ? 2 * snoreSeconds : 0.;
        out.beat = asleep ? .1 : 1. / 24.;
        // A settled breath can already be played by the window server.
        // While the adapter fills its cache, avoid evaluating several future
        // poses per frame. Keep the extra cadence for the first few breaths.
        if (deep && asleep)
            out.nextTick = (now - dozedAt < 20 ? 1. / 15. : out.beat) / std::clamp(opt.speed, .75, 1.6);
        else
            out.nextTick = rhythm(opt);
        out.boxed = within;
        return out;
    }
    SCPoint shownAt{};
    /// How far the part of him that moves most will have gone from one pose to the next,
    /// in points for a cat of the standard size.
    static double change(const Pose &a, const Pose &b) {
        const auto far = [](V3 p, V3 q) { return length(p - q); };
        double most = std::max({far(a.hip + a.offset, b.hip + b.offset), far(a.chest + a.offset, b.chest + b.offset),
                                far(a.head + a.offset, b.head + b.offset), far(a.tail[tailJoints - 1], b.tail[tailJoints - 1]),
                                far(a.face, b.face) * .010, far(a.gaze, b.gaze) * .018});
        for (int s = 0; s < 2; s++)
            most = std::max({most, far(a.ears[s], b.ears[s]) * .010, std::abs(a.blink[s] - b.blink[s]) * .2});
        for (int i = 0; i < 4; i++)
            most = std::max(most, far(a.legs[i].paw, b.legs[i].paw));
        return most * 34.94;
    }
    /// How long this picture can stand before anything in it would have moved by half a
    /// pixel. Breathing needs a few pictures a second, and a blink needs them all.
    double standstill(const SCOptions &opt) const {
        if (!model)
            return 1. / 30.;
        const auto [clip, at] = showing();
        const double seconds = sc_clip(clip).seconds / (opt.speed * attention.rate);
        const Pose here = attention.pose(*model, clip, at);
        const double enough = mode != Mode::Sleep ? .3 : quiet < 30. ? .5 : .8; // points
        double wait = 1. / 30.;
        for (double ahead : {1. / 20., 1. / 15., 1. / 12., 1. / 8., 1. / 6.}) {
            if (change(here, attention.pose(*model, clip, at + ahead / seconds)) > enough)
                break;
            wait = ahead;
        }
        return wait;
    }
    /// Something about him is still on the move, whatever he is doing.
    bool stirring() const {
        return idleBeat.phase>=0 || volumeCall.showing || greeting.active || balloon.busy() || writing.walking() || writing.returning || easing.busy() || posture.active() ||
               std::any_of(rings.begin(), rings.end(), [](const auto &r) { return r.age >= 0; }) ||
               feet.stepping() || body.orbit.active || holding || grasp > 0 || meow >= 0 || buttons || held > 0 ||
               body.dash.active || now - movedAt < .25 || weight.restlessness() > 1.5 || effort > 1. ||
               swell != 0 || slidePace != 0 || touch.live ||
               (marker > 0 && marker < .98) || waiting > 0 || desk > 0 || now - appeared < .2;
    }
    /// Refresh as slowly as the eye allows once nothing is moving.
    double rhythm(const SCOptions &opt) const {
        constexpr double live = 1. / 60.;
        if ((mode == Mode::Aside && back == Mode::Sleep) || (mode == Mode::Boxed && boxedFor > 13.))
            return 2 * live; // nothing in his sleep is that quick
        const bool restful = mode == Mode::Sit || mode == Mode::Watch || mode == Mode::Sleep || mode == Mode::Load ||
                             (mode == Mode::Stand && gait == Still && !strike.on);
        if (mode == Mode::Watch && stirring())
            return 2 * live; // it is the game that needs the Mac now
        if (!restful || stirring())
            return live;
        const double due = mode == Mode::Stand ? opt.idleDelay - quiet
                           : mode == Mode::Sit && !watching() ? lieAfter(opt) - quiet
                                                              : 1.;
        // His little z's drift, and nobody watches those for long.
        const double drift = snoozing <= 0 ? 1. : quiet < 30. ? 1. / 12. : 1. / 8.;
        const double calm = std::min(standstill(opt), drift);
        return std::clamp(due > 0 ? due : live, live, std::max(live, calm)) + .0004;
    }

    void place(const SCInput &in) {
        trickDue = now + 20 + 40 * roll(whims);
        pounceDue = now + 20 + 30 * roll(whims);
        pointer = home = in.pointer;
        hand = aim = floorOf(pointer);
        body.extra = pointerMode == 0 ? .20 : 0.;
        body.place(hand, size, southWest);
        appeared = now;
        movedAt = -10;
        easing.begin(.20);
        weight.reset();
        trailActing={};
        feet.reset();
        leaning = {};
        for (auto &r : rings)
            r.age = -1;
        placed = true;
    }
    void resize(double wanted) {
        if (wanted == size)
            return;
        if (placed && size > 0) { // keep the paws where they are
            const Vec was = body.root;
            body.root = hand + (body.root - hand) * (wanted / size);
            feet.scale(was, body.root, wanted / size);
        }
        size = wanted;
        unit = size / standardSize;
    }
    // Only the desktop reports a world on every tick. The inspector, portrait
    // and playroom do not watch other applications. A paw strike from the
    // closing click gets to finish before the surprise begins.
    void closeReaction(double dt, const SCOptions &opt) {
        const bool here = model && world.tricks && !posing && !roaming && errand.kind == SCErrandNone &&
                          lure.kind == SCLureNone;
        const bool desktop = std::exchange(desktopTick, false);
        const bool closed = windows.poll(now, here && desktop, world.tired);
        const bool asked = std::exchange(rehearsePop, false);
        if (!here || dt > 2.5) {
            balloon = {};
            return;
        }
        const bool hands = buttons || strike.on || queued || afterDash || holding || grasp > .01 ||
                           touch.live || twisting || sliding || pulling;
        if (balloon.playing()) {
            balloon.advance(dt, opt.speed, hands || mode != Mode::Stand || meow >= 0);
            if (mode == Mode::Stand)
                still();
            return;
        }
        if (asked) {
            // He was told to, so it comes before whatever he does of his own accord. Only from a
            // fall he can't be called away, the same as for everything else he is asked for.
            wheelUntil = demoUntil = loadUntil = -10;
            if (mode != Mode::Stand && mode != Mode::Wake && !asleepOrSettling(mode))
                rouse(true);
        }
        if (asked || (closed && closeChance.offer(now)))
            balloon.ask(now);
        if (balloon.waitUntil < 0)
            return;
        if (now > balloon.waitUntil || (mode != Mode::Stand && mode != Mode::Wake && !asleepOrSettling(mode))) {
            balloon = {};
            return;
        }
        if (hands || body.dash.active || meow >= 0)
            return;
        still();
        if (mode == Mode::Stand)
            balloon.start();
        else
            rouse(true);
    }
    SCOutput step(SCOptions options, SCInput in, bool drawing = false) {
        const auto opt = sc_sanitize(options);
        scale = sane(in.scale, .5, 24., 1.); // large on a page, and on a fine display at that
        now = std::isfinite(in.now) ? std::max(0., std::max(in.now, last)) : std::max(0., last);
        if (!std::isfinite(in.pointer.x) || !std::isfinite(in.pointer.y))
            in.pointer = pointer;
        screen = in.screen;
        if (!(screen.width > 0 && screen.height > 0) || !std::isfinite(screen.left + screen.width) ||
            !std::isfinite(screen.top + screen.height))
            screen = {-100000, -100000, 200000, 200000};
        double dt = last < 0 ? 0. : now - last;
        last = now;
        cue = -1;
        acting = -1;
        traveller.known = false;
        living.active = false;
        actingMeme = 0;
        breathe(std::clamp(dt, 0., .05));
        resize(opt.size * scale * std::exp(swell));
        arrow = in.pointer;
        if (edgeVisit.away && (in.held || in.pressed || in.scroll || touch.live || writing.away ||
                               rehearsePop || request >= 0 || lure.kind != SCLureNone))
            sc_edge_return(this);
        if (errand.kind != SCErrandNone) { // the mouse is none of his business
            const SCInput was = in;
            in = {};
            in.now = was.now;
            in.pointer = errand.at;
        }
        if (!placed) {
            auto first = in;
            if (entering)
                first.pointer = entry;
            place(first);
        }
        setOff(in.pointer);
        if ((edgeVisit.pose || edgeVisit.sprint) && edgeVisit.away && model) {
            // The root and the easing history both follow the reveal. A
            // click anywhere in it can start moving from this exact pose.
            const auto &e = edgeVisit;
            const Vec root = floorOf(e.anchor);
            body.place(root + facing(e.yaw) * body.reach(size), size, e.yaw);
            body.root = root;
            mode = Mode::Stand;
            gait = Still;
            idling = e.idle;
            if (e.sprint) {
                drawn = e.finish ? sprintFinish(*model, e.finish, e.endingPhase, e.phase)
                                 : sprintPose(*model, e.phase, e.speed);
                cameraReturn = sprintAngle(e.speed, e.finish, e.endingPhase) - elevation;
            } else {
                drawn = model->at(SCIdle, idling);
                flourish(drawn, *model, e.pose, e.phase, e.side);
            }
            expression = e.sprint ? Expression::sprint(drawn, dog(), e.finish, e.endingPhase)
                                  : Expression::take(drawn, dog(), SCIdle, idling, e.pose, e.phase, e.side);
            expression.perform(drawn, *model);
            solve(model->rig, drawn, bones);
            expression.finish(model->rig, drawn, bones);
            feet.reset();
            weight.reset();
            easing.reset();
            easing.apply(drawn, 1. / 60);
            posture = {};
            attention = {};
            hop = startle = 0;
            roaming = true;
            quiet = 0;
            SCOutput out = output(opt, dt);
            out.nextTick = 1. / 60;
            out.marker = pointerMode ? 1. : 0.;
            return out;
        }
        if (cameraReturn > 0) {
            cameraReturn *= std::exp(-std::min(dt, .06)/.085);
            if (cameraReturn < .001)
                cameraReturn = 0;
        }
        // His pictures may have been played without him for a while. He wakes from the
        // breath he was seen to take, so he takes that one first.
        if (breath > 0 && dt > .05) {
            const double slept = dt - 1. / 120.;
            advance(slept, opt, showing().first);
            snooze += slept / snoreSeconds;
            quiet += slept;
            grooved += mode == Mode::Groove ? slept : 0;
            act(0);
            dt -= slept;
        }
        // Clocks may catch up after a slow refresh. Movement never lurches.
        const double clock = std::min(dt, .30), motion = std::min(dt, .05);
        makeRoom(in);
        sense(in, opt, drawing);
        decide(clock, opt);
        move(motion, opt);
        walk(motion, clock, opt);
        posture.advance(motion, opt.speed, gait != Still);
        swat(clock, opt);
        settle(clock, opt);
        stepOut();
        closeReaction(dt, opt);
        if (greeting.active || greeting.request)
            greet(motion, opt, in);
        const bool touched = in.pressed || in.held || in.scroll || touch.live;
        if (idleBeat.phase>=0) {
            if (!model || !world.tricks || !scheduled() || touched || strike.on || holding ||
                mode!=Mode::Stand || gait!=Still || meow>=0 || loadingNow() || greeting.active ||
                balloon.busy() || writing.away || distance(in.pointer,idleBeat.from)>3.5*scale) {
                idleBeat={};
                if (mode==Mode::Stand) easing.begin(.14);
            } else {
                idleBeat.phase+=motion*opt.speed/idle_act::duration(*model);
                if (idleBeat.phase>=1.) idleBeat={};
            }
        }
        const bool runningWait = liveWait == SCWaitLongDog && !touched &&
            !balloon.playing() && !greeting.active && !stroke.active && !strike.on &&
            (mode == Mode::Stand || mode == Mode::Load || mode == Mode::Sit);
        if (runningWait || longDog.active()) {
            const double contact = strike.on ? strike.t / .4 : -1.;
            const double windup = strike.on ? .4 * sc_clip(strike.side).seconds : 0.;
            longDog.step(motion, opt.speed, runningWait, touched, contact, windup);
        }
        act(motion);
        if (errand.kind == SCErrandNone && !body.dash.active)
            roaming = false;
        auto result = output(opt, dt);
        if (longDog.active()) result.nextTick = std::min(result.nextTick,1./60);
        return result;
    }

    SCOutput perform(SCOptions options, int clip, double at, SCPoint anchor, double yaw, double when,
                     int meme = 0, double progress = 0, double side = 1, const SCRoamFrame *route = nullptr,
                     const SCLivingActor *visitor = nullptr) {
        desktopTick = rehearsePop = false;
        windows.forget();
        balloon = {};
        scale = 1;
        now = std::isfinite(when) ? std::max(when, last) : std::max(0., last);
        const double dt = last < 0 ? 0. : std::min(now - last, .1);
        last = now;
        placed = false;
        breath = 0;
        size = sane(options.size, 8., 2000., standardSize); // the settings show him large
        unit = size / standardSize;
        cue = -1;
        if (!route) traveller.known = false;
        if ((visitor != nullptr) != living.active) easing.begin(.165);
        if (!visitor) living.active = false;
        if (!visitor && (clip != acting || meme != actingMeme)) {
            const double over = route ? RoamMotion::bridge(acting,clip) : .18;
            if (over>0) easing.begin(over);
        }
        acting = clip;
        actingMeme = meme;
        actingMemeAt = meme ? progress : 0.;
        longDog = {};
        actingAt = at;
        body.face(yaw);
        body.root = floorOf(anchor);
        body.velocity = {};
        hop = 0;
        for (auto &r : rings)
            r.age = -1;
        waiting = clip == SCLoading ? 1. : 0.;
        waitTurn += dt;
        snooze += dt / snoreSeconds;
        snoozing += ((clip == SCSleep ? 1. : 0.) - snoozing) * closing(dt, .06);
        shownAt = anchor;
        if (visitor && model) {
            if (!living.same(*visitor,dt)) {
                living.sample(drawn,expression,easing,*model,*visitor,dt);
                solve(model->rig,drawn,bones);
                expression.finish(model->rig,drawn,bones);
            }
        } else if (model && (!route || !traveller.holding(*route))) {
            Pose p = route ? traveller.sample(*model,*route,dt,easing) : model->at(clip, at);
            if (route) traveller.act(p,*model,*route);
            if (meme) roamAct(p, *model, meme, progress, side);
            expression = meme ? roamingFace(p, *model, meme, progress, at)
                              : Expression::take(p, dog(), clip, at);
            expression.perform(p, *model);
            easing.apply(p, route ? traveller.dt : dt);
            if (route) traveller.finish(p,*model,*route,easing.busy());
            drawn = p;
            solve(model->rig, drawn, bones);
            expression.finish(model->rig, drawn, bones);
        }
        SCOutput out{};
        out.anchor = anchor;
        out.tile = sc_tile_for_size(size);
        out.phase = at;
        out.mix = out.opacity = out.stretch = 1;
        out.clip = clip;
        out.frame = sc_frame(clip, at);
        out.previous = out.cue = -1;
        out.nextTick = 1. / 60;
        for (auto &r : out.rings)
            r.age = -1;
        return out;
    }
    void travel(SCPoint by) {
        const Vec floor = floorOf(by);
        for (SCPoint *p : {&pointer, &home, &heldAt, &purrAt, &shownAt, &creepFrom, &lure.at, &lureWas, &errand.at,
                           &errand.look, &errand.eye, &sent.at, &eyeWas, &entry, &glass})
            *p = {p->x + by.x, p->y + by.y};
        for (auto &r : rings)
            r.at = {r.at.x + by.x, r.at.y + by.y};
        for (Vec *v : {&body.root, &hand, &aim, &strike.at, &leapFrom, &leapAt, &bait})
            *v = *v + floor;
        feet.carry(floor);
        track.shift(by);
        const SCPoint logical{by.x / scale, by.y / scale};
        strokes.shift(logical);
        shake.middle = {shake.middle.x + logical.x, shake.middle.y + logical.y};
    }

    // ---- For drawing him live ----------------------------------------------
    void portrait(SCPortrait &out) const {
        std::memset(&out, 0, sizeof out);
        if (!model)
            return;
        out.anchor = shownAt;
        out.lift = hop * unit;
        auto action = showing();
        if (!living.active && edgeVisit.sprint)
            action = {edgeVisit.finish ? SCIdle : SCRun, edgeVisit.phase};
        if (balloon.playing())
            portraitOfPop(out);
        else if (longDog.active() && !edgeVisit.sprint) {
            Pose running = drawn;
            longDog.pose(running, *model);
            Bones around{};
            solve(model->rig, running, around);
            longDog.fitBack(model->rig, around);
            expression.finish(model->rig, running, around);
            paint(*model, running, around, longDog.view(body.yaw), size*longDog.scale(), out, action);
            out.face = expression.material(running);
            out.elevation += longDog.pitch();
            const auto center = around[model->rig.head].at;
            const auto p = Facing(out.yaw, out.span).floor(center);
            out.head = {p.x, p.z*std::sin(out.elevation)-center.z*out.span*std::cos(out.elevation)};
        }
        else {
            paint(*model, drawn, bones, body.yaw, size, out, action);
            out.face = expression.material(drawn);
            if (living.active) {
                livingMarks(out);
            } else if (edgeVisit.sprint) {
                sprintDetails(*model, bones, edgeVisit.speed, edgeVisit.finish, edgeVisit.endingPhase, out);
            } else {
                out.elevation += cameraReturn;
                marks(out);
            }
        }
    }
    /// Asleep, a while from now. His pose is only a matter of time then.
    bool foresee(double ahead, SCPortrait &out) const {
        if (!model || !(breath > 0) || !std::isfinite(ahead))
            return false;
        const double at = phase + ahead / breath;
        const int clip = showing().first;
        Pose p = model->at(clip, at - std::floor(at));
        for (double &b : p.blink)
            b = std::max(b, .44 * droop);
        const auto here = Expression::take(p, dog(), clip, at - std::floor(at));
        here.perform(p, *model);
        Bones there{};
        solve(model->rig, p, there);
        here.finish(model->rig,p,there);
        std::memset(&out, 0, sizeof out);
        paint(*model, p, there, body.yaw, size, out, {clip, at-std::floor(at)});
        out.face = here.material(p);
        out.anchor = shownAt;
        dream(out, there, snooze + ahead / snoreSeconds);
        return true;
    }
    void dream(SCPortrait &out, const Bones &there, double turns) const;
    static void paint(const SCModel &model, const Pose &pose, const Bones &bones, double yaw, double size,
                      SCPortrait &out, std::pair<int, double> action);
    static double sprintAngle(double speed, int finish, double t) {
        const double moving = sprintElevation(speed);
        if (!finish)
            return moving;
        const double landing = mix(moving, .65, ramp(.0, .24, t));
        return mix(landing, elevation, ramp(.57, 1., t));
    }
    static void sprintDetails(const SCModel &model, const Bones &bones, double speed, int finish, double at,
                              SCPortrait &out);
    void marks(SCPortrait &out) const;
    void portraitOfPop(SCPortrait &out) const;
    void livingMarks(SCPortrait &out) const;
};

namespace {
/// Projects a point of the model to the screen, relative to where he stands.
SCPoint seen(V3 at, double yaw, double span) {
    const auto v = Facing(yaw, span).floor(at);
    return {v.x, v.z * depth - at.z * upright * span};
}
void add(SCPortrait &out, int kind, SCPoint at, double size, double alpha, double angle = 0, bool behind = false,
         double squash = 1) {
    if (out.markCount >= SCMarkLimit || !(alpha > .01) || !(size > .5))
        return;
    out.marks[out.markCount++] = {at, size, squash, angle, std::min(1., alpha), kind, behind};
}
// Ink follows the solved hands and face, including during a transition.
// The same glyphs are already in the native renderers on both platforms.
void roamingMarks(SCPortrait &out, const SCModel &model, const Bones &bones,
                  int act, double t, double side) {
    if (!(t > 0 && t < 1) || !std::isfinite(side)) return;
    const double u = out.span, s = side < 0 ? -1. : 1.;
    const auto &rig = model.rig;
    const auto point = [&](int i) { return seen(bones[i].at, out.yaw, u); };
    const auto hand = [&](int i) { return point(rig.hand[i]); };
    const SCPoint head = point(rig.head);
    const auto shift = [&](SCPoint p, double x, double y) {
        return SCPoint{p.x + u*x, p.y + u*y};
    };
    const auto pop = [&](SCPoint p, int glyph, double at, double duration, double dx, double dy,
                         double size, double spin = 0.) {
        const double q = (t-at) / duration;
        if (!(q > 0 && q < 1)) return;
        const double rise = q*(2-q), show = ramp(0.,.18,q) * (1.-ramp(.58,1.,q));
        const auto spot = shift(p, dx*rise, dy*rise - .064*std::sin(pi*q));
        add(out,glyph,spot,u*size*(.63+.37*show),show,spin*(q-.26));
    };
    const auto question = [&](double at) {
        pop(shift(head,-s*.73,-.07),SCMarkQuestion,at,.237,-s*.18,-.48,.45,-s*.39);
    };
    const auto landing = [&](double at) {
        for (int i = 0; i < 2; ++i) {
            const double sign = i ? -1. : 1.;
            pop(hand(i),SCMarkPuff,at,.134,sign*.53,-.035,.217);
            pop(hand(i),SCMarkPuff,at+.024,.15,sign*.72,-.11,.139);
        }
    };
    switch (act) {
    case 1: // Crab Jump
        pop(shift(head,.71*s,-.12),SCMarkBolt,.119,.18,s*.21,-.49,.48,.62*s);
        landing(.474);
        break;
    case 2: // Follow each paw down to the last two-paw press.
        for (int i = 0; i <= 6; ++i) {
            const int strike = (i%2) ^ int(s < 0);
            pop(hand(strike),SCMarkStar,i == 6 ? .778 : .189+.09*i,.126,
                strike ? -.44 : .44,-.132,i==6 ? .31 : .207,strike ? -.8 : .8);
        }
        pop(shift(head,-s*.65,0.),SCMarkHeart,.795,.19,-s*.255,-.51,.318);
        break;
    case 3: { // The wheel catches briefly, then reboots.
        const double show = ramp(.134,.213,t)*(1-ramp(.564,.627,t));
        const double spin = 21.2*std::min(.386,t) + 34.5*std::max(.0,t-.453);
        add(out,SCMarkWheel,shift(head,1.106*s,-.236),u*.538,show,spin);
        pop(shift(head,.94*s,-.236),SCMarkBolt,.603,.191,.17*s,-.295,.44,.29*s);
        break;
    }
    case 4:
        for (int i = 0; i < 3; ++i) {
            const double q = i*.5;
            pop({s*u*(1.15-2.30*q), -.51*u},SCMarkStreak,.185+.144*i,.207,
                .232*s*(1.-2*q),.22,.45,1.15*s);
        }
        break;
    case 5:
        question(.107);
        pop(shift(head,.713*s,0.),SCMarkHeart,.602,.293,.22*s,-.51,.363,.5*s);
        break;
    case 6:
        for (int i = 0; i < 4; ++i) {
            const double sign = i%2 ? -s : s;
            pop(shift(head,.62*sign,.25),SCMarkNote,.18+.15*i,.258,.405*sign,-.65,.366,.64*sign);
        }
        landing(.858);
        break;
    case 7:
        pop(shift(head,-s*.74,-.13),SCMarkBolt,.492,.167,-s*.187,-.327,.376,-.6*s);
        question(.712);
        break;
    case 8: { // A glint comes over the shoulder. Snap at empty air.
        const double q = (t-.118)/.288;
        if (q > 0 && q < 1)
            add(out,SCMarkStar,shift(head,s*(q*1.89-.96),-.43-.557*std::sin(q*pi)),
                .287*u,std::sin(q*pi),q*3.5*s,true);
        pop(point(rig.jaw),SCMarkPuff,.453,.091,.436*s,-.115,.189);
        question(.665);
        break;
    }
    case 9:
        for (int i = 0; i < 3; ++i) {
            const auto q = ramp(.442+i*.061,.671+i*.061,t);
            add(out,SCMarkRipple,shift(head,s*(.654+.51*q),-.396),u*(.275+.362*q),
                std::sin(pi*q),s < 0 ? pi : 0.);
        }
        pop(shift(head,.72*s,-.275),SCMarkStar,.66,.223,.268*s,-.423,.292,s*1.82);
        break;
    case 10:
        pop(shift(head,.971*s,-.033),SCMarkBolt,.562,.21,.208*s,-.455,.496,s*.51);
        break;
    case 11:
        for (int n = 0; n < 5; ++n) {
            const double sign = n%2 ? -s : s;
            pop({s*.66*u,-.03*u},SCMarkNote,.23+.10*n,.176,.534*s,-.324-.125*sign,.275,.67*sign);
        }
        landing(.76);
        break;
    case 12:
        for (double sign : {-1.,1.})
            pop({sign*.54*u,-.23*u},SCMarkStreak,.30,.181,.14*sign,-.63,.42,.25*sign);
        landing(.525);
        break;
    case 13:
        for (double sign : {-1.,1.})
            pop(shift(head,sign*.565,0),SCMarkStar,.648,.226,.477*sign,-.431,.37,sign*1.73);
        break;
    case 14:
        for (double beat : {.311,.512,.748}) for (double sign : {-1.,1.})
            pop(hand(sign > 0 ? 0 : 1),SCMarkRipple,beat,.145,sign*.471,-.032,.345,sign*.53);
        break;
    case 15: { // A shiny prize travels with the two moving hands.
        const auto l = hand(0), r = hand(1);
        const double caught = ramp(.15,.337,t);
        const auto prize = SCPoint{(l.x+r.x)*.5+u*.36*s*(1-caught), (l.y+r.y)*.5+.073*u};
        const double show = ramp(.054,.201,t)*(1-ramp(.56,.707,t));
        add(out,SCMarkStar,prize,u*(.304+.198*show),show,s*.51*std::sin(t*2*pi));
        pop(shift(head,-s*.676,0),SCMarkHeart,.679,.24,-s*.31,-.38,.34,-.34*s);
        break;
    }
    case 16:
        for (int n = 0; n < 3; ++n) {
            const double sign = n%2 ? -s : s;
            pop(hand(n%2),SCMarkStreak,.341+.096*n,.134,sign*.345,-.042,.305,sign*1.45);
        }
        pop(shift(head,.73*s,-.07),SCMarkBolt,.682,.236,.197*s,-.422,.47,.491*s);
        break;
    case 17: { // Flash between the moving palms on each contact.
        const auto l = hand(0), r = hand(1);
        const SCPoint hit{(l.x+r.x)*.5,(l.y+r.y)*.5};
        for (int i=0; i<5; ++i) {
            const double at = .28+.12*i;
            for (double dir : {-1.,1.})
                pop(shift(hit,.095*dir,0),SCMarkStreak,at-.007,.066,.36*dir,-.057,.189,1.56*dir);
            pop(hit,SCMarkStar,at-.006,.079,.06*s,-.085,i==4 ? .37 : .243,1.34*s);
        }
        break;
    }
    case 18: // Invisible pane
        for (int i=0; i<2; ++i) {
            const double dir = i ? -1. : 1.;
            pop(hand(i),SCMarkStar,.292,.119,.49*dir,-.28,.298,.85*dir);
            pop(hand(i),SCMarkStreak,.361,.217,.053*dir,-.47,.237);
        }
        question(.709);
        break;
    case 19:
        for (int i=0; i<3; ++i)
            pop(shift(head,.52*s,-.49),SCMarkNote,.301+.094*i,.226,(.46+.13*i)*s,-.54,.32+.046*i,.54*s);
        pop(shift(head,.6*s,-.21),SCMarkNote,.718,.141,.42*s,-.39,.255,.34*s);
        break;
    case 20:
        for (int i=0; i<6; ++i) {
            const double dir = i%2 ? -s : s;
            pop(shift(head,.53*dir,-.16),SCMarkStreak,.194+.071*i,.12,.49*dir,-.11,.303,1.94*dir);
        }
        pop(shift(head,-s*.575,-.08),SCMarkStar,.735,.163,-.31*s,-.36,.232,-.97*s);
        break;
    case 21:
        for (int i=0; i<3; ++i)
            pop(shift(head,s*.55,-.26),SCMarkNote,.333+.12*i,.161,s*.31,-.565,.245+.051*i,-s*.72);
        pop(point(rig.jaw),SCMarkPuff,.756,.134,.55*s,.012,.237);
        break;
    case 22:
        for (int i=0; i<4; ++i) {
            const auto base = point(rig.ear[i%2]);
            const double dir = base.x < head.x ? -1. : 1.;
            pop(shift(base,.21*dir,-.13),SCMarkNote,.224+.14*i,.178,.42*dir,-.43,.33,dir*.76);
        }
        break;
    case 23:
        for (int i=0;i<2;++i) {
            const double dir = i ? -1. : 1.;
            pop(hand(i),SCMarkBolt,.259,.244,.437*dir,-.29,.379,.86*dir);
        }
        pop(shift(head,.57*s,.04),SCMarkHeart,.678,.202,.34*s,-.46,.345,-s*.71);
        break;
    case 24:
        for (int i=0; i<4; ++i)
            pop(hand(s>0 ? 0:1),SCMarkNote,.296+.12*i,.19,s*(.78+.105*i),-.53,.345,1.06*s);
        pop(shift(head,-s*.47,-.35),SCMarkStar,.741,.155,-.51*s,-.23,.415,1.62*s);
        break;
    case 25: {
        // Two crossed arcs begin and end at the solved pads. A little
        // glint on the tumbling stone follows its own angular momentum.
        const double show = ramp(.13,.21,t)*(1.-ramp(.818,.897,t));
        const auto stone = seen(roamPebble(rig,bones,t,s),out.yaw,u);
        const double turn = s*8.*pi*t;
        const bool behind = std::cos(out.yaw)<0.;
        add(out,SCMarkPuff,stone,.284*u,show,turn,behind,.863);
        add(out,SCMarkStar,shift(stone,-.032,-.038),.114*u,show,turn,behind);
        for (double hit : {.43,.68})
            pop(stone,SCMarkStreak,hit,.092,-.23*s,.036,.217,.5*s);
        break;
    }
    case 26:
        for(int j=0;j<3;++j)
            pop(hand(j%2),SCMarkPuff,.22+.19*j,.19,(j%2 ? -s : s)*.44,-.46,.205);
        pop(shift(head,s*.65,-.09),SCMarkHeart,.742,.172,s*.29,-.316,.332,.746*s);
        break;
    case 27:
        for(double at : {.33,.52,.71}) landing(at);
        question(.794);
        break;
    case 28:
        pop(shift(head,-.55*s,-.21),SCMarkQuestion,.348,.211,-.304*s,-.41,.33);
        for(double dir : {-1.,1.})
            pop(shift(head,.45*dir,-.23),SCMarkStar,.684,.178,.52*dir,-.37,.318,1.25*dir);
        break;
    case 29:
        pop(hand(s>0?0:1),SCMarkStreak,.46,.127,.41*s,.18,.244,-.8*s);
        question(.79);break;
    case 30:
        for(double at:{.38,.50,.62})
            pop(hand(s>0?0:1),SCMarkPuff,at,.13,.57*s,-.34,.173,.6*s);
        break;
    case 31: case 38:
        for(double at:{.33,.49,.63})
            pop(shift(head,.46*s,.11),SCMarkStreak,at,.13,.364*s,-.096,.229,-.5*s);
        break;
    case 32: case 33: case 56:
        pop(shift(head,.49*s,-.06),SCMarkHeart,act==56?.42:.49,.305,.31*s,-.463,.291,.64*s);
        break;
    case 34: case 52:
        for(double at:{.29,.65})
            pop(shift(head,-.39*s,-.08),SCMarkNote,at,.213,-.51*s,-.334,.28,.5*s);
        break;
    case 35: landing(.436); break;
    case 36: case 42:
        for(int j=0;j<4;++j) {
            double dir=(j%2)?1.:-1.;
            pop(hand(j%2),SCMarkPuff,(act==42?.517:.291)+j*.063,.178,dir*.472,-.44,.176);
        }
        break;
    case 37: case 43:
        pop(hand(0),SCMarkStar,.717,.17,.441,-.378,.247,.7);break;
    case 39: question(.756); break;
    case 40:
        pop(shift(head,.459*s,-.315),SCMarkStar,.775,.18,.23*s,-.213,.302,.78*s);break;
    case 41:
        for(int j=0;j<3;++j)
            pop(shift(point(rig.pelvis),0,.28),SCMarkRipple,.273+.126*j,.239,.15*s,.1,.69);
        break;
    case 44:
        pop(shift(head,.372*s,-.13),SCMarkSnooze,.412,.25,.26*s,-.422,.34,-.21*s);
        pop(shift(head,-.52*s,-.17),SCMarkBolt,.74,.155,-.38*s,-.211,.312,.39*s);
        break;
    case 45:
        for(double at:{.21,.32,.43}) pop(hand(s>0?0:1),SCMarkStar,at,.115,s*.288,-.25,.168,-s);
        break;
    case 46: landing(.774); break;
    case 47:
        for(double at:{.25,.39,.62}) landing(at);
        break;
    case 48:
        pop(shift(head,-s*.58,-.08),SCMarkStar,.581,.21,-.24*s,-.331,.25,-s);break;
    case 49: case 55:
        for(int j=0;j<3;++j)
            pop(point(rig.jaw),SCMarkStar,(act==49?.29:.431)+.095*j,.135,s*(j%2?.25:-.27),.13,.159,.9*s);
        break;
    case 50:
        for(int j=0;j<6;++j)
            pop(hand(j%2),SCMarkStreak,.254+.076*j,.104,.604*s,.114,.272,.71*s);
        landing(.775);break;
    case 51:
        for(double at:{.30,.47,.75}) landing(at);
        break;
    case 53:
        for(int j=0;j<3;++j)
            pop(shift(point(rig.jaw),.394,-.312),SCMarkNote,.265+.184*j,.19,.337,-.459,.32,.436);
        break;
    case 54:
        pop(shift(head,-s*.52,-.11),SCMarkStreak,.547,.208,-.38*s,-.119,.336);
        break;
    }
}

// Place accents against the posed hands, keeping the face readable
// when a portrait is turned sideways. They never move the cursor anchor.
void trickMarks(SCPortrait &out, const SCModel &model, const Bones &bones, int id, double t, double side) {
    if (!(t > 0 && t < 1)) return;
    const auto wrist = [&](int i) { return seen(bones[model.rig.hand[i]].at, out.yaw, out.span); };
    const double u = out.span;
    const int lead = side < 0 ? 1 : 0;
    const double front = std::cos(out.yaw);
    const auto shine = [&](int hand, double start, double duration, double drift, double height) {
        const double x = (t - start) / duration;
        if (!(x > 0 && x < 1)) return;
        const auto at = wrist(hand);
        const double turn = front + (hand ? -1. : 1.) * std::sin(out.yaw);
        const double glow = std::sin(pi * x) * ramp(-.14, .51, turn);
        add(out, SCMarkStar, {at.x + drift * (.29 + .31 * x) * u, at.y - u * height * (.18 + .28 * x)},
            .315 * glow * u, glow, drift * (x - .51));
    };
    switch (id) {
    case SCTrickHighFive:
        shine(lead, .371, .207, lead ? -1 : 1, .71);
        shine(lead, .425, .231, lead ? -.35 : .35, 1.44);
        break;
    case SCTrickStarJump:
        for (int i = 0; i < 2; ++i) shine(i, .337 + i * .028, .265, i ? -1. : 1., 1.02);
        break;
    case SCTrickHeartPaws: {
        const double x = (t - .354) / .406;
        if (!(x > 0 && x < 1)) break;
        const double glow = ramp(0, .27, x) * (1 - ramp(.704, 1, x)) * ramp(0, .41, front);
        const auto a = wrist(0), b = wrist(1);
        add(out, SCMarkHeart, {(a.x + b.x) * .5, (a.y + b.y) * .5 - (.041 + .092 * x) * u},
            u * (.408 + .065 * std::sin(tau * (x - .243))) * glow, glow, .12 * std::sin(tau * x));
        break;
    }
    }
}

// The signs travel with the solved jaw and wrists in both the live companion
// and the turntable. They own no timers, so an interrupt clears them at once.
void reactionMarks(SCPortrait &out, const SCModel &m, const Bones &bones, int action, double t, double side) {
    if (action < SCFlourishSneeze || !(t > 0 && t < 1))
        return;
    if (memeSeconds(action)) {
        out.reaction = action;
        out.reactionPhase = float(t);
        if (const int act=encore(action)) {
            roamingMarks(out,m,bones,act,t,side);
            return;
        }
    }
    const double u = out.span, sign = side < 0 ? -1. : 1.;
    const auto point = [&](int bone) { return seen(bones[bone < 0 ? m.rig.head : bone].at, out.yaw, u); };
    const SCPoint nose = point(m.rig.jaw), head = point(m.rig.head);
    // The two dexterous families use their hands even on the longer muzzle rig.
    const bool usesNose = m.species == SCSpeciesDog || m.species == SCSpeciesFox;
    const auto drift = [&](SCPoint start, int symbol, double at, double length,
                           double x, double y, double radius, double tilt) {
        const double a = (t - at) / length;
        if (!(a > 0 && a < 1)) return;
        const double b = 1 - (1-a)*(1-a);
        const double k = ramp(0,.21,a) * (1 - ramp(.69,1.,a));
        const SCPoint center{start.x + u*x*b, start.y + u*(y*b - .094*std::sin(pi*a))};
        add(out, symbol, center, u*radius*(.59+.41*k), k, tilt*(a-.32));
    };
    switch(action) {
    case SCFlourishGnarp:
        drift(head, SCMarkRipple, .34, .23, -.92, -.28, .34, -.38);
        drift(head, SCMarkRipple, .54, .24, .92, -.27, .35, .38);
        break;
    case SCFlourishGeeble:
        drift(head, SCMarkQuestion, .17, .33, .92, -.66, .35, .53);
        drift(head, SCMarkStar, .426, .258, -1.02, -.44, .30, -.81);
        break;
    case SCFlourishKeys:
        for (int i = 0; i < 5; ++i) {
            const double s = i % 2 ? -1. : 1.;
            drift({head.x+s*.73*u, head.y+.13*u}, SCMarkNote, .18+.164*i, .226,
                  .41*s, -.79, .289+(i==4?.082:0.), s*.79);
        }
        break;
    case SCFlourishToast:
        for (double s : {-1., 1.})
            drift({head.x+s*.641*u,head.y},SCMarkStar,.426,.32,.52*s,-.55,.27,s*3.7);
        break;
    case SCFlourishBanana:
        drift(head,SCMarkHeart,.72,.253,-.878,-.684,.293,.27);
        break;
    case SCFlourishSnoop:
        for (double when : {.16, .522, .632})
            drift(nose,SCMarkPuff,when,.122,(nose.x<head.x?-1:1)*.696,.13,.17,.22);
        break;
    case SCFlourishFetch:
        drift(head,SCMarkBolt,.54,.212,-.885,-.44,.343,-.57);
        break;
    case SCFlourishWow:
        drift(head,SCMarkStar,.642,.263,-.915,-.218,.268,2.7);
        break;
    case SCFlourishBongo:
        for (int i=0; i<4; ++i) {
            const double s=i%2 ? -1. : 1.;
            drift(point(m.rig.hand[i%2]),SCMarkNote,.178+.18*i,.227,.587*s,-1.026,.264,s*.65);
        }
        break;
    case SCFlourishHuh:
        drift(head,SCMarkQuestion,.154,.242,-.865,-.51,.34,-.53);
        break;
    case SCFlourishSip:
        drift(head,SCMarkHeart,.731,.232,-.828,-.473,.254,-.58);
        break;
    case SCFlourishBonk:
        for (double s : {-1.,1.})
            drift({head.x,head.y-u*.678},SCMarkStar,s<0?.368:.637,.216,.92*s,-.236,.35,2.4*s);
        break;
    case SCFlourishSong:
        drift(nose,SCMarkNote,.641,.308,-1.061,-.815,.285,-1.1);
        break;
    case SCFlourishDive:
        for (double s : {-1.,1.})
            drift(nose,SCMarkPuff,.413,.357,1.1*s,-.16,.425,-s*.828);
        break;
    case SCFlourishPhone:
        drift(head,SCMarkHeart,.612,.284,.844,-.731,.317,.529);
        break;
    case SCFlourishLeaves:
        drift(head,SCMarkQuestion,.41,.247,-.868,-.623,.297,-.746);
        break;
    case SCFlourishStack:
        drift(head,SCMarkBolt,.337,.214,.91,-.599,.301,.768);
        break;
    case SCFlourishCarrot:
        drift(nose,SCMarkHeart,.637,.27,-.76,-.689,.34,-.624);
        break;
    case SCFlourishMagic:
        for (double s : {-1.,1.})
            drift(head,SCMarkStar,.424,.32,s*.938,-.66,.27,s*3.81);
        break;
    case SCFlourishMoon:
        drift(point(m.rig.hand[0]),SCMarkRipple,.668,.258,.633,-.375,.352,.611);
        break;
    case SCFlourishBamboo:
        drift(nose,SCMarkHeart,.717,.249,-.82,-.72,.296,-.76);
        break;
    case SCFlourishBee:
        drift(head,SCMarkBolt,.29,.241,-.94,-.42,.355,-.63);
        break;
    case SCFlourishSushi:
        drift(head,SCMarkStar,.631,.247,.887,-.51,.289,2.42);
        break;
    case SCFlourishLantern:
        drift(head,SCMarkNote,.385,.279,-.91,-.663,.294,-.72);
        break;
    case SCFlourishBin:
        drift(head,SCMarkQuestion,.43,.248,.912,-.578,.347,.62);
        break;
    case SCFlourishCookie:
        drift(nose,SCMarkHeart,.639,.26,-.831,-.61,.295,-.58);
        break;
    case SCFlourishSplash:
        for (int i=0; i<2; ++i)
            drift(point(m.rig.hand[i]),SCMarkRipple,.618+i*.093,.196,i ? -.45 : .45,-.374,.35,.52);
        break;
    case SCFlourishSleuth:
        drift(head,SCMarkBolt,.628,.237,.895,-.612,.33,.519);
        break;
    case SCFlourishSneeze:
        for (int n = 0; n < (usesNose ? 2:1); ++n) {
            const double when = n ? .674 : .452;
            const double away = nose.x < head.x ? -1. : 1.;
            for (int i = 0; i < 3; ++i)
                drift(nose, SCMarkPuff, when + i*.017, .149,
                      away*(.30 + .23*i), .49-.133*i, .185-.036*i, -.34);
        }
        break;
    case SCFlourishCatch: {
        const auto left = point(m.rig.hand[0]), right = point(m.rig.hand[1]);
        const SCPoint target = usesNose ? nose : SCPoint{(left.x+right.x)*.5, (left.y+right.y)*.5};
        if (t < .448) {
            const double fly = ramp(.22,.431,t);
            const double k = ramp(.02,.092,t)*(1-ramp(.398,.446,t));
            const double dx = sign*std::cos(14.*t-1.46)*.787;
            const double dy = -.443 - .298*std::sin(17.*t+.29);
            const SCPoint spot{mix(head.x+u*dx,target.x,fly), mix(head.y+u*dy,target.y,fly)};
            add(out,SCMarkStar,spot,u*(.201+.031*std::cos(49*t)),k,6*t);
        }
        if (usesNose)
            drift(nose,SCMarkStar,.615,.24,-sign*.813,-.783,.225,1.14);
        else
            drift(target,SCMarkStar,.694,.26,-sign*1.12,-1.36,.23,2.49);
        break;
    }
    case SCFlourishKiss:
        drift(usesNose ? nose : point(m.rig.hand[side < 0 ? 1 : 0]),SCMarkHeart,
              usesNose ? .449:.516,.317,sign*.747,-.947,.391,-.67*sign);
        if (usesNose)
            drift(nose,SCMarkHeart,.69,.267,-sign*.664,-.83,.293,.52*sign);
        break;
    case SCFlourishShow:
        if (m.species == SCSpeciesRedPanda) {
            const auto tip = point(m.rig.tail[std::clamp(m.tailLength, 1, tailJoints) - 1]);
            drift(tip,SCMarkStar,.287,.28,.27*sign,-.44,.241,.94);
            drift(tip,SCMarkStar,.563,.31,-.21*sign,-.42,.171,-.71);
        } else if (usesNose) {
            drift(nose,SCMarkNote,.368,.348,sign*.76,-.96,.341,.75*sign);
            drift(nose,SCMarkNote,.55,.314,-sign*.63,-.90,.292,-.66*sign);
        } else {
            drift({head.x+sign*u*.43,head.y-u*.443},SCMarkQuestion,.174,.288,
                  sign*.37,-.412,.359,-.464*sign);
        }
        break;
    default: break;
    }
}
void waitAbove(SCPortrait &out, SCPoint head, double tile, double seconds, double alpha) {
    // Above the ears for every pitch of the head. Keep the whole symbol
    // inside the drawing area when he rears up to get a better look.
    const auto high = std::max(head.y - tile * .26, -.644 * tile);
    add(out, SCMarkWheel, {head.x, high}, tile * .10, alpha, tau * std::floor(seconds * 9) / 9);
}
void balloonMarks(SCPortrait &out, const Balloon &b, double size) {
    const double k = b.scale();
    for (int i = 0; i < out.poolCount; ++i) {
        out.pools[i][3] *= float(std::max(.05, k));
        out.pools[i][4] *= float(k);
    }
    const double t = b.time - Balloon::burst;
    if (t >= 0 && t < .435) {
        out.impactAge = float(t);
        out.impactAlpha = float(b.strength() * (1 - ramp(.348, .435, t)));
        // Keep a floor-level burst in clients that only draw the sign atlas.
        const double fly = 1 - std::pow(1-ramp(0., .119, t), 2);
        for (int i = 0; i < 7; ++i) {
            const double across = (i - 3.) / 3.;
            const double lift = std::abs(across) * ramp(0., .061, t) * (1-ramp(.061, .205, t));
            add(out, SCMarkPuff, {across * (.237 + .324*fly) * size, (-.047 - .117*lift)*size},
                (.228 + .123 * (1 - std::abs(across)) - .121*fly) * size,
                out.impactAlpha, .50*across, true, 1.28);
        }
    }
    const double landing = b.beat(1.014, 1.096, 1.238);
    for (int side : {-1, 1})
        add(out, SCMarkPuff, {side * size * (.25 + .16 * ramp(1.014, 1.238, b.time)), .006 * size},
            .107 * size * landing, .75 * landing, 0, true);
}
/// The little z's that rise from his head. They repeat after two turns of `clock`.
void snores(SCPortrait &out, double turns, SCPoint head, double tile, double plain) {
    const double clock = turns + .115 * std::sin(pi * turns + .389);
    for (int j = 0; j < 3; j++) {
        const double age = clock + j / 3. + .24 - std::floor(clock + j / 3. + .24);
        add(out, SCMarkSnooze,
            {head.x + tile * (.166 + .034 * age + .017 * std::sin(pi * age)), head.y - tile * (.127 + .221 * age)},
            2 * tile * (.027 + .026 * age), std::pow(std::sin(pi * age), .55) * plain);
    }
}
/// Notes that drift off in the same way, swaying as they go. They keep the z's clock.
void notes(SCPortrait &out, double turns, SCPoint head, double tile, double plain) {
    for (int j = 0; j < 3; j++) {
        const double clock = turns / 2 + j / 3., age = clock - std::floor(clock);
        const double sway = std::sin(tau * age * 1.5 + 2.1 * j);
        add(out, SCMarkNote, {head.x + tile * (.185 + .030 * sway), head.y - tile * (.070 + .270 * age)},
            2 * tile * (.050 + .008 * std::sin(pi * age)), std::pow(std::sin(pi * age), .55) * plain, .22 * sway);
    }
}
/// When things happen in a fall that belong to it, in seconds. See falls.py.
struct Fall {
    int clip;
    double whirled;      // he has stopped turning by then
    double thud, second; // he hits the floor
    double dizzy, clear; // stars, from when to when
    double rotor;        // how far over his head the lines are, in tiles. 0 for round his body
};
constexpr Fall falls[] = {
    {SCSpin, 1.24, 2.08, 9, 1.94, 3.16, 0},   {SCTrip, 1.04, 1.66, 2.55, 1.78, 3.14, 0},
    {SCTeeter, 1.04, 1.25, 9, 1.40, 2.42, 0}, {SCCoin, 1.80, 1.93, 9, 2.16, 3.22, 0},
    {SCCopter, 1.62, 2.07, 9, 2.22, 3.24, .12}, {SCTimber, 1.06, 2.35, 9, 2.48, 3.26, 0},
};
void fallMarks(SCPortrait &out, const Fall &f, double s, SCPoint head, double tile) {
    // Lines sweep round him for as long as he is quick, in front and behind.
    const double quick = ramp(.24, .40, s) * (1 - ramp(f.whirled - .40, f.whirled - .02, s));
    for (int n = 0; n < 6 && quick > .05; n++) {
        const bool behind = n % 2, rotor = f.rotor > 0;
        const double turn = s * 6.2 + n * .39, age = turn - std::floor(turn);
        const double shown = quick * std::pow(std::sin(pi * age), .8) * (behind ? .55 : .85);
        const double wide = tile * (rotor ? .47 : .56 + .07 * (n / 2 % 2)) * (.86 + .20 * age);
        const double high = tile * (rotor ? .022 * (n / 2) : .055 + .105 * (n / 2) + .03 * age);
        const SCPoint at{rotor ? head.x * .3 : 0., (rotor ? head.y - tile * f.rotor : 0.) - high};
        add(out, SCMarkStreak, {at.x, at.y + (behind ? -.125 : .02) * wide}, wide, shown,
            (behind ? pi : 0.) + .10 * std::sin(turn * 2.4 + n), behind);
    }
    // Dust, to both sides along the floor, from where he came down.
    for (const double at : {f.thud, f.second}) {
        const double age = (s - at) / .50;
        if (age <= 0 || age >= 1)
            continue;
        const double gone = 1 - (1 - age) * (1 - age), big = f.clip == SCTeeter ? .72 : f.clip == SCCopter ? 1.1 : 1.;
        const bool rear = at == f.second;
        const double middle = f.clip != SCTrip ? 0. : rear ? -head.x * .55 : head.x * .60;
        // Big ones from behind him, and small ones that get further.
        for (int n = 0; n < 6; n++) {
            const int side = n % 2 ? 1 : -1, row = n / 2;
            const double x = middle + side * tile * (.165 + .030 * row + (.085 + .050 * row) * gone) * big;
            const double y = tile * ((row ? .012 : -.030) - (.016 + .030 * (row == 2)) * gone);
            const double round = 1 - .75 * ramp(.45, 1., age);
            add(out, SCMarkPuff, {x, y}, tile * (row == 0 ? .150 : row == 1 ? .092 : .060) * (.35 + .65 * gone) * round * big,
                .96 * (1 - ramp(.70, 1., age)), 0, row == 0 || rear);
        }
    }
    const double grown = ramp(f.dizzy, f.dizzy + .22, s) * (1 - ramp(f.clear - .16, f.clear, s));
    for (int n = 0; n < 5 && grown > .03; n++) {
        const double a = tau * (n / 5. + .8333 * s), near = std::sin(a);
        const double r = tile * (.0205 + .0036 * near) * mix(.55, 1, grown);
        add(out, SCMarkStar, {head.x + tile * .160 * std::cos(a), head.y + tile * (-.235 + .058 * near)}, r * 2.9,
            grown, .45 * std::sin(a * 2 + n), near < -.15);
    }
    if (f.clip == SCTimber) { // perfect
        const double glint = std::sin(pi * std::clamp((s - 1.20) / .42, 0., 1.));
        add(out, SCMarkStar, {head.x - tile * .175, head.y - tile * .190}, tile * .105 * glint, glint, 2.2 * (s - 1.2));
    }
}
/// Small signs that belong to a performance: stars, hearts, and a wheel to wait by.
void performanceMarks(SCPortrait &out, int clip, double t, SCPoint head, double tile, bool dog) {
    for (const auto &f : falls)
        if (f.clip == clip)
            return fallMarks(out, f, t * sc_clip(clip).seconds, head, tile);
    if (clip == SCPurr && dog) {
        // A play bow. Two quick sparks as the ears bounce. No vibration.
        for (double hop : {.095, .793}) {
            const double age = (t - hop) / .125;
            if (age > 0 && age < 1)
                for (int side : {-1, 1})
                    add(out, SCMarkBolt,
                        {head.x + side * tile * (.140 + .038 * age), head.y - tile * (.127 + .074 * age)},
                        .073 * tile * std::sin(pi * age), .88, side * .28);
        }
    } else if (clip == SCPurr) {
        // The two pulses follow the cheek lifts. Leave the peek clear.
        for (int beat = 0; beat < 2; ++beat) {
            const double start = beat == 0 ? .117 : .614;
            const double breath = t - start;
            for (int k = 0; k < 2; ++k) {
                const double age = (breath - k * .044) / .215;
                if (age <= 0 || age >= 1)
                    continue;
                const double pulse = ramp(0., .29, age) * (1 - ramp(.48, 1., age));
                for (int side : {-1, 1})
                    add(out, SCMarkRipple,
                        {.22 * head.x + side * tile * (.204 + .098 * age), -.152 * tile + .21 * head.y},
                        tile * (.124 + .04 * pulse), pulse * (k == 0 ? .82 : .54), side * -.10, true, side);
            }
            for (int k = 0; k < 2; ++k) {
                const double age = (breath - .045 - .088 * k) / (beat == 0 ? .238 : .186);
                if (age <= 0 || age >= 1)
                    continue;
                const double side = k == beat ? 1. : -1.;
                const double rise = 1 - (1 - age) * (1 - age);
                const double bloom = ramp(0., .205, age) * (1 - ramp(.687, 1., age));
                const double beatSize = 1 + .16 * std::sin(2.5 * pi * age) * (1 - age);
                const double x = .86 * head.x + side * tile * (.187 + .056 * rise + .012 * std::sin(tau * age));
                const double y = std::max(-.642 * tile, .60 * head.y - tile * (.143 + .221 * age));
                add(out, SCMarkHeart, {x, y}, tile * (k == 0 ? .126 : .082) * bloom * beatSize,
                    ramp(0, .09, age) * (1 - ramp(.77, 1., age)), side * (.25 - .38 * age), true);
            }
        }
    } else if (clip == SCPerk) {
        // A spark on either side as he goes up.
        for (int j = 0; j < 4; j++) {
            const double age = (t - .150 - .050 * (j / 2) - .020 * (j % 2)) / .420;
            if (age <= 0 || age >= 1)
                continue;
            const int side = j % 2 ? 1 : -1;
            add(out, SCMarkBolt,
                {head.x + side * tile * (.150 + .085 * age + .050 * (j / 2)), head.y - tile * (.020 + .170 * age - .100 * (j / 2))},
                2 * tile * .046 * std::pow(std::sin(pi * age), .40), 1, side * .20);
        }
    } else if (clip == SCWonder) {
        // Pops up over his head, and wavers from one side to the other with it.
        const double s = t * sc_clip(clip).seconds, shown = ramp(.20, .30, s) * (1 - ramp(1.66, 1.84, s));
        const double pop = 1 + .30 * std::sin(pi * std::clamp((s - .20) / .22, 0., 1.));
        const double side = ramp(.06, .30, s) - 2 * ramp(.93, 1.17, s);
        if (shown > 0)
            add(out, SCMarkQuestion, {head.x - tile * (.070 + .050 * side), head.y - tile * (.275 + .012 * std::sin(tau * s / 1.3))},
                tile * .155 * pop * (.6 + .4 * shown), shown, -.20 * side);
    } else if (clip == SCStar) {
        // Ta-da!
        const double s = t * sc_clip(clip).seconds;
        for (int j = 0; j < 7; j++) {
            const double age = (s - .66 - .035 * (j % 3)) / .52, a = pi * (1.08 + .84 * j / 6.);
            if (age <= 0 || age >= 1)
                continue;
            const double far = tile * (.235 + .120 * (1 - (1 - age) * (1 - age)) + .030 * (j % 2));
            add(out, SCMarkStar, {far * std::cos(a), head.y * .62 + far * std::sin(a)},
                tile * (j % 2 ? .060 : .085) * std::pow(std::sin(pi * age), .5), 1 - ramp(.6, 1., age), 2.2 * age + j, j % 3 == 1);
        }
    } else if (clip == SCPuff || clip == SCHuddle) {
        // All that air has to go somewhere.
        const double s = t * sc_clip(clip).seconds;
        const bool puff = clip == SCPuff;
        for (int j = 0; j < (puff ? 3 : 5); j++) {
            const double age = (s - (puff ? .87 + .10 * j : .87)) / .46;
            if (age <= 0 || age >= 1)
                continue;
            const double gone = 1 - (1 - age) * (1 - age), round = 1 - .7 * ramp(.5, 1., age);
            const double a = puff ? .24 - .16 * j : tau * (j + .5) / 5;
            const SCPoint from = puff ? SCPoint{head.x - tile * .120, head.y + tile * .050} : SCPoint{0, -tile * .10};
            const double far = tile * (puff ? .040 + .210 * gone : .110 + .115 * gone);
            add(out, SCMarkPuff, {from.x - far * std::cos(a), from.y + far * std::sin(a) * (puff ? 1. : .55)},
                tile * (.052 + .012 * (j % 3)) * (.45 + .55 * gone) * round * (puff ? 1.3 : 1.5),
                .95 * (1 - ramp(.65, 1., age)), 0, !puff && std::sin(a) < 0);
        }
    } else if (clip == SCYum || clip == SCEat) {
        for (int j = 0; j < 2 && clip == SCYum; j++) {
            const double age = (t - .100 - .220 * j) / .520;
            if (age <= 0 || age >= 1)
                continue;
            add(out, SCMarkHeart, {head.x + (j ? 1 : -1) * tile * (.120 + .050 * age), head.y - tile * (.120 + .150 * age)},
                2 * tile * .046 * std::pow(std::sin(pi * age), .45), 1);
        }
    }
}
/// An empty battery over his head, blinking the way they do.
void flat(SCPortrait &out, double t, SCPoint head, double tile) {
    const double shown = ramp(.02, .10, t) * (1 - ramp(.86, .96, t));
    if (shown > 0)
        add(out, SCMarkBattery, {head.x + tile * .010, head.y - tile * (.270 + .012 * std::sin(tau * t))},
            2 * tile * .070, shown * (std::fmod(t * 5, 1.) < .62 ? 1. : .45));
}
} // namespace

void SCCompanion::paint(const SCModel &model, const Pose &pose, const Bones &bones, double yaw, double size,
                        SCPortrait &out, std::pair<int, double> action) {
    // Keep drawn features on the same action as the finished skeleton,
    // including offscreen stills and frames cached ahead of playback.
    out.expressionClip = action.first;
    out.expressionPhase = action.second;
    for (int side = 0; side < 2; ++side)
        out.blink[side] = float(sane(pose.blink[side], 0., 1., 0.));
    skin(model.rig, bones, out.skin);
    out.boneCount = model.rig.count;
    out.yaw = yaw;
    out.span = spanFor(size);
    out.elevation = elevation;
    // Soft pools of shade under the parts of him that are near the floor.
    const auto pool = [&](int bone, double forward, double radius, double weight) {
        if (bone < 0 || out.poolCount >= SCPoolLimit)
            return;
        const auto &b = bones[bone];
        const V3 at = b.at + b.axes.y * (b.stretch.y * model.rig.length[bone] * forward);
        auto &p = out.pools[out.poolCount++];
        p[0] = float(at.x), p[1] = float(at.y), p[2] = float(at.z), p[3] = float(radius), p[4] = float(weight);
    };
    const auto &rig = model.rig;
    pool(rig.pelvis, .03, .554, .102);
    pool(rig.chest, .037, .536, .122);
    pool(rig.head, 0, .697, .127);
    for (int s = 0; s < 2; s++) {
        pool(rig.hand[s], .062, .217, .242);
        pool(rig.foot[s], .062, .217, .242);
    }
    for (int i : {3, 6, 8, 10, 11})
        if (i < model.tailLength)
            pool(rig.tail[i], 0, .164, .089);
}

void SCCompanion::sprintDetails(const SCModel &model, const Bones &bones, double speed, int finish, double at,
                                SCPortrait &out) {
    out.elevation = sprintAngle(speed, finish, at);
    const auto &p = bones[model.rig.head].at;
    const double c = std::cos(out.yaw), s = std::sin(out.yaw);
    out.head = {out.span*(p.x*c-p.y*s),
                -out.span*((p.x*s+p.y*c)*std::sin(out.elevation)+p.z*std::cos(out.elevation))};
    if (finish == 0) {
        // A few narrow speed lines behind the flanks. These live in the
        // same surface as the animal so they also flow across the seam.
        const double alpha = ramp(.21, .88, speed);
        if (alpha > .01)
            for (int i = 0; i < 4; ++i) {
                const double sign = i%2 ? -1. : 1.;
                const double width = out.span * (i < 2 ? .95 : .62);
                add(out, SCMarkStreak, {out.span*sign*(i < 2 ? .82:1.04), out.span*(i < 2 ? .12:.49)},
                    width, .60*alpha, sign*pi*.5, true);
            }
    } else {
        const double hit = finish == 1 ? .27 : finish == 2 ? .30 : .55;
        const double t = (at-hit)/.28;
        if (t > 0 && t < 1)
            for (int i = 0; i < 6; ++i) {
                const double side = i%2 ? -1. : 1., row = i/2;
                add(out, SCMarkPuff, {side*out.span*(.32+.22*row+.52*t), out.span*(.39-.28*t-.07*row)},
                    out.span*(.43-.055*row)*(.55+t), .76*std::sin(pi*t), side*.42*t, true);
            }
    }
}

void SCCompanion::portraitOfPop(SCPortrait &out) const {
    // A drawing-only copy. Shrinking the actual rig would move the anchor at
    // screen edges and leave the unused toy bones tiny after the pop.
    Bones there = bones;
    balloon.shape(model->rig, there, wild() ? model->earCrown : 0.);
    paint(*model, drawn, there, body.yaw, size, out, showing());
    out.face = expression.material(drawn);
    // A fresh click takes over the gaze immediately. Only the round mouth
    // and the shape ease out during the short interrupt window.
    const double caught = balloon.release > 0 ? 0. : balloon.shock();
    const double joy = balloon.release > 0 ? 0. : balloon.smile();
    out.face.joy = float(mix(mix(out.face.joy, 1., joy), 0., caught));
    out.face.pupil = float(mix(out.face.pupil, -.92, caught));
    out.face.glint = float(mix(out.face.glint, .73, caught));
    const double round = ramp(.167, .221, balloon.time) * (1 - ramp(.91, 1.055, balloon.time));
    out.face.articulation = float(mix(out.face.articulation, 1., round * balloon.strength()));
    out.head = seen(there[model->rig.head].at, body.yaw, spanFor(size));
    balloonMarks(out, balloon, size);
}

void SCCompanion::livingMarks(SCPortrait &out) const {
    const auto &f=living.previous;
    const double tile=sc_tile_for_size(size), t=f.eventPhase;
    const SCPoint head=out.head=seen(bones[model->rig.head].at,body.yaw,out.span);
    double shadow=1.-ramp(.003,.295,f.lift/f.size);
    if (f.event==SCLiveClimb) shadow*=1.-living_pose::hold(t,.10,.18,.89,.97);
    if (f.event==SCLiveSlide) shadow*=1.-living_pose::hold(t,.10,.22,.71,.81);
    if (f.event==SCLiveLedgePeek) shadow*=1.-living_pose::hold(t,.40,.49,.88,.98);
    for (int i=0;i<out.poolCount;++i)
        out.pools[i][4]*=float(shadow);
    // One readable accent at the payoff, clear of the eyes and paws.
    auto accent=[&](int glyph,double a,double b,double sign) {
        const double phase=(t-a)/(b-a);
        if (!(phase>0 && phase<1)) return;
        const double strength=living_pose::hold(phase,0,.19,.66,1.);
        add(out,glyph,{head.x+sign*tile*(.132+.035*phase),head.y-tile*(.112+.111*phase)},
            tile*.079*strength,strength,sign*.19);
    };
    switch (f.event) {
    case SCLivePet: case SCLiveCuddle: case SCLiveGroom:
        accent(SCMarkHeart,.44,.831,-f.side);
        break;
    case SCLiveStartle:accent(SCMarkBolt,.149,.481,f.side);break;
    case SCLiveClimb:accent(SCMarkStar,.865,.983,-f.side);break;
    case SCLiveSlide:accent(SCMarkBolt,.45,.61,-f.side);break;
    case SCLiveBoop:if (f.lead) accent(SCMarkHeart,.462,.77,f.side);break;
    case SCLiveDuet:
        accent(SCMarkStar,.21,.34,-f.side);
        accent(SCMarkStar,.61,.74,-f.side);
        break;
    case SCLiveHighFive:
        accent(SCMarkStar,.43,.57,-f.side);
        accent(SCMarkHeart,.68,.86,-f.side);
        break;
    case SCLiveLeapfrog:accent(SCMarkStar,f.lead?.35:.79,f.lead?.47:.91,-f.side);break;
    case SCLiveLedgePeek:accent(SCMarkQuestion,.25,.48,-f.side);break;
    case SCLiveBalance:accent(SCMarkBolt,.535,.66,-f.side);break;
    case SCLivePounce:accent(SCMarkStar,.59,.76,-f.side);break;
    case SCLiveOrbit:accent(SCMarkStar,.80,.98,-f.side);break;
    case SCLiveTag:accent(SCMarkStar,f.lead?.77:.37,f.lead?.875:.475,-f.side);break;
    case SCLiveSteal:if (!f.lead) accent(SCMarkQuestion,.57,.92,f.side);break;
    case SCLiveDizzy:
        accent(SCMarkStar,.684,.901,f.side);
        accent(SCMarkStar,.727,.953,-f.side);
        break;
    default:break;
    }
    if (snoozing>.01) snores(out,snooze,head,tile,snoozing);
}

void SCCompanion::marks(SCPortrait &out) const {
    const double tile = sc_tile_for_size(size), span = spanFor(size);
    const auto headBone = bones[model->rig.head];
    const SCPoint head = out.head = seen(headBone.at, body.yaw, span);
    const auto [clip, at] = showing();
    if (mode == Mode::Roll && tumble.part == Wheel::Stumble) {
        const double t = tumble.time;
        const double shine = ramp(.025, .23, t) * (1 - ramp(1.58, 1.99, t));
        for (int i = 0; i < 5; ++i) {
            const double a = tau * (i * .2 + tumble.way * (1.21 * t - .21 * t * t));
            const double near = std::sin(a);
            add(out, SCMarkStar, {head.x + tile * .177 * std::cos(a),
                                 head.y + tile * (-.225 + .051 * near + .024 * std::sin(2 * a))},
                tile * (.058 + .012 * near) * shine, shine, a * 1.6, near < -.14);
        }
    } else if (greeting.active < 0) {
        trickMarks(out, *model, bones, -greeting.active, greeting.phase, greeting.side);
    } else if (greeting.active) {
        reactionMarks(out, *model, bones, greeting.active, greeting.phase, greeting.side);
    } else if (stroke.active) {
        // Leave the eyes and the hand clear. A little heart lifts off
        // each side of the head in alternation.
        const double seconds = now - stroke.began;
        for (int i = 0; i < 2; ++i) {
            const double elapsed = seconds - .06 - i * .58;
            if (elapsed <= 0)
                continue;
            const double age = std::fmod(elapsed, 1.16) / .81;
            if (age >= 1)
                continue;
            const double k = ramp(0, .20, age) * (1 - ramp(.71, 1., age));
            const double sign = i == 0 ? -1. : 1.;
            add(out, SCMarkHeart, {head.x + sign * (.163 + .035 * std::sin(pi * age)) * tile,
                                    head.y - (.074 + .148 * age) * tile},
                tile * (i ? .071 : .091) * k, k, sign * (.14 - .37 * age));
        }
    } else {
        if (!wild() || clip != SCPurr) performanceMarks(out, clip, at, head, tile, dog());
    }
    if (world.tired && mode == Mode::Aside && aside == SCYawn)
        flat(out, at, head, tile);
    if (snoozing > 0)
        snores(out, snooze, head, tile, snoozing);
    if (singing > 0)
        notes(out, snooze, head, tile, singing);
    out.desk = desk;
    for (int i = 0; i < 2; i++)
        out.keys[i] = std::clamp(1 - lift[i] * 5, 0., 1.);
    if (waiting > 0 && liveWait != SCWaitChase && liveWait != SCWaitLongDog)
        waitAbove(out, head, tile, waitTurn, waiting);
}

void SCCompanion::dream(SCPortrait &out, const Bones &there, double turns) const {
    out.head = seen(there[model->rig.head].at, body.yaw, spanFor(size));
    if (mode == Mode::Groove)
        notes(out, turns, out.head, sc_tile_for_size(size), 1);
    else
        snores(out, turns, out.head, sc_tile_for_size(size), 1);
}

SCCompanion *sc_create(uint64_t seed) {
    return new (std::nothrow) SCCompanion(seed);
}
void sc_destroy(SCCompanion *c) {
    delete c;
}
int32_t sc_drag_style(const SCCompanion *c) {
    return c && c->holding == SCHoldNote ? c->drag.active : -1;
}
void sc_drag_start_at(SCCompanion *c, int32_t style) {
    if (c && style >= 0 && style < SCDragCount) c->drag.next = style;
}
void sc_reset(SCCompanion *c) {
    if (c) {
        const int mode = c->pointerMode;
        const auto *model = c->model;
        const auto world = c->world;
        const auto napAfter = c->napAfter;
        const auto dogBubbles = c->dogBubbles;
        const auto chance = c->closeChance;
        const auto lure = c->lure;
        const auto easing = c->easing; // so that he is eased into wherever he turns up next
        const auto nextDrag = c->drag.next;
        *c = SCCompanion(c->random);
        c->drag.next = nextDrag;
        c->world = world;
        c->napAfter = napAfter;
        c->dogBubbles = dogBubbles;
        c->closeChance = chance;
        c->lure = lure;
        c->pointerMode = mode;
        c->model = model;
        c->easing = easing;
    }
}
void sc_use_model(SCCompanion *c, const SCModel *model) {
    if (!c || c->model == model)
        return;
    c->greeting = {};
    c->idleBeat = {};
    c->expression = {};
    c->earFollow = {};
    c->traveller.known = false;
    c->living.active = false;
    c->trailActing = {};
    c->longDog = {};
    const bool newSpecies = c->model && model && c->model->species != model->species;
    if (newSpecies) {
        // Keep the route and the clock while dropping gestures, sound and
        // pose history that belonged to the previous animal.
        c->meow = -1;
        c->volumeCall = {};
        c->cue = c->request = c->acting = -1;
        c->answer = Shake::None;
        c->strokes.clear();
        c->shake = {};
        if (c->mode == Mode::Purr || c->mode == Mode::Held)
            c->play(Mode::Stand, .12);
        else if (c->mode == Mode::Aside)
            c->play(c->back, .12);
        c->easing.reset();
        c->feet.reset();
        c->weight.reset();
        c->leaning = {};
        c->breath = 0;
    }
    c->model = model;
    if (newSpecies && c->size > 0)
        c->act(0);
}
void sc_dog_bubbles(SCCompanion *c, int enabled) {
    if (c)
        c->dogBubbles = enabled != 0;
}
void sc_cursor_mode(SCCompanion *c, int mode) {
    if (c && c->pointerMode != std::clamp(mode, 0, 2)) {
        c->pointerMode = std::clamp(mode, 0, 2);
        sc_reset(c);
    }
}
void sc_retarget(SCCompanion *c, int mode, double) {
    // The arrow can come and go on an app or Space switch. Only the length of
    // the lead changes. Position, direction and any reaction carry straight on.
    if (c)
        c->pointerMode = std::clamp(mode, 0, 2);
}
void sc_loading(SCCompanion *c, int32_t style) {
    if (!c) return;
    const int next = style >= SCWaitSpinner && style <= SCWaitLongDog ? style : SCWaitOff;
    if (next == c->liveWait) return;
    // Never leave a fading wheel floating over the returning pet.
    if (c->liveWait == SCWaitChase || c->liveWait == SCWaitLongDog) c->waiting = c->waitTurn = 0;
    if (next == SCWaitSpinner || next == SCWaitChase) c->longDog = {};
    c->liveWait = next;
}
void sc_volume_level(SCCompanion *c, double level) {
    if (c && std::isfinite(level))
        c->volumeCall.next = std::clamp(level, 0., 1.);
}
void sc_request(SCCompanion *c, int32_t id) {
    if (c && (id == SCLoading || id == SCPurr || id == SCMeow || id == SCListen || id == SCRoll ||
              id == SCSpin || id == SCLeft || id == SCRight || id == SCBoth || id == SCSleep ||
              (id >= SCYawn && id <= SCResettle) || id == SCPounce || id == SCPerk ||
              (id >= SCTrip && id <= SCWonder)))
        c->request = id;
}
void sc_tell(SCCompanion *c, SCWorld world) {
    if (c) {
        c->world = world;
        c->desktopTick = true;
    }
}
void sc_make_room(SCCompanion *c, SCPoint seat) {
    if (c && std::isfinite(seat.x) && std::isfinite(seat.y)) {
        c->writing.asked = seat;
        c->writing.wanted = true;
    }
}
void sc_nap_after(SCCompanion *c, double seconds) {
    if (c)
        c->napAfter = seconds > 0 ? sane(seconds, 5., 600., 0.) : 0.;
}
int sc_pop_visible(const SCCompanion *c) {
    return c && c->balloon.time >= Balloon::burst && c->balloon.time < Balloon::back && c->balloon.release == 0;
}
void sc_pop(SCCompanion *c) {
    if (c)
        c->rehearsePop = true;
}
void sc_lure(SCCompanion *c, SCLure lure) {
    if (c && std::isfinite(lure.at.x) && std::isfinite(lure.at.y) && std::isfinite(lure.high) &&
        lure.kind >= SCLureNone && lure.kind <= SCLureBox)
        c->lure = lure;
}
void sc_send(SCCompanion *c, SCErrand errand) {
    if (!c || errand.kind < SCErrandNone || errand.kind > SCErrandWatch)
        return;
    for (const SCPoint p : {errand.at, errand.look, errand.eye})
        if (!std::isfinite(p.x) || !std::isfinite(p.y))
            return;
    c->edgeVisit = {};
    c->errand = errand;
}
void sc_gesture(SCCompanion *c, SCGesture touch) {
    if (!c || !std::isfinite(touch.zoom) || !std::isfinite(touch.turn) || !std::isfinite(touch.slide.x) ||
        !std::isfinite(touch.slide.y) || !std::isfinite(touch.at))
        return;
    c->touch = touch;
}
void sc_enter(SCCompanion *c, SCPoint from) {
    if (c && std::isfinite(from.x) && std::isfinite(from.y)) {
        c->placed = false;
        c->entering = true;
        c->entry = from;
    }
}
double sc_flourish_seconds(int32_t kind) { return flourishSeconds(kind); }
int sc_edge_depart(SCCompanion *c, SCPoint destination) {
    if (!c || !c->model || !c->placed || !std::isfinite(destination.x + destination.y) ||
        c->posing || c->mode != Mode::Stand || c->gait != SCCompanion::Still || c->strike.on || c->holding ||
        c->grasp > .01 || c->queued || c->buttons || c->body.dash.active || c->touch.live ||
        c->balloon.busy() || c->roaming || c->writing.away || c->writing.returning ||
        c->lure.kind != SCLureNone || c->errand.kind != SCErrandNone || c->greeting.active ||
        c->meow >= 0 || c->request >= 0 || c->rehearsePop)
        return 0;
    // At an edge the visible root may be inside the clamped margin.
    // Begin the dash there so the first frame does not jump.
    const Vec at = floorOf(c->shownAt);
    c->feet.carry(at - c->body.root);
    c->body.root = at;
    c->edgeVisit.away = true;
    c->errand = {SCErrandLeave, destination, c->pointer, c->pointer, 0};
    return 1;
}
void sc_edge_pose(SCCompanion *c, int32_t kind, double phase, double side, double idlePhase,
                  SCPoint anchor, double yaw) {
    if (c && c->edgeVisit.away && flourishSeconds(kind) > 0 && fitsSpecies(c->model, kind) &&
        std::isfinite(phase + side + idlePhase + anchor.x + anchor.y + yaw)) {
        c->edgeVisit = {true, kind, std::clamp(phase, 0., 1.), std::clamp(side, -1., 1.),
                        idlePhase - std::floor(idlePhase), yaw, anchor};
    }
}
int sc_edge_away(const SCCompanion *c) { return c && c->edgeVisit.away; }
void sc_sprint_pose(SCCompanion *c, double phase, double speed, SCPoint anchor, double yaw, int32_t finish,
                    double endingPhase) {
    if (!c || !c->model || c->errand.kind != SCErrandLeave || finish < 0 || finish > 3 ||
        !std::isfinite(phase + speed + anchor.x + anchor.y + yaw + endingPhase))
        return;
    auto &e = c->edgeVisit;
    e.away = e.sprint = true;
    e.pose = 0;
    e.finish = finish;
    e.phase = phase - std::floor(phase);
    e.speed = std::clamp(speed, 0., 1.);
    e.endingPhase = std::clamp(endingPhase, 0., 1.);
    e.yaw = yaw;
    e.anchor = anchor;
}
void sc_edge_return(SCCompanion *c) {
    if (!c || !c->edgeVisit.away)
        return;
    if (c->edgeVisit.pose || c->edgeVisit.sprint)
        c->easing.begin(.21);
    c->edgeVisit = {};
    c->errand = {};
}
void sc_flourish(SCCompanion *c, int32_t kind, double side) {
    if (c && flourishSeconds(kind) > 0 && fitsSpecies(c->model, kind) && std::isfinite(side)) {
        c->greeting.request = kind;
        c->greeting.target = std::clamp(side, -1., 1.);
    }
}
int32_t sc_flourish_active(const SCCompanion *c) { return c ? std::max(0, c->greeting.active) : 0; }
int32_t sc_trick_count() { return SCTrickHeartPaws; }
const char *sc_trick_name(int32_t kind) { return tricks::entry(kind).name; }
double sc_trick_seconds(int32_t kind) { return tricks::entry(kind).seconds; }
double sc_trick_peak(int32_t kind) { return tricks::entry(kind).peak; }
void sc_trick(SCCompanion *c, int32_t kind, double side) {
    if (c && c->model && !c->edgeVisit.away && tricks::valid(kind) && std::isfinite(side)) {
        c->greeting.request = -kind;
        c->greeting.target = side < 0 ? -1 : 1;
    }
}
int32_t sc_trick_active(const SCCompanion *c) { return c ? std::max(0, -c->greeting.active) : 0; }
// Read only the interval just posed by greet(). A missed update, a rewind
// or a fresh listener starts silently at the current pose. There is no queue
// to drain after a click, a change of pet, or a spell with sound disabled.
int32_t sc_sound_trick(const SCCompanion *engine, SCTrickSound *track) {
    if (!track) return SCFXNone;
    const int kind = sc_trick_active(engine);
    if (!kind || engine->acting >= 0 || engine->edgeVisit.away) {
        *track = {};
        return SCFXNone;
    }
    const auto &g = engine->greeting;
    const auto heard = *track;
    *track = {kind, g.phase};
    // This is a direct copy of the previous sample on this engine, never
    // a second estimate of phase from wall time.
    if (heard.kind != kind || heard.phase != g.previous || !(g.phase > g.previous))
        return SCFXNone;

    // Contacts and reveals from Tricks.hpp. Even the fastest leap leaves
    // at least 150 ms between cues at double speed before frame rounding.
    struct Beat { double at; SCEffectID sound; };
    static constexpr Beat score[][3] = {
        {},
        {{.283, SCFXRustle}, {.489, SCFXLowPing}, {.670, SCFXHighPing}}, // peek, then reveal
        {{.450, SCFXClap}, {.910, SCFXPaw}},                            // high five, paw down
        {{.259, SCFXPaw}, {.479, SCFXPaw}, {.791, SCFXPaws}},           // diagonal steps
        {{.366, SCFXRustle}, {.845, SCFXPaw}},                          // sweeping bow
        {{.305, SCFXLeap}, {.483, SCFXTwinkle}, {.661, SCFXLand}},     // lift, apex, landing
        {{.428, SCFXRustle}, {.803, SCFXBoop}},                         // wiggle, head tilt
        {{.537, SCFXQuestion}, {.808, SCFXPaws}},                       // wobble, recover
        {{.377, SCFXThird}, {.589, SCFXChord}},                         // gather and offer
    };
    static_assert(std::size(score) == SCTrickHeartPaws + 1);
    for (const auto &beat : score[kind])
        if (g.previous < beat.at && beat.at <= g.phase) return beat.sound;
    return SCFXNone;
}

int32_t sc_motion_progress(const SCCompanion *c, double *phase) {
    if (!phase)
        return 0;
    *phase = 0;
    if (!c)
        return 0;
    if (c->acting >= 0) {
        const int cue = encoreSound(c->actingMeme);
        if (cue) *phase = c->actingMemeAt;
        return cue;
    }
    const auto &e = c->edgeVisit;
    if (e.sprint) {
        *phase = e.endingPhase;
        return e.finish ? SCBrakeFinish + e.finish - 1 : 0;
    }
    if (e.pose) {
        *phase = e.phase;
        return e.pose;
    }
    if (c->greeting.active > 0)
        *phase = c->greeting.phase;
    return sc_flourish_active(c);
}
void sc_pet(SCCompanion *c, double side, double up, double back) {
    if (c && c->posing && std::isfinite(side + up + back)) {
        c->stroke.pending = true;
        c->stroke.point = {std::clamp(side, -1., 1.), std::clamp(up, -1., 1.), std::clamp(back, 0., 1.)};
    }
}
void sc_show(SCCompanion *c, int on, SCPoint eye) {
    if (!c)
        return;
    if (on && !c->posing)
        c->amuseDue = c->now + 9;
    c->posing = on != 0;
    if (std::isfinite(eye.x) && std::isfinite(eye.y))
        c->glass = eye;
}
void sc_take_over(SCCompanion *c, const SCCompanion *from, SCPoint shift) {
    if (!c || !from || c == from || !from->placed || !std::isfinite(shift.x) || !std::isfinite(shift.y))
        return;
    const int mode = c->pointerMode;
    const auto chance = c->closeChance;
    const auto napAfter = c->napAfter;
    const auto dogBubbles = c->dogBubbles;
    const auto *model = c->model;
    *c = *from;
    c->windows.forget();
    c->desktopTick = c->rehearsePop = false;
    c->writing = {};
    c->napAfter = napAfter;
    c->dogBubbles = dogBubbles;
    c->closeChance = chance;
    c->pointerMode = mode;
    if (model)
        sc_use_model(c, model);
    c->travel(shift);
}
SCOutput sc_act(SCCompanion *c, SCOptions o, int32_t clip, double phase, SCPoint anchor, double yaw, double now) {
    return c && clip >= 0 && clip < SCClipCount ? c->perform(o, clip, phase, anchor, yaw, now) : SCOutput{};
}
SCOutput sc_living_act(SCCompanion *c, SCOptions o, const SCLivingActor *frame, double now) {
    if (!c || !frame || frame->clip<0 || frame->clip>=SCClipCount ||
        frame->event<0 || frame->event>=SCLiveEventCount || frame->move<0 || frame->move>SCLiveFollow ||
        !(frame->size>0) || !std::isfinite(frame->anchor.x+frame->anchor.y+frame->size)) return {};
    SCLivingActor f=*frame;
    f.phase=sane(f.phase,0.,1.,0.);
    f.eventPhase=sane(f.eventPhase,0.,1.,0.);
    f.yaw=std::isfinite(f.yaw)?wrap(f.yaw):0.;
    f.side=f.side<0?-1.:1.;
    f.size=o.size=std::clamp(f.size,8.,2000.);
    f.velocity={sane(f.velocity.x,-1.e6,1.e6,0.),sane(f.velocity.y,-1.e6,1.e6,0.)};
    f.lift=sane(f.lift,0.,1.e6,0.);
    auto out=c->perform(o,f.clip,f.phase,f.anchor,f.yaw,now,0,0.,f.side,nullptr,&f);
    out.opacity=sane(f.opacity,0.,1.,1.);
    out.velocity=std::hypot(f.velocity.x,f.velocity.y);
    return out;
}
int32_t sc_roam_meme_count() { return roamActCount(); }
int32_t sc_roam_meme_species(int32_t kind) { return roamActSpecies(kind); }
const char *sc_roam_meme_name(int32_t kind) { return roamActName(kind); }
double sc_roam_meme_seconds(int32_t kind) { return roamActSeconds(kind); }

SCOutput sc_roam_pose(SCCompanion *engine, SCRoamFrame f, SCOptions opt, double t, SCPortrait *picture) {
    if (!engine || !picture || !(f.size > 0) || f.clip < 0 || f.clip >= SCClipCount)
        return {};
    opt.size = f.size;
    f.memePhase = sane(f.memePhase, 0., 1., 0.);
    f.memeSide = sane(f.memeSide, -1., 1., 1.);
    const int act = f.move == SCRoamWatch && f.clip == SCIdle && !f.item && engine->model &&
                    roamActSpecies(f.meme) == int(engine->model->species) ? f.meme : 0;
    f.meme = act;
    if (!act) f.memePhase = 0;
    auto out = engine->perform(opt, f.clip, f.phase, f.anchor, f.yaw, t, act, f.memePhase, f.memeSide, &f);
    out.velocity = f.pace;
    sc_portrait(engine, picture);
    if (act) {
        picture->markCount = 0;
        roamingMarks(*picture, *engine->model, engine->bones, act, f.memePhase, f.memeSide);
    }
    // The lip covers one side. Keep a contact shadow under the paws
    // that still touch the exposed desktop until the hips follow.
    const double visibility = (1 - std::clamp(f.air / f.size * 4., 0., 1.))
                            * (1 - .26 * f.fold) * (1 - f.sink);
    for (int i = 0; i < picture->poolCount; ++i)
        picture->pools[i][4] *= float(visibility);
    if (f.clip == SCSleep)
        out.breath = sc_clip(SCSleep).seconds;
    return out;
}
void sc_model_roam_meme(const SCModel *m, int32_t kind, double phase, double side, double idlePhase,
                        double yaw, double size, SCPortrait *out) {
    if (!out) return;
    std::memset(out, 0, sizeof *out);
    if (!m || roamActSpecies(kind) != int(m->species) || !(size > 0) ||
        !std::isfinite(phase + side + idlePhase + yaw + size)) return;
    idlePhase -= std::floor(idlePhase);
    Pose p = m->at(SCIdle, idlePhase);
    roamAct(p, *m, kind, phase, side);
    const auto expression = roamingFace(p, *m, kind, phase, idlePhase);
    expression.perform(p, *m);
    Bones bones{};
    solve(m->rig, p, bones);
    expression.finish(m->rig, p, bones);
    SCCompanion::paint(*m, p, bones, yaw, size, *out, {SCIdle, idlePhase});
    out->face = expression.material(p);
    out->head = seen(bones[m->rig.head].at, yaw, out->span);
    roamingMarks(*out, *m, bones, kind, phase, side);
}
SCOutput sc_step(SCCompanion *c, SCOptions o, SCInput in) {
    return c ? c->step(o, in) : SCOutput{};
}
SCOutput sc_art_step(SCCompanion *c, SCOptions o, SCInput in) {
    return c ? c->step(o, in, true) : SCOutput{};
}
void sc_portrait(const SCCompanion *c, SCPortrait *out) {
    if (c && out)
        c->portrait(*out);
}
int sc_foresee(const SCCompanion *c, double ahead, SCPortrait *out) {
    return c && out && c->foresee(ahead, *out);
}
void sc_model_sprint(const SCModel *m, double phase, double speed, double yaw, double size, int32_t finish,
                     double endingPhase, SCPortrait *out) {
    if (!out)
        return;
    std::memset(out, 0, sizeof *out);
    if (!m || finish < 0 || finish > 3 || size <= 0 ||
        !std::isfinite(phase + speed + yaw + size + endingPhase))
        return;
    speed = std::clamp(speed, 0., 1.);
    endingPhase = std::clamp(endingPhase, 0., 1.);
    Pose p = finish ? sprintFinish(*m, finish, endingPhase, phase) : sprintPose(*m, phase, speed);
    const auto expression = Expression::sprint(p, m->dog, finish, endingPhase);
    expression.perform(p, *m);
    Bones bones{};
    solve(m->rig, p, bones);
    expression.finish(m->rig, p, bones);
    SCCompanion::paint(*m, p, bones, yaw, size, *out, {finish ? SCIdle : SCRun, phase});
    out->face = expression.material(p);
    SCCompanion::sprintDetails(*m, bones, speed, finish, endingPhase, *out);
}
// A patient paw offer for the creator. Start with the actor's own
// stance, settle over three feet, then turn one wrist toward the camera.
void sc_model_beans(const SCModel *m, double phase, double yaw, double size, SCPortrait *out) {
    if (!out) return;
    *out = {};
    if (!m || !(size > 0) || !std::isfinite(phase + yaw + size)) return;
    const double t = std::clamp(phase, 0., 1.);
    const double lean = detail::eased(0., .72, t);
    const double lift = detail::eased(.15, .94, t);
    const double tilt = detail::eased(.37, 1., t);
    const double tuck = 4 * lean * (1 - lean);
    Pose p = m->at(SCIdle, .062, false);
    p.shiftHip({-.058*lean, .036*lean, -.052*lean-.028*tuck});
    p.shiftChest({-.096*lean, .015*lean, .022*lean-.077*tuck});
    p.head = p.head + V3{-.14*lean, .042*lean, .048*lean-.064*tuck};
    p.face = p.face*(1-lean) + V3{-6.,-6.,-3.}*lean;
    p.gaze = p.gaze*(1.-lean) + V3{.32,.15,.32}*lean;
    p.blink[0] *= 1-lean;
    p.blink[1] *= 1-lean;
    auto &arm = p.legs[ForeLeft];
    const V3 goal = arm.root + V3{.343, -.616, -.055};
    const V3 bend = arm.root + V3{.232, -.144, -.268};
    p.shiftPaw(ForeLeft, (goal-arm.paw)*lift+V3{0.,.02,.09}*(4*lift*(1-lift)));
    arm.bend = arm.bend*(1-lift)+bend*lift;
    arm.toe = arm.toe*(1-tilt) + V3{-106.,-5.,4.}*tilt;
    auto face = Expression::take(p, m->dog, SCIdle, .062);
    face.joy = .36 * lift;
    face.shine = .41 * lift;
    face.perform(p,*m);
    Bones bones{};
    solve(m->rig,p,bones);
    face.finish(m->rig,p,bones);
    SCCompanion::paint(*m,p,bones,yaw,size,*out,{SCIdle,.062});
    out->face = face.material(p);
    out->head = seen(bones[m->rig.head].at,yaw,out->span);
}

void sc_model_trick(const SCModel *m, int32_t kind, double phase, double side, double idlePhase,
                    double yaw, double size, SCPortrait *out) {
    if (!out) return;
    std::memset(out, 0, sizeof *out);
    if (!m || !tricks::valid(kind) || !(size > 0) ||
        !std::isfinite(phase + side + idlePhase + yaw + size)) return;
    idlePhase -= std::floor(idlePhase);
    Pose p = m->at(SCIdle, idlePhase);
    const auto act = tricks::perform(p, *m, kind, phase, side, idlePhase);
    act.face.perform(p, *m);
    Bones bones{};
    solve(m->rig, p, bones);
    act.face.finish(m->rig, p, bones);
    SCCompanion::paint(*m, p, bones, yaw, size, *out, {SCIdle, idlePhase});
    out->face = act.face.material(p);
    out->head = seen(bones[m->rig.head].at, yaw, out->span);
    trickMarks(*out, *m, bones, kind, phase, side);
}
void sc_model_flourish(const SCModel *m, int32_t kind, double phase, double side, double idlePhase,
                       double yaw, double size, SCPortrait *out) {
    if (!out)
        return;
    std::memset(out, 0, sizeof *out);
    if (!m || !fitsSpecies(m, kind) || !std::isfinite(phase + side + idlePhase + yaw + size) || size <= 0)
        return;
    Pose p = m->at(SCIdle, idlePhase - std::floor(idlePhase));
    flourish(p, *m, kind, phase, side);
    const auto expression = Expression::take(p, m->dog, SCIdle, idlePhase - std::floor(idlePhase), kind, phase, side);
    expression.perform(p, *m);
    Bones bones{};
    solve(m->rig, p, bones);
    expression.finish(m->rig, p, bones);
    SCCompanion::paint(*m, p, bones, yaw, size, *out, {SCIdle, idlePhase - std::floor(idlePhase)});
    out->face = expression.material(p);
    out->head = seen(bones[m->rig.head].at, yaw, out->span);
    reactionMarks(*out, *m, bones, kind, phase, side);
}
void sc_model_portrait(const SCModel *m, int32_t clip, double phase, double yaw, double size, SCPortrait *out) {
    if (!m || !out)
        return;
    std::memset(out, 0, sizeof *out);
    Pose p = m->at(clip, phase);
    const auto expression = Expression::take(p, m->dog, clip, phase);
    expression.perform(p, *m);
    Bones bones{};
    solve(m->rig, p, bones);
    expression.finish(m->rig, p, bones);
    SCCompanion::paint(*m, p, bones, yaw, size, *out, {clip, phase});
    out->face = expression.material(p);
    const double span = spanFor(size), tile = sc_tile_for_size(size);
    const SCPoint head = out->head = seen(bones[m->rig.head].at, yaw, span);
    if (clip != SCPurr || m->species == SCSpeciesCat || m->species == SCSpeciesDog)
        performanceMarks(*out, clip, phase, head, tile, m->dog);
    if (clip == SCSleep)
        for (int j = 0; j < 3; j++) {
            const double clock = phase * sc_clip(SCSleep).seconds / 2.2 + j / 3. + .24, age = clock - std::floor(clock);
            add(*out, SCMarkSnooze,
                {head.x + tile * (.166 + .034 * age + .017 * std::sin(pi * age)), head.y - tile * (.127 + .221 * age)},
                2 * tile * (.027 + .026 * age), std::pow(std::sin(pi * age), .55));
        }
    if (clip == SCLoading)
        waitAbove(*out, head, tile, phase * sc_clip(SCLoading).seconds, 1);
}
