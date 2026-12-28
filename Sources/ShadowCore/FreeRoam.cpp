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
    double left, right, y;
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
            result.push_back({w.key, a, z, b.top - size * .095});
    }
    return result;
}

namespace {
constexpr double tau = 6.283185307179586;
double ease(double t) { t = std::clamp(t, 0., 1.); return t * t * (3 - 2 * t); }
double distance(SCPoint a, SCPoint b) { return std::hypot(a.x - b.x, a.y - b.y); }
SCPoint between(SCPoint a, SCPoint b, double t) { return {a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t}; }
double facing(SCPoint a, SCPoint b) { return std::atan2(b.x - a.x, (b.y - a.y) / .375); }
double atMost(double angle, double limit) { return std::clamp(std::remainder(angle, tau), -limit, limit); }
double wrap(double x) { return x - std::floor(x); }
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
    heading = yaw;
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
    shelves = ledges(view, area, size);
    covered.clear();
    for (const auto &item : view)
        covered.push_back(item.box);
    nextScan = now + (platform ? .18 : 1.25);
    if (!platform)
        return;
    // Sliding a window a little moves its landing point. Closing, moving
    // it far away or covering the ledge releases the pet without a teleport.
    const Ledge *support = nullptr;
    double closest = 1.45 * size;
    for (const auto &s : shelves) {
        if (s.key != platform)
            continue;
        const double gap = std::hypot(last.x - std::clamp(last.x, s.left, s.right), last.y - s.y);
        if (gap < closest)
            support = &s, closest = gap;
    }
    if (support)
        last = {std::clamp(last.x, support->left, support->right), support->y};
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
    if (next == Jump) {
        const double room = std::min(first.y, last.y) - area.top - 1.16 * size;
        lift = std::clamp(size * .65 + .095 * std::abs(last.x - first.x), .16 * size, 1.9 * size);
        lift = std::max(.0, std::min(room, lift));
    }
}
void Wander::walk(std::optional<SCPoint> chosen) {
    const auto target = chosen ? *chosen : point();
    const auto pace = random(4.1, 6.8);
    begin(Walk, std::clamp(distance(result.anchor, target) / (pace * size) + .46, .95, 6.5), target);
    const auto middle = between(first, last, .5);
    const auto curl = random(-.28, .28);
    bend = safe({middle.x - curl * (last.y - first.y), middle.y + curl * (last.x - first.x)});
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
    begin(ball ? Toss : Chase, ball ? 4.8 : 5.1, {at.x + direction * size * 3.35, at.y + dy * size * .87});
}
// Walk right up to an edge before lifting the paper. Prefer exposed
// wallpaper on the way in, and a different edge on the way back out.
SCPoint Wander::paperEdge(bool comingOut) const {
    const double center = area.left + area.width * .5;
    const auto from = result.anchor;
    const double low = area.top + 1.42 * size, high = area.top + area.height - .96 * size;
    SCPoint choice{};
    double best = -1e9;
    for (int side : {-1, 1}) {
        const double outer = side < 0 ? area.left : area.left + area.width;
        const double x = outer - side * .94 * size;
        for (int i = 0; i <= 20; ++i) {
            const double y = i == 20 ? std::clamp(from.y, low, high) : mix(low, high, i / 19.);
            const double space = paperRoom({x, y}, area, size, covered);
            const bool opposite = (from.x < center) != (side < 0);
            const double dx = std::abs(from.x - x) / area.width, dy = std::abs(from.y - y) / area.height;
            const double score = (space >= .22 ? 3. : 0.) + 1.8 * space +
                (comingOut ? (opposite ? 2.4 : 0.) - std::abs(dy - .37) : -std::hypot(dx, dy));
            if (score > best)
                best = score, choice = {x, y};
        }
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
    begin(Dive, 1.42, result.anchor);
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
    if (kind == 17 || kind == 18 || kind == 21 || kind == 24)
        stageYaw = side * (kind == 24 ? .16 : .10);
    if (kind == 19) stageYaw = side * .524;
    if (kind == 25) stageYaw = side * .08;
    if (kind == 26) stageYaw = side * .15;
    if (kind == 27) stageYaw = -.50;
    if (kind == 28) stageYaw = side * -1.15;
    // Allow enough time for a rear-facing animal to turn toward the viewer.
    lead = .18 + std::abs(std::remainder(stageYaw-firstYaw, tau)) * .191;
    begin(Watch, lead + duration + .14, result.anchor);
    act = kind;
    actSide = side;
    nextAct = time + length + std::uniform_real_distribution<>(13., 23.)(actorRandom);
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
            begin(Watch, random(1.7, 3.8), result.anchor);
        };
        if (move == Walk && std::exchange(findingPaper, false) && settings.wallpaper && tricks &&
            paperRoom(last, area, size, covered) >= .22) {
            result.anchor = last;
            burrow();
        } else if (move == Dive) {
            const auto to = paperEdge(true);
            begin(Under, std::clamp(distance(to, result.anchor) / (4.4 * size) + .62, 1.68, 4.8), to);
            // A short detour into the middle of the display makes the
            // travelling bump legible on a narrow portrait screen, too.
            const double dy = (first.y + last.y) * .5 < area.top + area.height * .5 ? 1 : -1;
            bend = safe({(first.x + last.x) * .5, (first.y + last.y) * .5 + dy * std::min(.31 * area.height, 2.2 * size)});
        } else if (move == Under)
            begin(Emerge, 1.44, last);
        else if (move == Jump && platform) {
            begin(Perch, random(1.55, 2.8), last, platform);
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
    const auto turnTo = [&](SCPoint look, double speed, bool watch = false) {
        const double a = facing(f.anchor, look);
        const double to = watch ? std::clamp(a * .68, -1.33, 1.33) : a;
        heading = std::remainder(heading + atMost(to - heading, dt * speed), tau);
    };
    auto loop = [&](int clip, double pace = 1.) {
        f.clip = clip;
        f.phase = wrap(time * pace / std::max(sc_clip(clip).seconds, .1));
    };
    switch (f.move) {
    case Watch:
    case Perch:
        if (act) {
            actPhase = std::clamp((elapsed-lead) / sc_roam_meme_seconds(act), 0., 1.);
            heading = std::remainder(firstYaw + std::remainder(stageYaw-firstYaw,tau) *
                                     ease(std::clamp(elapsed/lead, 0., 1.)), tau);
            loop(SCIdle,.90);
            break;
        }
        if (f.move == Perch)
            f.anchor = between(previous, last, 1. - std::exp(-dt * 12.));
        turnTo(attention, 2.8, true);
        loop(f.move == Perch ? SCSit : rest, .90);
        if (f.move == Watch && !sc_clip(rest).loops && elapsed > sc_clip(rest).seconds)
            loop(SCIdle);
        else if (f.move == Watch && !sc_clip(rest).loops)
            f.phase = std::clamp(elapsed / sc_clip(rest).seconds, 0., .999);
        break;
    case Walk: {
        const double k = ease(u);
        f.anchor = curve(k);
        turnTo(curve(std::min(1., k + .065)), 6.8);
        const double d = std::hypot(f.anchor.x - previous.x, (f.anchor.y - previous.y) * 1.75);
        f.pace = dt > 0 ? d / dt : 0;
        stride += d / (size * std::clamp(1.28 + f.pace / size * .155, 1.28, 3.15));
        f.clip = f.pace > 6.8 * size ? SCRun : f.pace > 3.4 * size ? SCTrot : SCWalk;
        f.phase = wrap(stride);
        break;
    }
    case Jump: {
        // Crouch, push off, ballistic flight, then land with bent legs.
        const double k = std::clamp((elapsed - .15) / (length - .32), .0, 1.);
        f.ground = between(first, last, k);
        f.anchor = f.ground;
        // The higher ledge determines the apex. Up and down take
        // different fractions of the flight when the bar heights differ.
        const double apex = std::min(first.y, last.y) - lift;
        const double up = std::sqrt(std::max(.0, first.y - apex));
        const double down = std::sqrt(std::max(.0, last.y - apex));
        const double vertical = (up + down) * k - up;
        f.anchor.y = apex + vertical * vertical;
        f.air = std::max(.0, f.ground.y - f.anchor.y);
        f.clip = SCPounce;
        f.phase = k == 0 ? .22 * elapsed / .15 : k < 1 ? .22 + k * .46 : .68 + .319 * (elapsed - length + .17) / .17;
        f.contact = k >= 1 ? 1 - ease((elapsed - length + .17) / .17) : 0;
        f.pace = k > 0 && k < 1 ? distance(first, last) / (length - .32) : 0;
        turnTo(last, 10);
        break;
    }
    case Chase: {
        if (item == SCRoamFood || item == SCRoamBox) {
            // Footfalls lead to a specific landing spot. A box stays put
            // as the pet hops into it, peeks out, then bounds clear.
            const double t = elapsed;
            const bool box = item == SCRoamBox;
            const double entry = ease((t - .36) / (box ? 1.19 : 1.40));
            const double exit = box ? ease((t - 3.63) / 1.14) : 0;
            const auto back = between(last, first, .5);
            f.anchor = exit > 0 ? between(last, back, exit) : between(first, last, entry);
            f.toy = last;
            f.play = ease(t * 4.) * ease((length - t) * 4.);
            if (box) {
                const double hop = entry * (1 - entry) + exit * (1 - exit);
                f.anchor.y -= std::min(2.5 * size, std::max(0., (f.anchor.y - area.top - 1.17 * size) * 4)) * hop;
                f.contact = std::max(.0, 1 - std::abs(t - 1.51) / .28);
                f.beat = exit;
                turnTo({last.x + turn * size * .27, last.y + size * .4}, 6.);
                if (t < .36)
                    loop(SCStalk);
                else if (t < 1.55)
                    f.clip = SCPounce, f.phase = (t - .36) / 1.19;
                else if (t < 3.63)
                    f.clip = SCPeek, f.phase = (t - 1.55) / 2.08;
                else if (t < 4.77)
                    f.clip = SCLeap, f.phase = (t - 3.63) / 1.14;
                else
                    loop(SCIdle);
            } else {
                f.toy = {last.x + turn * size * .37, last.y + size * .095};
                f.beat = ease((t - 1.86) / 2.4);
                f.play *= 1 - ease((t - 4.07) / .24);
                turnTo({f.toy.x, f.toy.y + size * .08}, 6.4);
                if (t < .36)
                    loop(SCListen);
                else if (t < 1.76)
                    loop(SCTrot, 1.14);
                else if (t < 4.26)
                    f.clip = SCEat, f.phase = wrap((t - 1.76) * 3 / 2.5);
                else
                    f.clip = SCYum, f.phase = (t - 4.26) / .84;
            }
            break;
        }
        if (item == SCRoamMouse || item == SCRoamLaser) {
            // A wind-up mouse winds down before the second dash. The laser
            // changes direction much faster and vanishes under the paw.
            const double t = elapsed;
            const bool light = item == SCRoamLaser;
            const double dash = light ? .25 : .6;
            const double toy = .46 * ease((t - .42) / dash) + .54 * ease((t - 1.94) / dash);
            const double follow = .46 * ease((t - .72) / .94) + .54 * ease((t - 2.24) / 1.03);
            f.anchor = between(first, last, follow);
            const auto lead = between(first, last, toy);
            const auto wiggle = std::sin((light ? 14. : 9.) * t) * (.06 + .13 * std::sin(toy * tau));
            f.toy = {lead.x + turn * size * (.42 - .22 * ease((t - 3.25) / .34)),
                     std::clamp(lead.y + size * (.025 + wiggle), area.top + .2 * size, area.top + area.height - .2 * size)};
            f.beat = wiggle;
            f.play = ease(t * 6) * ease((length - t) * 4);
            if (light)
                f.play *= 1 - ease((t - 3.55) / .16);
            f.contact = std::max(.0, 1 - std::abs(t - 3.54) / .17);
            turnTo({f.toy.x, f.toy.y + size * .14}, 8);
            if (t < .72)
                loop(SCStalk);
            else if (t < 1.66)
                loop(SCRun);
            else if (t < 2.24)
                loop(SCListen);
            else if (t < 3.27)
                f.clip = SCPounce, f.phase = (t - 2.24) / 1.03;
            else if (t < 3.86)
                f.clip = SCBoth, f.phase = (t - 3.27) / .59;
            else
                loop(SCPerk);
            break;
        }
        // An airborne toy pauses by a paw, dodges twice and lands on the nose.
        const double t = elapsed;
        const double travel = .56 * ease((t - .96) / .88) + .44 * ease((t - 2.35) / .85);
        f.anchor = between(first, last, travel);
        f.play = ease(t * 6) * ease((length - t) * 4);
        f.beat = std::cos(46 * time);
        const double off = .49 + .57 * ease((t - .44) / .36) - .57 * ease((t - 1.07) / .76) +
                           .62 * ease((t - 1.92) / .34) - .62 * ease((t - 2.50) / .73);
        const double dodge = .78 * std::pow(std::sin(std::clamp((t - 1.78) / 1.54, .0, 1.) * tau * .5), 2);
        const double height = .29 + .13 * std::sin(6.2 * t) + dodge + .5 * ease((t - 3.22) / .64);
        const auto a = f.anchor;
        f.toy = {std::clamp(a.x + turn * size * off, area.left + .19 * size, area.left + area.width - .19 * size),
                 std::clamp(a.y - size * height, area.top + .18 * size, area.top + area.height - .18 * size)};
        turnTo({f.toy.x, a.y + .16 * size}, 7);
        if (t < .52)
            loop(SCStalk);
        else if (t < .96)
            f.clip = turn > 0 ? SCLeft : SCRight, f.phase = (t - .52) / .44;
        else if (t < 1.84)
            f.clip = SCPounce, f.phase = (t - .96) / .88;
        else if (t < 2.35)
            loop(SCListen);
        else if (t < 3.20)
            f.clip = SCLeap, f.phase = (t - 2.35) / .85;
        else
            loop(t < 3.74 ? SCPerk : SCIdle);
        f.contact = std::max(0., 1. - std::abs(t - .73) / .16);
        break;
    }
    case Toss: {
        // The first paw gives the ball a short kick. Three progressively
        // shorter flights lead to a pounce and a second tap back toward him.
        const double t = elapsed, flight = t - .66;
        f.play = ease(t * 6) * ease((length - t) * 3);
        f.anchor = between(first, last, ease((t - .93) / 1.32));
        // Place the centre of the ball at the forepaws, below the muzzle.
        const auto start = SCPoint{first.x + turn * size * .55, first.y + .16 * size};
        const auto end = SCPoint{last.x + turn * size * .53, last.y + .16 * size};
        SCPoint ball = between(start, end, 1 - std::pow(1 - std::clamp(flight / 1.51, 0., 1.), 1.55));
        double bounce = 0;
        for (const auto &[at, duration] : {std::pair{.0, .66}, {.66, .4125}, {1.0725, .2578125}, {1.3303125, .1611328125}}) {
            const double x = std::clamp(flight - at, 0., duration);
            bounce += 3.8 * x * (duration - x);
        }
        const double tap = ease((t - 2.65) / 1.08);
        ball.x -= turn * size * .48 * tap;
        ball.y += size * .17 * tap;
        f.arc = size * (bounce + .77 * tap * (1 - tap));
        f.toy = {std::clamp(ball.x, area.left + .18 * size, area.left + area.width - .18 * size),
                 std::clamp(ball.y - size * .12 - f.arc, area.top + .16 * size, area.top + area.height - .16 * size)};
        f.beat = turn * (distance(start, ball) / size * 5.8 - tap * 3.2);
        f.contact = std::max(.0, 1 - std::min(std::abs(t - .66), std::abs(t - 2.65)) / .145);
        turnTo({f.toy.x, f.toy.y + f.arc + .26 * size}, 7);
        if (t < .42)
            loop(SCStalk);
        else if (t < .91)
            f.clip = turn > 0 ? SCRight : SCLeft, f.phase = (t - .42) / .49;
        else if (t < 1.62)
            loop(SCRun, 1.13);
        else if (t < 2.35)
            f.clip = SCPounce, f.phase = (t - 1.62) / .73;
        else if (t < 2.94)
            f.clip = SCBoth, f.phase = (t - 2.35) / .59;
        else
            loop(SCListen);
        break;
    }
    case Dive:
    case Emerge: {
        const bool entering = f.move == Dive;
        f.anchor = last;
        const double v = entering ? u : 1 - u;
        f.direction = f.anchor.x < area.left + area.width * .5 ? -1 : 1;
        f.fold = ease((v - .04) / .28) * ease((1 - v) / .26) * paperRoom(f.anchor, area, size, covered);
        f.sink = ease((v - .23) / .54);
        f.ripple = ease((v - .64) / .34);
        f.clip = entering ? SCDuck : SCPeek;
        f.phase = entering ? .04 + .8 * ease(u) : .93 * u;
        const double look = f.direction * (entering ? 1.48 : -1.38);
        if (!entering && f.sink >= .99)
            heading = look;
        heading = std::remainder(heading + atMost(look - heading, dt * 7.), tau);
        break;
    }
    case Under:
        f.anchor = curve(ease(u));
        f.ripple = 1;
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
        loop(SCTrot);
        f.pace = distance(previous, f.anchor) / std::max(dt, .001);
        break;
    case Nap:
        if (elapsed < .84)
            f.clip = SCLower, f.phase = elapsed / .84;
        else if (elapsed > length - 1.3)
            f.clip = SCWake, f.phase = (elapsed - length + 1.3) / 1.3;
        else
            loop(SCSleep);
        break;
    }
    f.phase = std::clamp(f.phase, .0, .99999);
    f.yaw = heading;
    if (f.move != Jump)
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
