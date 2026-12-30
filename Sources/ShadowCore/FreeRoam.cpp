// Free Roam. Coordinates use one unscaled display work area.
// The route, ledge survey and timing follow the Windows Wander planner.
// No system headers or window access. Each host supplies its own surfaces,
// pose renderer and a shuffled queue of Play toys.
#include "ShadowCore.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <iterator>
#include <numeric>
#include <optional>
#include <random>
#include <utility>
#include <vector>

namespace shadow::roaming {
using std::vector;
static double mix(double a, double b, double f) { return a + (b - a) * f; }

struct RoamSettings {
    bool windows = true, play = true, wallpaper = true;
};
struct Surface {
    uintptr_t key;
    SCDisplay box;
    bool perch;
};
struct Ledge {
    uintptr_t key;
    double left, right, y, origin;
};
// Topmost first. Only temporary frame bounds and opaque handles are used.
vector<Ledge> ledges(const vector<Surface> &, SCDisplay work, double size);

class Wander {
  public:
    enum Move { Watch = SCRoamWatch, Walk = SCRoamWalk, Jump = SCRoamJump, Perch = SCRoamPerch,
                Chase = SCRoamChase, Toss = SCRoamToss, Dive = SCRoamDive, Under = SCRoamUnder,
                Emerge = SCRoamEmerge, Nap = SCRoamNap };
    struct Frame {
        Move move = Watch;
        SCPoint anchor{}, ground{}, toy{};
        double size = 0, yaw = 0, phase = 0, age = 0, pace = 0;
        double air = 0, fold = 0, sink = 0, ripple = 0, direction = 1;
        double play = 0, arc = 0, beat = 0, contact = 0;
        int clip = SCIdle;
        uintptr_t ledge = 0;
        bool airborne() const { return move == Jump && air > .001; }
        bool underground() const { return move == Dive || move == Emerge || move == Under; }
    };
    explicit Wander(uint32_t seed) : rng(seed), actorRandom(seed ^ 0x639d1ab7u) {}
    void start(SCDisplay, double size, SCPoint origin, double heading);
    void stop();
    bool active() const { return live; }
    bool fits(SCDisplay, double size) const;
    const Frame &frame() const { return result; }
    bool asks(double now) const;
    void observe(const vector<Surface> &frontToBack, double now);
    void tryMove(Move);
    void enableMemes(int family);
    bool tryMeme(int kind);
    int act = 0;
    double actPhase = 0, actSide = 0;
    int nextToy = SCRoamNone;
    int item = SCRoamNone;
    double ageInMove() const { return elapsed; }
    Frame advance(double dt, double tempo, SCPoint attention, const RoamSettings &, bool littleTricks,
                  std::optional<SCPoint> visiting = {});
    static bool enough(SCDisplay, double size);
    static double fitSize(SCDisplay work, double height) {
        return std::min({height, work.width / 2.65, work.height / 3.15});
    }
  private:
    void begin(Move, double seconds, SCPoint to, uintptr_t key = 0);
    void depart();
    void plan(const RoamSettings &, bool tricks);
    void perform(int kind);
    int drawAct();
    void step(double dt, SCPoint attention, const RoamSettings &, bool tricks, std::optional<SCPoint>);
    bool leap();
    void land();
    void play(bool ball);
    void findEdge();
    SCPoint paperEdge(bool comingOut) const;
    void burrow();
    void walk(std::optional<SCPoint> target = {});
    SCPoint point();
    SCPoint safe(SCPoint p) const;
    double random(double low, double high);
    Frame result;
    std::mt19937 rng;
    // Isolate the toy and route random numbers. Watching a preview cannot
    // spend an automatic turn, and stopping a visit preserves the rotation.
    std::minstd_rand actorRandom;
    struct Deck {
        vector<int> slots;
        int previous = 0, preview = 0;
    };
    std::array<Deck,SCSpeciesCount> decks{};
    int species = -1, invite = 0;
    double nextAct = 0, lead = 0, stageYaw = 0, firstYaw = 0;
    bool live = false, findingPaper = false;
    SCDisplay area{};
    SCPoint first{}, last{}, bend{};
    vector<Ledge> shelves;
    vector<SCDisplay> covered;
    std::optional<Move> request;
    double elapsed = 0, length = 0, nextScan = 0, time = 0, size = 108, heading = 0, stride = 0, lift = 0;
    double turn = 1, lastGlance = -1;
    double paperStride = 0;
    double turning = 0, anticipation = 0, brake = .25;
    double jumpPush = .21, jumpCatch = .22;
    bool slipped = false;
    SCPoint catchPoint{};
    std::array<double,17> arcLength{};
    uintptr_t platform = 0;
    int visits = 0, activity = 0, hops = 0, turnIndex = 0, rest = SCIdle;
    std::array<int, 12> cells{};
};

/// Subtract the portions hidden by a higher window. Keep room for both
/// the head above the title bar and the paws at the two ends of the ledge.
vector<Ledge> ledges(const vector<Surface> &windows, SCDisplay room, double size) {
    vector<Ledge> result;
    if (!Wander::enough(room, size))
        return result;
    for (size_t i = 0; i < std::min<size_t>(64, windows.size()); ++i) {
        const auto &w = windows[i];
        const auto &b = w.box;
        if (!w.perch || !w.key || b.height < .42 * size ||
            b.top < room.top + 1.38 * size || b.top > room.top + room.height - .34 * size)
            continue;
        const double low = std::max(room.left + .94 * size, b.left + .58 * size);
        const double high = std::min(room.left + room.width - .94 * size, b.left + b.width - .58 * size);
        if (high < low)
            continue;
        vector<std::pair<double, double>> spans{{low, high}};
        for (size_t j = 0; j < i && !spans.empty(); ++j) {
            const auto &cover = windows[j].box;
            if (cover.top > b.top + .1 * size || cover.top + cover.height < b.top - 1.18 * size)
                continue;
            const double x = cover.left - .65 * size, y = cover.left + cover.width + .65 * size;
            vector<std::pair<double, double>> exposed;
            for (const auto &[a, z] : spans) {
                if (z < x || a > y)
                    exposed.push_back({a, z});
                else {
                    if (x > a)
                        exposed.push_back({a, x});
                    if (y < z)
                        exposed.push_back({y, z});
                }
            }
            spans = std::move(exposed);
        }
        for (const auto &[a, z] : spans)
            result.push_back({w.key, a, z, b.top - size * .095, b.left});
    }
    return result;
}

namespace {
constexpr double tau = 6.283185307179586;
double ease(double t) { t = std::clamp(t, 0., 1.); return t * t * (3 - 2 * t); }
double distance(SCPoint a, SCPoint b) { return std::hypot(a.x - b.x, a.y - b.y); }
SCPoint between(SCPoint a, SCPoint b, double t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
double facing(SCPoint a, SCPoint b) { return std::atan2(b.x - a.x, (b.y - a.y) / .375); }
double wrap(double x) { return x - std::floor(x); }
constexpr double foreshorten = .374606593415912;
double onGround(SCPoint a,SCPoint b) {return std::hypot(b.x-a.x,(b.y-a.y)/foreshorten);}
double interval(double t,double a,double b){return ease((t-a)/(b-a));}
double pulse(double t,double a,double middle,double b){
    return interval(t,a,middle)*(1-interval(t,middle,b));
}
// Integrate smooth acceleration and braking. A long crossing has a real
// cruising speed, and covers a reproducible distance at any refresh rate.
double journey(double time,double start,double stop,double ramp) {
    const double d=stop-start;
    const double t=std::clamp(time-start,0.,d);
    const double w=std::min(.49*d,ramp);
    const auto travel=[&](double s) { const double u=s/w; return w*u*u*u*(1.-.5*u); };
    if (t<=w) return travel(t)/(d-w);
    if (t>=d-w) return 1.-travel(d-t)/(d-w);
    return (t-.5*w)/(d-w);
}
// Drive the first and last half-step from the shadow's displacement too.
// It has a different origin on either side of the fold.
double paperInset(bool entering,double u) {
    return entering ? .412*(1.-journey(u,.626,1.,.041)) : .481*journey(u,.132,.333,.06);
}
constexpr double stepsPerSize=tau/.88;
// Fraction of a curl that fits on exposed paper. A new covering window
// can shorten the fold even when the pet has started crawling underneath.
double paperRoom(SCPoint p, const SCDisplay &area, double size, const vector<SCDisplay> &covered) {
    const bool left = p.x < area.left + area.width * .5;
    double room = area.width;
    for (const auto &b : covered) {
        if (b.top + b.height <= p.y - 1.26 * size || b.top >= p.y + .79 * size ||
            b.left + b.width <= area.left || b.left >= area.left + area.width)
            continue;
        const double gap = left ? b.left - area.left : area.left + area.width - b.left - b.width;
        room = std::min(room, gap);
    }
    return std::clamp((room - 2.) / (1.1 * size), .0, 1.);
}
} // namespace

double Wander::random(double a, double b) { return std::uniform_real_distribution<>(a, b)(rng); }
bool Wander::enough(SCDisplay room, double height) {
    return height >= 8 && std::isfinite(room.width + room.height + room.left + room.top + height) &&
           room.width >= 2.5 * height && room.height >= 2.8 * height;
}
bool Wander::fits(SCDisplay room, double height) const {
    return live && room.left == area.left && room.top == area.top && room.width == area.width &&
           room.height == area.height && std::abs(size - height) < .1;
}
SCPoint Wander::safe(SCPoint p) const {
    return {std::clamp(p.x, area.left + .94 * size, area.left + area.width - .94 * size),
            std::clamp(p.y, area.top + 1.25 * size, area.top + area.height - .38 * size)};
}
void Wander::stop() {
    item = nextToy = SCRoamNone;
    act = invite = 0;
    actPhase = actSide = 0;
    species = -1;
    live = findingPaper = false;
    shelves.clear();
    covered.clear();
    request.reset();
}
void Wander::start(SCDisplay room, double height, SCPoint origin, double yaw) {
    stop();
    if (!enough(room, height))
        return;
    live = true;
    area = room;
    size = height;
    time = nextScan = stride = 0;
    nextAct = std::uniform_real_distribution<>(5.25, 9.5)(actorRandom);
    lastGlance = -1;
    platform = 0;
    hops = activity = visits = 0;
    turnIndex = int(cells.size());
    std::iota(cells.begin(), cells.end(), 0);
    heading = std::isfinite(yaw) ? std::remainder(yaw,tau) : 0.;
    turning=0;
    result = {};
    result.anchor = result.ground = safe(origin);
    result.size = size;
    result.yaw = heading;
    rest = SCIdle;
    begin(Watch, .42, result.anchor);
}
bool Wander::asks(double now) const { return live && now >= nextScan; }
void Wander::observe(const vector<Surface> &view, double now) {
    if (!live)
        return;
    // Keep hold of the same part of a window when it slides sideways.
    // Use the window edge rather than the exposed span, which changes
    // when a different window crosses in front of it.
    std::optional<double> oldLeft;
    if (platform) for (const auto &s : shelves) if (s.key == platform) {
        oldLeft = s.origin;
        break;
    }
    shelves = ledges(view, area, size);
    covered.clear();
    for (const auto &item : view)
        covered.push_back(item.box);
    nextScan = now + (platform ? .18 : 1.25);
    if (!platform)
        return;
    // Sliding a window a little moves its landing point. Closing, moving
    // it far away or covering the ledge releases the pet without a teleport.
    std::optional<SCPoint> support;
    double closest = 1.45 * size;
    for (const auto &s : shelves) {
        if (s.key != platform)
            continue;
        const double dx = s.origin - oldLeft.value_or(s.origin);
        const double aim = catchPoint.x + dx;
        const double x = std::clamp(aim, s.left, s.right);
        const double gap = std::hypot(aim - x, catchPoint.y - s.y);
        if (gap < closest && std::hypot(last.x-x,last.y-s.y)<1.45*size)
            support = SCPoint{x,s.y}, closest = gap;
    }
    if (support)
        catchPoint = *support;
    else
        depart();
}
SCPoint Wander::point() {
    // Shuffle the destinations, then vary the steps within each cell.
    const auto a = safe({area.left, area.top});
    const auto b = safe({area.left + area.width, area.top + area.height});
    SCPoint best = a;
    double score = -1;
    for (int n = 0; n < 6; ++n) {
        if (turnIndex >= int(cells.size())) {
            std::shuffle(cells.begin(), cells.end(), rng);
            turnIndex = 0;
        }
        const int i = cells[size_t(turnIndex++)];
        const double x = std::clamp((i % 4) / 3. + random(-.088, .088), .025, .975);
        const double y = std::clamp((i / 4) * .5 + random(-.13, .13), .025, .975);
        SCPoint to{a.x + x * (b.x - a.x), a.y + y * (b.y - a.y)};
        const double gap = std::hypot((to.x - result.anchor.x) / (b.x - a.x), (to.y - result.anchor.y) / (b.y - a.y));
        if (gap > score)
            best = to, score = gap;
        if (gap >= .43)
            break;
    }
    return best;
}
void Wander::begin(Move next, double seconds, SCPoint destination, uintptr_t key) {
    act = 0;
    actPhase = actSide = 0;
    first = result.anchor;
    last = safe(destination);
    elapsed = 0;
    length = std::max(.05, seconds);
    result.move = next;
    if (next != Toss && next != Chase)
        item = SCRoamNone;
    platform = key;
    if (key)
        nextScan = 0;
    turn = last.x != first.x ? (last.x < first.x ? -1. : 1.) :
           (first.x > area.left + area.width * .5 ? -1. : 1.);
    slipped = false;
    catchPoint = last;
    if (next == Jump) {
        const double face=std::abs(std::remainder(facing(first,last)-heading,tau));
        jumpPush=.235+.115*face;
        jumpCatch=.242;
        // A cat facing the other way needs a preparatory step before it
        // can launch. Do not shorten the airborne portion to buy that time.
        length = std::min(2.78,length+jumpPush+jumpCatch-.365);
        const double room = std::min(first.y, last.y) - area.top - 1.16 * size;
        lift = std::clamp(size * .65 + .095 * std::abs(last.x - first.x), .16 * size, 1.9 * size);
        lift = std::max(.0, std::min(room, lift));
    }
}
void Wander::walk(std::optional<SCPoint> chosen) {
    auto target = chosen ? *chosen : point();
    const double energy = random(.84,1.12);
    // Alternate a short, curious stroll with a longer run. Measure on
    // the projected floor, so a step away is as long as a step across.
    if (!chosen && activity%4==1) {
        const double gap=onGround(result.anchor,target);
        target=between(result.anchor,target,std::min(1.,2.43*energy*size/std::max(1.,gap)));
    }
    begin(Walk,1.,target);
    const auto middle = between(first, last, .5);
    const auto curl = random(-.175, .175);
    const double dx=last.x-first.x,dy=(last.y-first.y)/foreshorten;
    bend=safe({middle.x-curl*dy,middle.y+curl*dx*foreshorten});
    arcLength[0]=0.;
    SCPoint previous=first;
    for(int i=1;i<int(arcLength.size());++i) {
        const double t=i/double(arcLength.size()-1);
        const auto p=between(between(first,bend,t),between(bend,last,t),t);
        arcLength[i]=arcLength[i-1]+onGround(previous,p);
        previous=p;
    }
    const double gap=arcLength.back()/size;
    const double angle=std::abs(std::remainder(facing(first,bend)-heading,tau));
    anticipation=.064+.152*std::max(0.,angle-.36);
    brake=std::min(.54,.27+.043*gap);
    const double pace=energy*(gap<3.05 ? 1.09 : gap<5.4 ? 2.34 : 3.95);
    length=anticipation+std::clamp(gap/pace+brake,.70,11.);
}
void Wander::land() {
    const auto target = point();
    const auto gap = distance(result.anchor, target);
    const auto to = between(result.anchor, target, std::min(1., 4 * size / std::max(1., gap)));
    begin(Jump, .88, to);
}
void Wander::depart() {
    hops = 0;
    // No invisible platform after a window disappears.
    const auto p = result.anchor;
    begin(Jump, .73, {p.x + turn * .87 * size, std::min(p.y + 2.3 * size, area.top + area.height - .4 * size)});
    slipped=true;
    jumpPush=.066;
    lift=std::min(lift,.066*size);
    length=.704;
}
bool Wander::leap() {
    double best = -1;
    uintptr_t target = 0;
    SCPoint to{};
    for (const auto &edge : shelves) {
        if (edge.key == platform)
            continue;
        const SCPoint at{random(edge.left, edge.right), edge.y};
        const double gap = distance(at, result.anchor) / size;
        if (gap < .85)
            continue;
        const double score = random(.1, .55) + 1 / (1 + std::abs(gap - 4) * .18);
        if (score > best)
            target = edge.key, best = score, to = at;
    }
    if (!target)
        return false;
    const double gap = distance(result.anchor, to) / size;
    begin(Jump, std::clamp(.76 + .069 * gap, .86, 2.55), to, target);
    return true;
}
void Wander::play(bool ball) {
    // Select once, at the start of a play sequence. Keep the original two
    // gestures available to hosts without a toy shelf.
    item = nextToy >= SCRoamBall && nextToy <= SCRoamBox ? nextToy : ball ? SCRoamBall : SCRoamButterfly;
    ball = item == SCRoamBall;
    const double direction = result.anchor.x > area.left + area.width * .5 ? -1 : 1;
    const double dy = result.anchor.y > area.top + area.height * .53 ? -1. : 1.;
    const auto at = result.anchor;
    const double depth = item == SCRoamBox ? .42 : item == SCRoamLaser ? .61 : .264;
    const double wide = item == SCRoamFood ? 2.28 : item == SCRoamBox ? 2.72 : 3.15;
    begin(ball ? Toss : Chase, ball ? 4.8 : 5.1, {at.x + direction * size * wide, at.y + dy * size * depth});
}
// Walk right up to an edge before lifting the paper. Prefer exposed
// wallpaper on the way in, and a different edge on the way back out.
SCPoint Wander::paperEdge(bool comingOut) const {
    const double center = area.left + area.width * .5;
    const auto from = result.anchor;
    // A loose corner needs both the side and the bottom of the sheet.
    // Never open a detached flap halfway up a screen or on a window.
    SCPoint choice{};
    double best = -1e9;
    for (int side : {-1, 1}) {
        const double outer = side < 0 ? area.left : area.left + area.width;
        const SCPoint corner{outer - side * .94 * size, area.top + area.height - .38 * size};
        const double space = paperRoom(corner, area, size, covered);
        const bool opposite = (from.x < center) != (side < 0);
        const double approach = std::abs(from.x - corner.x) / area.width;
        const double score = (space >= .22 ? 3. : 0.) + 1.8 * space +
                             (comingOut ? (opposite ? 2.4 : 0.) : -approach);
        if (score > best) { best = score; choice = corner; }
    }
    return choice;
}
void Wander::findEdge() {
    const auto edge = paperEdge(false);
    if (paperRoom(edge, area, size, covered) < .22) {
        // A maximized window may hide both seams. Keep exploring until
        // a visible piece of the wallpaper is available again.
        walk();
    } else if (distance(result.anchor, edge) <= size * .03) {
        result.anchor = edge;
        burrow();
    } else {
        findingPaper = true;
        walk(edge);
    }
}
void Wander::burrow() {
    paperStride = 0;
    begin(Dive, 2.55, result.anchor);
}
void Wander::enableMemes(int family) {
    if (family < 0 || family >= int(decks.size())) family = -1;
    if (species == family) return;
    species = family;
    invite = 0;
    if (act) {
        rest = SCIdle;
        begin(Watch,.52,result.anchor);
    }
}
int Wander::drawAct() {
    auto &deck = decks[size_t(species)];
    if (deck.slots.empty()) {
        for (int k = 1; k <= sc_roam_meme_count(); ++k)
            if (sc_roam_meme_species(k) == species) deck.slots.push_back(k);
        if (deck.slots.empty()) return 0;
        std::shuffle(deck.slots.begin(), deck.slots.end(), actorRandom);
        // Keep the vector's capacity between draws. A family can gain a
        // performance without changing this bag or truncating its rotation.
        if (deck.slots.size() > 1 && deck.slots.back() == deck.previous)
            std::swap(deck.slots.back(), deck.slots[deck.slots.size()-2]);
    }
    deck.previous = deck.slots.back();
    deck.slots.pop_back();
    return deck.previous;
}
bool Wander::tryMeme(int kind) {
    if (!live || species < 0 || (kind && sc_roam_meme_species(kind) != species)) return false;
    if (!kind) {
        auto &lastKind = decks[size_t(species)].preview;
        for (int n = 0; n < sc_roam_meme_count(); ++n) {
            lastKind = lastKind % sc_roam_meme_count()+1;
            if (sc_roam_meme_species(lastKind) == species) { kind = lastKind; break; }
        }
    }
    if (!kind) return false;
    request.reset();
    invite = kind;
    return true;
}
void Wander::perform(int kind) {
    const double duration = sc_roam_meme_seconds(kind);
    if (!(duration > 0)) return;
    findingPaper = false;
    rest = SCIdle;
    firstYaw = heading;
    const double side = actorRandom() % 2 ? 1. : -1.;
    const bool profile = kind == 4 || kind == 7 || kind == 11;
    stageYaw = side * (kind == 7 ? -.95 : profile ? .862 : .334);
    if (kind == 5) stageYaw = -.20 * side;
    if (kind == 13 || kind == 14) stageYaw = .11 * side;
    if (kind == 17 || kind == 18 || kind == 21 || kind == 24)
        stageYaw = side * (kind == 24 ? .16 : .10);
    if (kind == 19) stageYaw = side * .524;
    if (kind == 25) stageYaw = side * .08;
    if (kind == 26) stageYaw = side * .15;
    if (kind == 27) stageYaw = -.50;
    if (kind == 28) stageYaw = side * -1.15;
    // Face the action. A profile shows the neck, the sweep of a tail or
    // the hind-paw scratch. Short mugging beats are best seen head-on.
    static constexpr double taking[] = {
        .20,.20,-.88,.12, -1.06,-.56,.62,.13, .17,.17,.10,.10,
        .82,.15,-.88,-.67, .78,.93,-.73,-.84, .14,-.70,.40,-.52,
        -.76,-.94,-.17,.19
    };
    if (kind>=29 && kind<29+int(std::size(taking))) {
        const bool fixed = kind==34 || kind==43 || kind==44 || kind==53 || kind==54;
        stageYaw = taking[kind-29]*(fixed?1.:side);
    }
    // Allow enough time for a rear-facing animal to turn toward the viewer.
    lead = .22 + std::abs(std::remainder(stageYaw-firstYaw, tau)) * .183;
    turning=0;
    begin(Watch, lead + duration + .14, result.anchor);
    act = kind;
    actSide = side;
    nextAct = time + length + std::uniform_real_distribution<>(11.4, 19.6)(actorRandom);
}
void Wander::tryMove(Move next) {
    invite = 0;
    if (!live)
        return;
    if (result.underground() || result.move == Jump) {
        request = next;
        return;
    }
    platform = 0;
    findingPaper = false;
    if (next == Jump) {
        hops = 2;
        if (!leap())
            land();
    } else if (next == Dive)
        findEdge();
    else if (next == Chase || next == Toss)
        play(next == Toss);
    else
        walk();
}
void Wander::plan(const RoamSettings &settings, bool tricks) {
    if (request) {
        const auto move = *std::exchange(request, {});
        tryMove(move);
        return;
    }
    if (species >= 0 && tricks && time >= nextAct && !platform && !findingPaper && lastGlance < 0) {
        if (const int kind = drawAct()) { perform(kind); return; }
    }
    const int task = activity++ % 8;
    // A visit includes exploration, two different windows if available,
    // play and a trip under the surface. Pauses vary from visit to visit.
    if ((task == 1 || task == 6) && settings.windows && !shelves.empty()) {
        hops = 1 + (rng() % 2);
        if (leap())
            return;
    }
    if ((task == 2 || task == 5) && settings.play && tricks) {
        play(task == 5);
        return;
    }
    if (task == 3 && settings.wallpaper && tricks) {
        findEdge();
        return;
    }
    if (task == 7 && tricks && ++visits % 2 == 0) {
        begin(Nap, random(10., 16.), result.anchor);
        return;
    }
    walk();
}
Wander::Frame Wander::advance(double dt, double tempo, SCPoint attention, const RoamSettings &settings, bool tricks,
                              std::optional<SCPoint> visiting) {
    if (!live)
        return {};
    double left = std::clamp(dt, .0, .15) * std::clamp(std::sqrt(std::max(.1, tempo)), .72, 1.42);
    if (left==0 && elapsed>0) return result;
    do {
        const auto delta = std::min(left, 1. / 60);
        left -= delta;
        step(delta, attention, settings, tricks, visiting);
    } while (left > 1e-8);
    return result;
}
void Wander::step(double dt, SCPoint attention, const RoamSettings &settings, bool tricks, std::optional<SCPoint> visiting) {
    time += dt;
    elapsed += dt;
    if (!tricks || visiting) invite = 0;
    if (act && !tricks) {
        rest = SCIdle;
        begin(Watch,.52,result.anchor);
    }
    if (invite && !result.underground() && result.move != Jump && !platform)
        perform(std::exchange(invite, 0));
    if (visiting && !result.underground() && result.move != Jump && result.move != Perch) {
        if (lastGlance < 0 || act) {
            findingPaper = false;
            rest = SCPerk;
            begin(Watch, 1.2, result.anchor);
        }
        lastGlance = time;
        attention = *visiting;
        elapsed = std::min(elapsed, .98);
    } else if (time - lastGlance > .3)
        lastGlance = -1;
    if (elapsed >= length) {
        const Move move = result.move;
        const auto idle = [&] {
            const int choices[]{SCIdle, SCSit, SCListen, SCGroom, SCScratch, SCStretch, SCTailChase, SCPerk};
            rest = choices[rng() % ((tricks && rng() % 2) ? std::size(choices) : 3)];
            const double linger = random(1.7, 3.8);
            begin(Watch, std::max(linger, !sc_clip(rest).loops ? sc_clip(rest).seconds+.25 : 0.), result.anchor);
        };
        if (move == Walk && std::exchange(findingPaper, false) && settings.wallpaper && tricks &&
            paperRoom(last, area, size, covered) >= .22) {
            result.anchor = last;
            burrow();
        } else if (move == Dive) {
            const auto to = paperEdge(true);
            // A diagonal pair lands every half stride. Keep velocity low
            // enough to finish the swing on a 30 Hz screen. A same-edge
            // trip uses the same stride length going out and coming back.
            const bool returning = std::abs(to.x-result.anchor.x) < .01*size;
            const double span = returning ? std::min(3.28, (area.width/size-1.88)*.49)
                                          : std::abs(to.x-result.anchor.x)/size;
            begin(Under, std::max(2.24, span*(returning ? 2. : 1.)/2.12 + (returning ? 1.41 : .73)), to);
            bend = safe({first.x+turn*size*span,first.y});
        } else if (move == Under)
            begin(Emerge, 2.15, last);
        else if (move == Jump && platform) {
            const auto target=catchPoint;
            begin(Perch, random(2.05, 3.1), target, platform);
        } else if (move == Perch) {
            if (!settings.windows || hops-- <= 0 || !leap())
                land();
        } else if (move == Watch)
            plan(settings, tricks);
        else
            idle();
    }
    const double u = std::clamp(elapsed / length, 0., 1.);
    const auto previous = result.anchor;
    Frame f{};
    f.size = size;
    f.age = time;
    f.move = result.move;
    f.direction = turn;
    f.ledge = platform;
    f.anchor = first;
    const auto curve = [&](double k) { return between(between(first, bend, k), between(bend, last, k), k); };
    const auto turnToward = [&](double goal,double limit) {
        if (!std::isfinite(goal) || dt<=0) return;
        double delta = std::remainder(goal-heading,tau);
        if (std::abs(delta)>3.02 && std::abs(turning)>.5 && delta*turning<0)
            delta=std::copysign(tau-std::abs(delta),turning);
        const double desired=delta;
        const double aim=std::clamp(9.2*desired,-limit,limit);
        const double next=turning+(aim-turning)*(1.-std::exp(-dt*19));
        double step=.5*(turning+next)*dt;
        if (step*delta>0 && std::abs(step)>std::abs(delta)) {
            step=delta;
            turning=0;
        } else turning=next;
        heading=std::remainder(heading+step,tau);
    };
    const auto turnTo = [&](SCPoint look, double speed, bool watch = false) {
        if (onGround(f.anchor,look)<.04*size) { turnToward(heading,speed); return; }
        const double a = facing(f.anchor, look);
        // Looking behind a seated pet should not spin him around whenever
        // the cursor crosses the vertical centre of the other display.
        const double to = watch ? (std::abs(a)>2.68 && std::abs(heading)>.12 ?
            std::copysign(1.18,heading) : std::clamp(a * .68, -1.33, 1.33)) : a;
        turnToward(to,speed);
    };
    auto loop = [&](int clip, double pace = 1., double start=0.) {
        f.clip = clip;
        const auto info=sc_clip(clip);
        const double phase=std::max(0.,elapsed-start)*pace/std::max(info.seconds,.1);
        f.phase=info.loops ? wrap(phase) : std::min(1.,phase);
    };
    // Keep a real support pattern under all three gait labels. Phase
    // advances with distance, even when the person changes playback speed.
    const auto feet = [&] {
        const double d=onGround(f.anchor,previous);
        f.pace=dt>0 ? d/dt : 0.;
        const double velocity=f.pace/size;
        const bool wasRunning=result.clip==SCRun;
        const bool running=velocity>(wasRunning?1.54:1.87);
        const double shortStep=1.-interval(velocity,.23,.72);
        const double step=running ? 1.077*(1.+.08*interval(velocity,3.,4.5))
                                  : .4296*(1.-.51*shortStep);
        // At very high speeds take longer bounds instead of flickering
        // between support feet on successive frames.
        const double advance=std::min(dt*(running?4.6:4.25),d/(size*step));
        if (velocity<.076 || (velocity<.12 && result.clip==SCIdle)) {
            loop(SCIdle);
            return;
        }
        f.clip = running ? SCRun : velocity>1.02 ? SCTrot : SCWalk;
        stride=wrap(stride+advance);
        f.phase=stride;
    };
    if (platform && (f.move==Perch || f.move==Jump)) {
        // Smooth survey updates before evaluating the parabola. A window
        // move halfway through the jump must not displace the pet at once.
        const double rate=f.move==Perch ? 21. : 13.;
        last=between(last,catchPoint,1-std::exp(-rate*dt));
    }
    switch (f.move) {
    case Watch:
    case Perch: {
        if (act) {
            actPhase = std::clamp((elapsed-lead) / sc_roam_meme_seconds(act), 0., 1.);
            heading = std::remainder(firstYaw + std::remainder(stageYaw-firstYaw,tau) *
                                     ease(std::clamp(elapsed/lead, 0., 1.)), tau);
            loop(SCIdle,.90);
            break;
        }
        if (f.move == Perch)
            f.anchor = between(previous, last, 1. - std::exp(-dt * 14.));
        const bool perched=f.move==Perch;
        if (perched && dt>0) f.pace=distance(f.anchor,previous)/dt;
        const int action=perched ? SCSit:rest;
        // The pet settles its hindquarters before sitting. Start a clean
        // departure while the last part of the perch is still supported.
        if (action==SCSit) {
            const double down=perched?.55:.65,up=perched?.42:.39;
            if (elapsed<down) { f.clip=SCLower; f.phase=elapsed/down; }
            else if (elapsed>length-up) { f.clip=SCRise; f.phase=(elapsed-length+up)/up; }
            else loop(SCSit,.91,down);
        } else if (!sc_clip(action).loops && elapsed > sc_clip(action).seconds) {
            loop(SCIdle,1.,sc_clip(action).seconds);
        } else loop(action,sc_clip(action).loops ? .90:1.);
        turnTo(attention,perched ? 2.55 : 3.35,true);
        break;
    }
    case Walk: {
        const double travelled=journey(elapsed,anticipation,length,brake);
        const double d=travelled*arcLength.back();
        const int to=std::clamp(int(std::upper_bound(arcLength.begin(),arcLength.end(),d)-arcLength.begin()),
                                1,int(arcLength.size()-1));
        const double along=(d-arcLength[to-1])/std::max(.00001,arcLength[to]-arcLength[to-1]);
        const double k=std::clamp((to-1+along)/(arcLength.size()-1),0.,1.);
        f.anchor=curve(k);
        const double forecast=std::min(1.,k+.073);
        const auto left=between(first,bend,forecast),right=between(bend,last,forecast);
        if (onGround(left,right)>.001) turnToward(facing(left,right),6.5);
        feet();
        break;
    }
    case Jump: {
        const double duration=length-jumpPush-jumpCatch;
        const double k=std::clamp((elapsed-jumpPush)/duration,0.,1.);
        f.ground=between(first,last,k);
        f.anchor=f.ground;
        const double apex=std::min(first.y,last.y)-lift;
        const double up=std::sqrt(std::max(0.,first.y-apex));
        const double down=std::sqrt(std::max(0.,last.y-apex));
        const double vertical=(up+down)*k-up;
        if (k>0 && k<1) f.anchor.y=apex+vertical*vertical;
        f.air=std::max(0.,f.ground.y-f.anchor.y);
        f.clip=SCPounce;
        const double settle=std::max(0.,elapsed-length+jumpCatch)/jumpCatch;
        if (k==0) {
            const double crouch=elapsed/jumpPush;
            f.phase=slipped ? .151+.069*crouch : .22*(.54*crouch+.46*crouch*crouch);
        } else if(k<1) f.phase=.22+k*.46;
        else f.phase=.68+.319*settle;
        f.contact=k>=1 ? 1-ease(settle) : 0.;
        f.pace = k>0 && k<1 ? distance(first,last)/duration:0.;
        // Keep facing the landing through the shoulder compression. The
        // old zero-length target on touchdown abruptly pointed straight out.
        turnToward(facing(first,last),slipped ? 4.1:7.5);
        break;
    }
    case Chase:
    case Toss: {
        const double t = elapsed;
        const auto paw = turn > 0 ? SCLeft : SCRight;
        const auto other = turn > 0 ? SCRight : SCLeft;
        f.play = interval(t,0,.21) * (1.-interval(t,length-.33,length));
        const auto pose = [&](int clip,double start,double end) {
            f.clip = clip;
            f.phase = (t-start)/(end-start);
        };
        const auto travel = [&](double start,double end,double from,double to,double ramp) {
            f.anchor = between(first,last,mix(from,to,journey(t,start,end,ramp)));
            feet();
        };
        const auto bound = [&](double start,double launch,double land,double end,
                               double from,double to,double apex,int clip = SCPounce) {
            const double k = std::clamp((t-launch)/(land-launch),0.,1.);
            f.ground = between(first,last,mix(from,to,k));
            const double clearance = std::max(0., f.ground.y-area.top-(clip == SCLeap ? 1.24:1.02)*size);
            f.air = std::min(apex*size,clearance)*4*k*(1-k);
            f.anchor = {f.ground.x, f.ground.y-f.air};
            const double liftOff = clip == SCLeap ? .185:.22;
            const double strike = clip == SCLeap ? .655:.68;
            f.clip = clip;
            if (t < launch) f.phase = liftOff*(t-start)/(launch-start);
            else if (t < land) f.phase = mix(liftOff,strike,k);
            else f.phase = mix(strike,1.,(t-land)/(end-land));
            f.pace = k>0 && k<1 ? onGround(first,last)*std::abs(to-from)/(land-launch) : 0.;
        };
        const auto prop = [&](SCPoint base,double across,double height) {
            f.toy = {base.x+turn*size*across, base.y-size*height};
        };
        const auto hit = [&](double when) {
            return pulse(t,when-.035,when+.012,when+.216);
        };
        const double line = facing(first,last);
        // Steering in the travel direction and looking at a toy are separate
        // jobs. Looking up at a bubble should not spin the pet away from it.
        const auto lookAhead = [&](double close, double facingSide = 1.22) {
            turnToward(mix(line,turn*facingSide,close),6.7);
        };
        if (item == SCRoamBox) {
            // The box stays put. Launch from a low stalk, disappear behind
            // its front panel, inspect the rim and vault out the other way.
            f.toy = last;
            if (t<.36) loop(SCStalk,.74);
            else if (t<1.62) bound(.36,.61,1.38,1.62,0.,1.,.74);
            else if (t<3.59) {
                f.anchor = last;
                pose(SCPeek,1.62,3.59);
            } else if (t<4.84) bound(3.59,3.83,4.50,4.84,1.,.47,.43,SCLeap);
            else { f.anchor = between(first,last,.47); loop(SCIdle,1.,4.84); }
            f.contact = std::max(hit(1.38),.61*hit(3.83));
            f.beat = interval(t,3.83,4.50);
            double aim = mix(line,turn*.12,interval(t,1.38,1.99));
            aim -= turn*.41*pulse(t,2.13,2.49,2.98);
            aim = mix(aim,-turn*1.47,interval(t,3.09,3.68));
            turnToward(aim,6.3);
        } else if (item == SCRoamFood) {
            // Take a moment to smell the treat. Three real bites remove
            // three portions, with a small hold before the lip lick.
            prop(last,.371,-.085);
            if (t<.39) loop(SCListen);
            else if (t<1.76) travel(.39,1.76,0.,1.,.31);
            else {
                f.anchor = last;
                if (t<2.05) loop(SCStalk,.72,1.76);
                else if (t<4.26) { f.clip = SCEat; f.phase = wrap((t-2.05)*3/2.21); }
                else pose(SCYum,4.26,5.10);
            }
            f.beat = .345*interval(t,2.26,2.48)+.337*interval(t,3.01,3.23)+.318*interval(t,3.72,3.98);
            f.play *= 1.-interval(t,3.90,4.17);
            lookAhead(interval(t,1.40,1.86),1.21-.47*interval(t,4.17,4.94));
        } else if (item == SCRoamMouse) {
            // The key turns before the mouse runs. It coasts, pauses to
            // wind back up, then darts out of reach until the low pounce.
            const double roll = .43*journey(t,.45,1.31,.155)+.57*journey(t,1.97,2.94,.16);
            const double wiggle = (.057*std::sin(11*t)+.035*std::sin(17*t))*
                                  (pulse(t,.38,.75,1.51)+pulse(t,1.92,2.40,3.10));
            prop(between(first,last,roll),.45-.092*interval(t,2.93,3.33),-.035+wiggle);
            f.beat = .83*interval(t,0.,.49)+1.56*roll+.24*interval(t,1.61,1.95);
            if (t<.76) loop(SCStalk,.93);
            else if (t<1.71) travel(.76,1.71,0.,.43,.22);
            else if (t<2.38) { f.anchor = between(first,last,.43); loop(SCListen,.91,1.71); }
            else if (t<3.58) bound(2.38,2.63,3.34,3.58,.43,1.,.32);
            else { f.anchor = last; loop(SCPerk,.93,3.58); }
            f.contact = hit(3.34);
            f.play *= 1.-interval(t,3.70,4.26);
            lookAhead(interval(t,2.97,3.42),1.36-.54*interval(t,3.74,4.63));
        } else if (item == SCRoamLaser) {
            // Flick, freeze, evade the first paw and disappear under both.
            const double spot = .4*interval(t,.36,.57) + .22*interval(t,1.66,1.84) -
                                .11*interval(t,1.96,2.10) + .49*interval(t,2.19,2.48);
            const double swerve = .165*pulse(t,.45,.71,1.15) - .18*pulse(t,1.64,1.87,2.12) +
                                  .137*pulse(t,2.16,2.50,3.12);
            prop(between(first,last,spot),.414+.025*std::sin(9.*t),-.028+swerve);
            f.beat = std::sin(19*t);
            if (t<.60) loop(SCStalk);
            else if (t<1.31) travel(.60,1.31,0.,.4,.17);
            else if (t<1.87) { f.anchor = between(first,last,.4); pose(paw,1.31,1.87); }
            else if (t<2.18) { f.anchor = between(first,last,.4); loop(SCStalk,.9,1.87); }
            else if (t<3.37) travel(2.18,3.37,.4,1.,.26);
            else {
                f.anchor = last;
                if (t<4.02) pose(SCBoth,3.37,4.02);
                else loop(SCListen,1.,4.02);
            }
            f.contact = std::max(.69*hit(1.56),hit(3.68));
            f.play *= 1.-interval(t,3.67,3.85);
            lookAhead(pulse(t,1.04,1.53,2.13)+interval(t,3.08,3.56),1.29-.51*interval(t,4.,4.95));
        } else if (item == SCRoamBubbles) {
            // A light high swat, a two-paw pop after a dash and one final
            // catch. Each pop time corresponds to the peak of its own paw.
            const double drift = .47*journey(t,.90,1.86,.24)+.53*journey(t,2.48,3.61,.31);
            const double up = .207+.058*std::cos(4.6*t)+.222*pulse(t,.94,1.38,2.30)
                              +.36*pulse(t,2.50,3.07,4.14);
            prop(between(first,last,drift),.504+.029*std::sin(3.18*t),up);
            if (t<.70) loop(SCListen,.87);
            else if (t<1.27) pose(paw,.70,1.27);
            else if (t<2.19) travel(1.27,2.19,0.,.47,.21);
            else if (t<2.92) { f.anchor = between(first,last,.47); pose(SCBoth,2.19,2.92); }
            else if (t<3.96) travel(2.92,3.96,.47,1.,.25);
            else {
                f.anchor = last;
                if (t<4.61) pose(other,3.96,4.61);
                else loop(SCPerk,.8,4.61);
            }
            f.contact = std::max({hit(.86),hit(2.39),hit(4.14)});
            lookAhead(1.-pulse(t,1.,1.61,2.23)-pulse(t,2.61,3.39,3.97),1.035+.286*interval(t,3.30,4.02));
        } else if (item == SCRoamFeather) {
            // The shaft arcs up from each stroke and flutters back to earth.
            const double glide = .49*journey(t,.81,1.43,.25)+.51*journey(t,1.45,2.83,.39);
            const double fan = pulse(t,.78,1.22,3.22)+.78*pulse(t,3.23,3.72,4.91);
            const double drop = 1.-interval(t,.06,.78);
            const double up = .273+.28*drop+.61*fan+
                              .046*std::sin(8*t)*fan-.218*interval(t,4.27,4.92);
            prop(between(first,last,glide),.56+.19*drop+fan*(.222+.173*std::sin(5.2*t)),up);
            if (t<.61) loop(SCIdle);
            else if (t<1.22) pose(paw,.61,1.22);
            else if (t<2.98) travel(1.22,2.98,0.,1.,.41);
            else {
                f.anchor = last;
                if (t<3.81) pose(SCBoth,3.00,3.81);
                else loop(SCListen,.81,3.81);
            }
            f.contact = .62*std::max(hit(.78),hit(3.23));
            lookAhead(1.-pulse(t,1.08,1.89,3.12),.967);
        } else if (item == SCRoamButterfly) {
            // A high miss and a gentle landing on the nose. The wings
            // slow down during the pause, then open as it lifts away.
            const double flutter = .51*journey(t,.54,1.46,.35)+.49*journey(t,1.89,2.84,.27);
            const double rest = interval(t,3.05,3.82)-interval(t,4.43,5.02);
            const double escape = interval(t,4.46,5.08);
            const double high = pulse(t,1.76,2.59,3.88);
            const double up = .52 + .51*high + (.089*std::sin(6*t)+.069*std::sin(3*t))*(1.-rest)
                              +.44*escape-.14*rest;
            prop(between(first,last,flutter),.645+.075*std::sin(4.7*t)*(1.-rest)-.193*rest+.52*escape,up);
            f.beat = mix(std::cos(17.4*t+.71*std::sin(4.1*t)), .33+.18*std::sin(5*t), rest);
            if (t<.79) loop(SCListen,.96);
            else if (t<1.87) travel(.79,1.87,0.,.51,.27);
            else if (t<2.07) { f.anchor = between(first,last,.51); loop(SCStalk,.8,1.87); }
            else if (t<3.42) bound(2.07,2.36,3.06,3.42,.51,1.,.33,SCLeap);
            else { f.anchor = last; loop(SCIdle,.78,3.42); }
            lookAhead(interval(t,2.72,3.62),.97);
        } else {
            // A firm kick, three diminishing rebounds and a pounce. Keep
            // the ball's angular velocity proportional to its ground travel.
            const double flight = t-.66;
            const double coast = 1.-std::pow(1.-std::clamp(flight/1.52,0.,1.),1.47);
            const double tap = 1.-std::pow(1.-std::clamp((t-2.65)/1.23,0.,1.),1.79);
            double bounce = 0;
            for (const auto &[at, span] : {std::pair{.0,.66}, {.66,.4125}, {1.0725,.2578125}, {1.3303125,.1611328125}}) {
                const double x = std::clamp(flight-at,0.,span);
                bounce += 3.8*x*(span-x);
            }
            f.arc = size*(bounce+.77*tap*(1.-tap));
            prop(between(first,last,coast),.516-.48*tap,f.arc/size-.024-.148*tap);
            f.beat = turn*(distance(first,last)/size*coast*6.32-tap*3.4);
            f.contact = std::max(hit(.66),hit(2.65));
            if (t<.39) loop(SCStalk,.8);
            else if (t<.95) pose(paw,.39,.95);
            else if (t<1.61) travel(.95,1.61,0.,.52,.155);
            else if (t<2.34) bound(1.61,1.76,2.16,2.34,.52,1.,.26);
            else {
                f.anchor = last;
                if (t<2.97) pose(SCBoth,2.34,2.97);
                else loop(SCListen,.88,2.97);
            }
            lookAhead(1.-pulse(t,.64,1.29,2.44),1.23-.92*interval(t,2.72,3.90));
        }
        f.toy.x = std::clamp(f.toy.x,area.left+.185*size,area.left+area.width-.185*size);
        f.toy.y = std::clamp(f.toy.y,area.top+.19*size,area.top+area.height-.17*size);
        break;
    }
    case Dive:
    case Emerge: {
        const bool entering = f.move == Dive;
        f.anchor = last;
        f.direction = f.anchor.x < area.left + area.width * .5 ? -1 : 1;
        const double room = paperRoom(f.anchor, area, size, covered);
        // One deliberate hook and a held opening. Raise the paper first,
        // then duck inside and let the edge settle over the back and tail.
        if (entering) {
            f.fold=room*(.263*journey(u,.158,.208,.016)+.292*interval(u,.201,.335)
                         +.438*interval(u,.333,.426))
                       *(1.-journey(u,.597,.867,.097));
            f.sink=.11*interval(u,.371,.498)+.75*journey(u,.456,.758,.103)
                  +.14*interval(u,.715,.862);
            f.ripple=interval(u,.565,.804);
            f.clip=SCDuck;
            f.phase=.035+.77*interval(u,.062,.785);
            turnToward(f.direction*(1.48+1.17*interval(u,.400,.722)),6.35);
        } else {
            f.fold=room*(.961*journey(u,.003,.197,.066)*(1.-interval(u,.661,.909))
                       -.13*interval(u,.402,.648)*(1.-interval(u,.661,.909)));
            f.sink=1.-.668*journey(u,.018,.316,.108)
                      -.332*journey(u,.464,.808,.123);
            f.ripple=1.-interval(u,.166,.330);
            f.clip=SCPeek;
            f.phase=.16+.36*interval(u,.093,.419)+.463*interval(u,.432,.99);
            const double look=-f.direction*(1.44-.39*pulse(u,.158,.363,.634)-1.01*interval(u,.577,.937));
            if (u<.053) {heading=look; turning=0;}
            else turnToward(look,6.1);
        }
        f.sink=std::clamp(f.sink,0.,1.);
        f.fold=std::min(room,f.fold);
        f.beat=paperStride+(entering ? -1. : 1.)*paperInset(entering,u)*stepsPerSize;
        break;
    }
    case Under: {
        // Drive the gait from horizontal displacement alone. The bottom
        // arc is a slight climb, without independent sideways skating.
        const bool returning=first.x==last.x;
        const double leg=returning ? (u<.5 ? 2.*u : 2.-2.*u) : u;
        // The first half-step is already under the paper. Do not
        // brake a second time and hang with all four paws extended.
        const double easeTime=(returning ? 1.36 : .208)/length;
        const double k=journey(leg,0.,1.,easeTime);
        f.anchor=between(first,returning ? bend : last,k);
        const double rise=std::min(.79,.144*std::abs(bend.x-first.x)/size);
        f.anchor.y-=rise*size*std::sin(.5*tau*k);
        f.anchor=safe(f.anchor);
        const double step=std::abs(previous.x-f.anchor.x);
        paperStride+=std::min(19.35*dt,step*stepsPerSize/size);
        f.beat=paperStride;
        f.direction=returning ? turn*(1.-2.*interval(elapsed,length*.5-.33,length*.5+.33)) : turn;
        f.ripple=1;
        // Occlude the travelling bump underneath application windows.
        // The opening itself never changes a window's stacking order.
        for (const auto &b : covered) {
            const double dx = std::max(b.left - f.anchor.x, f.anchor.x - b.left - b.width);
            const double dy = std::max(b.top - f.anchor.y, f.anchor.y - b.top - b.height);
            const double surface = ease((std::max(dx, dy) / size + .08) / .47);
            const double entering = ease(std::min(u, 1 - u) / .15);
            f.ripple = std::min(f.ripple, 1 - (1 - surface) * entering);
        }
        f.sink = 1;
        loop(SCWalk);
        f.pace = step / std::max(dt, .001);
        break;
    }
    case Nap:
        if (elapsed < .68) { f.clip = SCLower; f.phase = elapsed/.68; }
        else if (elapsed < 2.44) { f.clip = SCLie; f.phase = (elapsed-.68)/1.76; }
        else if (elapsed > length-2.17) { f.clip = SCWake; f.phase = (elapsed-length+2.17)/2.17; }
        else loop(SCSleep,1.,2.44);
        break;
    }
    f.phase = std::clamp(f.phase, .0, .99999);
    f.yaw = heading;
    if (f.move != Jump && f.air <= .00001)
        f.ground = f.anchor;
    result = f;
}

} // namespace shadow::roaming

struct SCRoam {
    explicit SCRoam(uint32_t seed) : route(seed) {}
    shadow::roaming::Wander route;
    int request = -1;
};

SCRoam *sc_roam_create(uint32_t seed) { return new SCRoam(seed); }
void sc_roam_destroy(SCRoam *r) { delete r; }
double sc_roam_fit(SCDisplay work, double height) {
    using shadow::roaming::Wander;
    const auto size = Wander::fitSize(work, height);
    return Wander::enough(work, size) ? size : 0;
}
int sc_roam_fits(const SCRoam *r, SCDisplay work, double size) { return r && r->route.fits(work, size); }
void sc_roam_start(SCRoam *r, SCDisplay work, double size, SCPoint origin, double yaw) {
    if (!r) return;
    r->request = -1;
    r->route.start(work, size, origin, yaw);
}
void sc_roam_stop(SCRoam *r) {
    if (r) r->route.stop();
}
int sc_roam_asks(const SCRoam *r, double now) { return r && r->route.asks(now); }
void sc_roam_observe(SCRoam *r, const SCRoamSurface *view, int32_t count, double now) {
    if (!r || !r->route.active()) return;
    std::vector<shadow::roaming::Surface> stack;
    if (view) {
        for (int i = 0; i < std::min<int32_t>(count, 64); ++i) {
            const auto &b = view[i].box;
            if (b.width > 0 && b.height > 0 && std::isfinite(b.left + b.top + b.width + b.height))
                stack.push_back({view[i].key, b, !!view[i].perch});
        }
    }
    r->route.observe(stack, now);
}
void sc_roam_try(SCRoam *r, int32_t move) {
    if (r && move >= SCRoamWatch && move <= SCRoamNap)
        r->request = move;
}
void sc_roam_memes(SCRoam *r, int32_t species) {
    if (r) r->route.enableMemes(species);
}
int sc_roam_try_meme(SCRoam *r, int32_t kind) {
    if (!r || !r->route.tryMeme(kind)) return 0;
    r->request = -1;
    return 1;
}
SCRoamFrame sc_roam_advance(SCRoam *r, double dt, double tempo, SCPoint attention, SCRoamOptions options) {
    using namespace shadow::roaming;
    if (!r || !r->route.active() || !std::isfinite(dt + tempo)) return {};
    auto &route = r->route;
    route.nextToy = options.nextToy;
    if (r->request >= 0)
        route.tryMove(static_cast<Wander::Move>(std::exchange(r->request, -1)));
    const RoamSettings settings{!!options.windows, !!options.play, !!options.wallpaper};
    const auto f = route.advance(dt, tempo, attention, settings, !!options.tricks,
                                options.visiting ? std::make_optional(options.visitor) : std::nullopt);
    return {f.move, f.clip, route.item, f.ledge, f.anchor, f.ground, f.toy, f.size, f.yaw, f.phase,
            f.age, f.pace, f.air, f.fold, f.sink, f.ripple, f.direction, f.play, f.arc, f.beat,
            f.contact, route.ageInMove(), route.act, route.actPhase, route.actSide};
}

SCRoamPaper sc_roam_paper(SCRoamFrame f) {
    using namespace shadow::roaming;
    if (!(f.size>0.) || !std::isfinite(f.size+f.elapsed+f.age+f.fold+f.direction+f.sink+f.beat)) return {};
    const bool in=f.move==SCRoamDive, out=f.move==SCRoamEmerge;
    if (!in && !out && f.move!=SCRoamUnder) return {};
    const double side=f.direction<0 ? -1. : 1.;
    const double u=std::clamp(f.elapsed/(in ? 2.55 : 2.15),0.,1.);
    SCRoamPaper p{};
    const double cycle=f.beat;
    if (!std::isfinite(cycle)) return {};
    p.tread=std::remainder(cycle,tau);
    p.heading=in ? -side : out ? side : std::clamp(f.direction,-1.,1.);
    if (in || out) {
        p.curl=std::clamp(f.fold,0.,1.);
        // All four feet stay inside the display. The tip rises with the
        // wrist. Only the returning sheet can hide the visible actor.
        if (in) {
            p.dx=side*(.437*journey(u,.013,.169,.061)-.178*interval(u,.198,.34)
                        +.244*journey(u,.379,.644,.096));
            p.dy=.105*interval(u,0.,.159)*(1.-interval(u,.202,.35))
                 +.078*interval(u,.339,.438)*(1.-interval(u,.459,.586))
                 -.143*journey(u,.489,.771,.109);
            p.pinch=.062*journey(u,.16,.205,.016)+.281*interval(u,.203,.335)
                      +.336*journey(u,.352,.511,.062)+.51*interval(u,.638,.811)
                      +.661*interval(u,.757,.856);
            p.pressureX=side*paperInset(true,u);
            p.pressureY=-.068*(1.-interval(u,.703,.997));
        } else {
            p.dx=side*(.504-.142*interval(u,.08,.30)-.362*journey(u,.478,.812,.113));
            p.dy=-.06*(1.-interval(u,.1,.34));
            // The last subtraction can land one ulp below a closed edge.
            p.pinch=std::max(0.,1.24-.66*journey(u,.036,.255,.077)
                      -.199*interval(u,.326,.55)-.381*interval(u,.527,.891));
            p.pressureX=side*paperInset(false,u);
            p.pressureY=-.065*interval(u,.104,.26);
        }
    }
    return p;
}

int sc_roam_resting(SCRoamFrame f) {
    // A stationary root can still be in the middle of a very fast action.
    if (f.meme || f.elapsed < .72 || f.pace > .025*f.size) return 0;
    if (f.move == SCRoamNap) return f.clip == SCSleep;
    return (f.move == SCRoamWatch || f.move == SCRoamPerch) &&
           (f.clip == SCIdle || f.clip == SCSit);
}

SCRoamProp sc_roam_prop(SCRoamFrame f, const SCPortrait *pose, int32_t index) {
    using namespace shadow::roaming;
    if (!(f.size > 0) || !f.item || index < 0 || index > (f.item == SCRoamBubbles ? 2 : 0))
        return {};
    const double t = f.elapsed, size = f.size, side = f.direction;
    SCRoamProp prop{{f.toy.x-f.anchor.x, f.toy.y-f.anchor.y}, 1, 1, 0, 0};
    auto &at = prop.offset;
    double reach = 0, radius = .1;
    switch (f.item) {
    case SCRoamBall:
        radius = 15./108.;
        reach = std::max(pulse(t,.42,.66,.90), pulse(t,2.41,2.65,2.89));
        break;
    case SCRoamButterfly:
        if (pose && pose->span>0) {
            const auto nose = SCPoint{pose->head.x+side*.246*size, pose->head.y+.018*size};
            at = between(at,nose,interval(t,3.11,3.80)-interval(t,4.34,4.94));
        }
        break;
    case SCRoamFeather:
        prop.twist = side * (.33*std::sin(t*5.7) + 1.23*pulse(t,.10,.78,1.59)
                                    + 1.16*pulse(t,2.51,3.23,4.02));
        reach = std::max(pulse(t,.51,.78,1.08), pulse(t,2.99,3.23,3.60));
        radius = .035;
        break;
    case SCRoamBubbles: {
        // The next bubble drifts into reach as the previous one bursts.
        // Each keeps its own identity and follows the pet's solved paw.
        constexpr double pop[] = {.86, 2.39, 4.14};
        const double hit = pop[index];
        const double waiting = 1-interval(t,hit-1.08,hit-.22);
        const double delay = std::max(0., index-interval(t,.88,1.88)-interval(t,2.42,3.64));
        at.x += size*side*delay*(.245+.056*std::sin(2.5*t+index));
        at.y -= size*delay*(.19+.071*std::cos(t*3.15+index));
        const double burst = interval(t,hit,hit+.076);
        prop.scale = 1.+.25*burst+.04*std::sin(5*t+index)*waiting;
        prop.opacity = 1.-burst;
        prop.spark = pulse(t,hit,hit+.064,hit+.303);
        reach = pulse(t,hit-.182,hit,hit+.19);
        radius = .078;
        break;
    }
    case SCRoamMouse:
        prop.twist = .074*std::sin(t*23)*(.15+.85*pulse(t,.37,1.17,1.85)+.85*pulse(t,1.94,2.4,3.31));
        radius = .106;
        reach = pulse(t,3.08,3.34,3.70);
        break;
    case SCRoamLaser:
        reach = std::max(pulse(t,1.37,1.56,1.77), pulse(t,3.49,3.68,3.86));
        radius = .026;
        break;
    default: break;
    }
    if (!pose || pose->poolCount < 6 || !(pose->span > 0) || reach <= 0) return prop;
    // Bridge the final centimetres of a swat in camera space. The nearer
    // paw wins continuously so changing which paw leads cannot snap a prop.
    const double c = std::cos(pose->yaw), s = std::sin(pose->yaw);
    auto paw = [&](int i) {
        const auto &p = pose->pools[i];
        const double up = (p[0]*s+p[1]*c)*std::sin(pose->elevation) + p[2]*std::cos(pose->elevation);
        return SCPoint{(p[0]*c-p[1]*s)*pose->span, -up*pose->span};
    };
    // The tuft leans away from the face. The paw bats its knot at the
    // base of the feathers, not the middle of the vanes.
    SCPoint handle{};
    if (f.item == SCRoamFeather) {
        const double cs = std::cos(prop.twist), sn = std::sin(prop.twist);
        handle = {(-4.*side*cs-19.*sn)*size*.82/108., (19.*cs-4.*side*sn)*size*.82/108.};
        at.x += handle.x;
        at.y += handle.y;
    }
    const auto a = paw(3), b = paw(5);
    const double k = 1./(1.+std::exp((distance(b,at)-distance(a,at))/(size*.026)));
    const auto near = between(a,b,k);
    const double gap = std::max(.00001,distance(at,near));
    at = between(at,near,reach*std::clamp(1.-size*radius*.96/gap,0.,.254*size/gap));
    at.x -= handle.x;
    at.y -= handle.y;
    return prop;
}
