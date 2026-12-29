#include "PlayRounds.hpp"

namespace win {
namespace {
double gap(Spot a, Spot b) {
    return std::hypot(a.x - b.x, a.y - b.y);
}
std::optional<Toy> classic(Item i) {
    switch (i) {
    case SCRoamFood:
        return Toy::Fish;
    case SCRoamLaser:
        return Toy::Laser;
    case SCRoamButterfly:
        return Toy::Butterfly;
    case SCRoamBox:
        return Toy::Box;
    default:
        return {};
    }
}
} // namespace
const wchar_t *Round::title(RoomGame game) {
    switch (game) {
    case RoomGame::Bubbles:
        return L"Bubble Pop";
    case RoomGame::Toss:
        return L"Target Toss";
    case RoomGame::Find:
        return L"Peekaboo";
    case RoomGame::Bells:
        return L"Moon Bells";
    case RoomGame::Stars:
        return L"Star Catch";
    case RoomGame::Post:
        return L"Paw Post";
    default:
        return L"";
    }
}
const wchar_t *Round::prompt() const {
    if (finished()) return newBest ? L"New best!" : L"You did it!";
    switch (game) {
    case RoomGame::Bubbles:
        return L"Pop twelve bubbles together";
    case RoomGame::Toss:
        return L"Roll the ball through three targets";
    case RoomGame::Find:
        if (found.has_value())
            return *found ? L"Found it!" : L"Here it is! Watch again";
        return picking ? L"Which box is it in?" : L"Watch where the mouse hides";
    case RoomGame::Bells:
        return L"Watch the bells and echo the tune with 1–3. Press R to repeat.";
    case RoomGame::Stars:
        return L"Steer the basket under the stars with the pointer or 1–3.";
    case RoomGame::Post:
        return L"Use the arrow keys or tap a nearby stone to deliver three letters.";
    default:
        return L"";
    }
}
int Round::result() const {
    if (game == RoomGame::Bubbles || game == RoomGame::Toss)
        return int(std::lround(std::clamp(seconds * 10, 1., double(INT_MAX))));
    return attempts;
}
wstring Round::resultLabel(RoomGame game, int n) {
    const auto value = std::to_wstring(n);
    switch (game) {
    case RoomGame::Bubbles:
    case RoomGame::Toss:
        return std::to_wstring(n / 10) + L"." + std::to_wstring(n % 10) + L"s";
    case RoomGame::Find: return value + L" guesses";
    case RoomGame::Bells: return n == 0 ? L"Perfect" : value + (n == 1 ? L" replay" : L" replays");
    case RoomGame::Stars: return n == 0 ? L"Perfect" : value + (n == 1 ? L" miss" : L" misses");
    case RoomGame::Post: return value + (n == 1 ? L" step" : L" steps");
    default: return {};
    }
}
bool PlayRecords::record(const Round &round) {
    if (!round.finished() || size_t(round.game) >= scores.size()) return false;
    auto &best = scores[size_t(round.game)];
    const auto result = round.result();
    if (result < 0 || (best && *best <= result)) return false;
    best = result;
    return true;
}
bool PlayRounds::saveResult(PlayRecords &records) {
    if (!round.finished() || std::exchange(round.recorded, true)) return false;
    round.newBest = records.record(round);
    return round.newBest;
}
const wchar_t *PlayRounds::name(Item i, SCSpecies kind) {
    if (i == SCRoamBox)
        return L"Box";
    if (i == SCRoamLaser)
        return L"Laser";
    if (i == SCRoamFood && kind == SCSpeciesRedPanda)
        return L"Bamboo";
    if (auto t = classic(i))
        return Toys::name(*t, kind);
    switch (i) {
    case SCRoamBall:
        return canine(kind) ? L"Ball" : L"Yarn";
    case SCRoamBubbles:
        return L"Bubbles";
    case SCRoamMouse:
        return L"Mouse";
    case SCRoamFeather:
        return L"Feather";
    default:
        return L"";
    }
}
const wchar_t *PlayRounds::help(Item i, SCSpecies kind) {
    if (auto t = classic(i))
        return Toys::help(*t, kind);
    switch (i) {
    case SCRoamBall:
        return canine(kind) ? L"Throw the tennis ball or drag it into place"
                            : L"Toss the yarn or drag it into place";
    case SCRoamBubbles:
        return L"Blow five bubbles. Tap one to pop it.";
    case SCRoamMouse:
        return L"Release a wind-up mouse. Tap it to turn it around.";
    case SCRoamFeather:
        return L"Drag the feather for your pet to catch";
    default:
        return L"";
    }
}
Spot PlayRounds::within(Spot p, double margin, double head) const {
    double x = std::min(margin, w * .45), y = std::min(margin, safe() * .4);
    return {std::clamp(p.x, x, w - x), std::clamp(p.y, y, std::max(y, safe() - head))};
}
void PlayRounds::resize(double width, double height) {
    if (width <= 120 || height <= 120 || (width == w && height == h))
        return;
    const double fx = w > 0 ? width / w : 1, fy = h > 0 ? height / h : 1;
    const double before = unit;
    w = width;
    h = height;
    unit = std::clamp(w / 500., .66, 1.);
    auto moved = [&](Spot v) { return within({v.x * fx, v.y * fy}); };
    runner = moved(runner);
    perch = moved(perch);
    feather = moved(feather);
    target = within({target.x * fx, target.y * fy}, 68 * unit, 30);
    for (auto &b : bubbles) {
        b.base = moved(b.base);
        b.radius *= unit / before;
        b.height *= fy;
    }
    for (auto &s : sparks)
        s.at = moved(s.at);
    previous.reset();
}
void PlayRounds::setup(Spot mouse, double time, bool reduce, bool solo) {
    now = time;
    reduced = reduce;
    spontaneous = solo && !reduced;
    pointer = mouse;
    if (!spontaneous && guest != SCRoamNone)
        withdraw();
}
void PlayRounds::reset() {
    release();
    round = {};
    activity.reset();
    guest = attending = SCRoamNone;
    attention = quiet = delay = curtain = jingle = windRest = axleTurns = 0;
    bubbles.clear();
    sparks.clear();
    windup = plumed = false;
    previous.reset();
    choice = answer = -1;
    sound = Noise::None;
    said.clear();
    ball.said.clear();
    ball.resize(w, h, true);
    toys.reset();
}
bool PlayRounds::out(Item item) const {
    if (auto t = classic(item))
        return toys.present(*t);
    return (item == SCRoamMouse && windup) || (item == SCRoamFeather && plumed) ||
           (item == SCRoamBubbles && !bubbles.empty());
}
double PlayRounds::nextRow(double elapsed) const {
    const double step = reduced ? 1. : std::clamp(elapsed, 0., .08) / .22;
    return std::clamp(rowProgress + (showingBoxes() ? step : -step), 0., 1.);
}
double PlayRounds::petHeight(double height, double elapsed) const {
    return height - rowEase(nextRow(elapsed)) * std::min(height * .5, boxCenter(0).y + 16 * unit);
}
bool PlayRounds::needsFrame() const {
    // Keep easing back to the full floor after the last guess or Leave.
    if (showingBoxes() ? rowProgress < 1 : rowProgress > 0)
        return true;
    if (activity) return !sparks.empty() || activity->animating(reduced);
    return !sparks.empty() || windup || plumed || !bubbles.empty() ||
           (round.active() && !round.finished() && !round.picking);
}
void PlayRounds::withdraw() {
    if (auto t = classic(guest))
        toys.putAway(*t);
    if (guest == SCRoamBubbles)
        bubbles.clear();
    if (guest == SCRoamMouse)
        windup = false;
    if (guest == SCRoamFeather)
        plumed = false;
    guest = SCRoamNone;
    quiet = 0;
}
void PlayRounds::lookAround(double dt) {
    if (busy())
        return attend(dragged);
    if (toys.isBusy())
        return attend(toys.heldItem());
    if (round.active()) {
        attending = SCRoamNone;
        return;
    }
    attention -= dt;
    if (attention > 0 && out(attending))
        return;
    const int n = int(shelfItems.size()), first = out(attending) ? int(attending) : 0;
    for (int i = 0; i < n; ++i) {
        auto next = shelfItems[(i + first) % n];
        if (out(next))
            return attend(next);
    }
    attending = SCRoamNone;
}
void PlayRounds::give(Item item, const Spot *at) {
    if (round.active())
        reset();
    input();
    if (guest != item)
        withdraw();
    guest = SCRoamNone;
    place(item, at);
}
void PlayRounds::place(Item i, const Spot *at) {
    attend(i);
    if (auto t = classic(i)) {
        toys.give(*t, pointer, at, reduced);
        return;
    }
    const Spot p = within(at ? *at : Spot{w * (pointer.x < w / 2 ? .76 : .24), safe() * .42});
    if (i == SCRoamBall)
        ball.give(at, now, reduced);
    if (i == SCRoamBubbles) {
        blow(at, 5);
        said = L"Pop the bubbles";
    }
    if (i == SCRoamMouse) {
        windup = at || !windup;
        if (!windup)
            return;
        sound = Noise::Squeak;
        runner = p;
        direction = p.x > w / 2 ? -1 : 1;
        velocity = {};
        winding = axleTurns = 0;
        windRest = .25;
        said = L"Wind-up mouse";
    }
    if (i == SCRoamFeather) {
        plumed = at || !plumed;
        if (!plumed)
            return;
        sound = Noise::Rustle;
        feather = perch = within(p, 41, 40);
        sway = {};
        jingle = 0;
        said = L"Drag the feather";
    }
}
void PlayRounds::start(RoomGame game) {
    reset();
    round.game = game;
    if (game == RoomGame::Bells || game == RoomGame::Stars || game == RoomGame::Post)
        activity.emplace(game, rng);
    if (game == RoomGame::Bubbles)
        blow(nullptr, 5);
    if (game == RoomGame::Find)
        hide();
    if (game == RoomGame::Toss)
        nextTarget();
}
void PlayRounds::assist(int index) {
    if (!round.active() || round.finished())
        return;
    input();
    if (activity)
        return beat(activity->choose(index, {w, h}, reduced));
    if (round.game == RoomGame::Bubbles && !bubbles.empty())
        pop(0);
    if (round.game == RoomGame::Toss && !ball.isBusy()) {
        // A deliberate new throw may arrive while the marker is fading
        // in. Only an unassisted rebound should wait out that transition.
        delay = 0;
        previous = ball.middle();
        ball.toss(target, now, reduced);
    }
    if (round.game == RoomGame::Find)
        pick(index);
}
void PlayRounds::burst(Spot p) {
    if (sparks.size() >= 6)
        sparks.erase(sparks.begin());
    sparks.push_back({p});
}
std::optional<Spot> PlayRounds::guide() const {
    if (!activity || w <= 120 || h <= 120) return {};
    return activity->guide({w, h});
}
void PlayRounds::beat(const GameBeat &event) {
    if (event.count && round.attempts < INT_MAX) ++round.attempts;
    if (event.mark) burst(*event.mark);
    if (event.point) win(*event.point, event.sound);
    else if (event.sound != Noise::None) sound = event.sound;
}
void PlayRounds::win(Spot p, Noise cue) {
    if (!round.active() || round.finished())
        return;
    ++round.score;
    if (round.finished()) {
        sound = Noise::Chord;
        activity.reset();
        bubbles.clear();
        for (int i = 0; i < 4; ++i)
            burst({w * (.18 + i * .21), safe() * (i % 2 ? .65 : .35)});
    } else {
        sound = cue != Noise::None ? cue : round.game == RoomGame::Bubbles ? Noise::Bubble : Noise::HighPing;
        burst(p);
    }
}
vector<Spot> PlayRounds::centers() const {
    vector<Spot> result;
    for (const auto &b : bubbles)
        result.push_back(b.center());
    return result;
}
void PlayRounds::blow(const Spot *at, int count) {
    for (int i = 0; i < count && bubbles.size() < 12; ++i) {
        const double r = random(17, 26) * unit;
        Spot base = at ? *at : Spot{random(.14, .86) * w, random(.14, .51) * safe()};
        if (at && count > 1)
            base = base + Spot{(i - 2) * 34 * unit, (i % 2) * 32 * unit};
        base = within(base, r + 8, 45);
        for (int tries = 0; tries < 10; ++tries) {
            if (std::none_of(bubbles.begin(), bubbles.end(),
                             [&](const Bubble &b) { return gap(b.center(), base) < b.radius + r + 3; }))
                break;
            base = within({random(.12, .88) * w, random(.1, .58) * safe()}, r + 8, 45);
        }
        bubbles.push_back({base, 6, 0, random(0, 2 * pi), r});
    }
}
void PlayRounds::pop(int i) {
    if (i < 0 || size_t(i) >= bubbles.size())
        return;
    const Spot p = bubbles[i].center();
    bubbles.erase(bubbles.begin() + i);
    if (round.game == RoomGame::Bubbles)
        win(p);
    else {
        sound = Noise::Bubble;
        burst(p);
    }
}
void PlayRounds::hide() {
    choice = -1;
    const int old = answer;
    answer = std::uniform_int_distribution<int>(0, 2)(rng);
    if (answer == old)
        answer = (answer + 1) % 3;
    curtain = 0;
    round.picking = false;
    round.found.reset();
}
Spot PlayRounds::boxCenter(int i) const {
    return {w * (.22 + i * .28), safe() * .34};
}
void PlayRounds::pick(int i) {
    if (i < 0 || i >= 3 || !round.picking || round.finished())
        return;
    choice = i;
    ++round.attempts;
    curtain = 0;
    round.picking = false;
    round.found = i == answer;
    if (i == answer)
        win(boxCenter(i));
    else
        sound = Noise::LowPing;
}
void PlayRounds::nextTarget() {
    target =
        within({w * (ball.middle().x > w / 2 ? .23 : .77), safe() * random(.30, .63)}, 68 * unit, 30);
    previous.reset();
}
// Sweeping the segment through an ellipse catches a fast flick even if it
// crosses the whole ring between frames on an ultra-wide display.
bool PlayRounds::swept(Spot a, Spot b, Spot center, double scale) {
    if (scale <= 0)
        return false;
    double x = (a.x - center.x) / (53 * scale), y = (a.y - center.y) / (35 * scale);
    double u = (b.x - a.x) / (53 * scale), v = (b.y - a.y) / (35 * scale);
    const double t = std::clamp(-(x * u + y * v) / std::max(.00001, u * u + v * v), 0., 1.);
    return std::hypot(x + t * u, y + t * v) <= 1;
}
Ball::Response PlayRounds::handle(const Input &in, Spot p, bool here) {
    if (activity && here && !in.control) {
        if (const auto key = activity->key({w, h}, p, in, reduced)) {
            assist(*key);
            return Ball::Taken;
        }
    }
    if (here && (in.pressed & SCPrimary) && !in.control) {
        input();
        if (round.game == RoomGame::Find) {
            if (!round.finished())
                for (int i = 0; i < 3; ++i) {
                    const auto q = boxCenter(i);
                    if (std::abs(q.x - p.x) < std::min(w * .139, 66 * unit) &&
                        std::abs(q.y - p.y) < 59 * unit) {
                        pick(i);
                        return Ball::Tapped;
                    }
                }
            return Ball::Ignored;
        }
        for (int i = int(bubbles.size()) - 1; i >= 0; --i)
            if (gap(p, bubbles[i].center()) < bubbles[i].radius + 8) {
                if (guest == SCRoamBubbles)
                    guest = SCRoamNone;
                pop(i);
                return Ball::Tapped;
            }
        if (windup && gap(p, runner) < 32 * unit + 9)
            dragged = SCRoamMouse;
        else if (plumed && gap(p, feather) < 38 * unit + 10)
            dragged = SCRoamFeather;
        else
            return Ball::Ignored;
        if (guest == dragged)
            guest = SCRoamNone;
        attend(dragged);
        grab = p;
        didDrag = false;
        return Ball::Taken;
    }
    if (!busy())
        return Ball::Ignored;
    input();
    if (gap(p, grab) > 3)
        didDrag = true;
    if (didDrag) {
        if (dragged == SCRoamMouse) {
            if (p.x != runner.x)
                direction = p.x >= runner.x ? 1 : -1;
            runner = within(p);
            velocity = {};
            windRest = .4;
        } else
            perch = within(p, 41, 20);
    }
    if (in.released & SCPrimary) {
        const bool tap = !didDrag;
        if (tap && dragged == SCRoamMouse) {
            direction = -direction;
            windRest = winding = 0;
        }
        if (dragged == SCRoamFeather)
            jingle = .5;
        release();
        return tap ? Ball::Tapped : Ball::Taken;
    }
    return Ball::Taken;
}

void PlayRounds::update(const Floor &floor, const SCOutput &f, double elapsed) {
    if (w <= 120 || h <= 120)
        return;
    const double dt = std::clamp(elapsed, 0., .08);
    rowProgress = nextRow(dt);
    clock += dt;
    if (round.active() && !round.finished()) round.seconds += dt;
    if (activity) beat(activity->advance(dt, {w, h}, round.score, reduced, rng));
    const auto paw = floor.up(f.paws), head = floor.up(f.crown);
    std::optional<Spot> landed;
    for (const auto &ring : f.rings)
        if (ring.age == 0) {
            landed = floor.up(ring.at);
            break;
        }
    if (toys.isBusy() && toys.heldItem() == guest)
        guest = SCRoamNone;
    if (!round.active() && !busy() && !toys.isBusy() && !ball.needsFrame()) {
        quiet += dt;
        if (guest != SCRoamNone && (quiet > 10.8 || !spontaneous))
            withdraw();
        else if (spontaneous && quiet > 5.2 && guest == SCRoamNone && !toys.occupied() &&
                 !toys.needsFrame() && bubbles.empty() && !windup && !plumed) {
            quiet = 0;
            guest = bags[pet].draw(rng);
            place(guest, nullptr);
        }
    }
    lookAround(dt);
    if (showingBoxes()) {
        curtain += dt;
        if (choice < 0 && curtain > 1.35)
            round.picking = true;
        if (choice >= 0 && curtain > 1.25)
            hide();
    }
    if (round.game == RoomGame::Toss && !round.finished()) {
        delay = std::max(0., delay - dt);
        const auto p = ball.middle();
        if (ball.isBusy() || ball.held != SCHoldNothing || ball.carrying()) {
            // Withhold the segment travelled in the hand. Dropping inside
            // the ellipse counts, dragging right across it does not.
            previous.reset();
        } else if (delay == 0 && swept(previous.value_or(p), p, target, unit)) {
            ++round.attempts;
            win(target);
            if (!round.finished())
                nextTarget();
            delay = .48;
        } else
            previous = p;
    }
    for (int i = int(bubbles.size()) - 1; i >= 0 && !bubbles.empty(); --i) {
        auto &b = bubbles[i];
        b.life += dt;
        if (!reduced) {
            b.height += dt * (16 + 4 * std::sin(b.phase + b.life));
            b.base.x = std::clamp(b.base.x + dt * 19 * std::cos(b.phase + 1.3 * b.life), 28., w - 28);
        }
        if (b.life > .22 && (gap(head, b.center()) < b.radius + 13 ||
                             (landed && gap(*landed, b.center()) < b.radius + 22) ||
                             (f.clip == SCLeap && gap(paw, b.base) < 38 && b.height < 108)))
            pop(i);
        else if (b.center().y > safe() + 15 || b.life > 8.5)
            bubbles.erase(bubbles.begin() + i);
    }
    if (round.game == RoomGame::Bubbles && !round.finished() && bubbles.size() < 5)
        blow(nullptr, 1);
    if (windup) {
        winding += dt;
        windRest = std::max(0., windRest - dt);
        if (dragged != SCRoamMouse && !reduced) {
            if (winding > 1.28) {
                winding = 0;
                windRest = .78;
            }
            const double k = 1. - std::exp(-dt * 10), pace = windRest > 0 ? 0 : 145 * unit;
            velocity.x = mix(velocity.x, direction * pace, k);
            velocity.y = mix(velocity.y, std::sin(clock * 3.3) * pace * .4, k);
            const auto from = runner;
            const double x = runner.x + velocity.x * dt;
            runner = within({x, runner.y + velocity.y * dt});
            if (std::abs(x - runner.x) > .15) {
                direction = x < runner.x ? 1 : -1;
                velocity.x = 0;
                windRest = .24;
            }
            // Count only the distance actually travelled, after clipping to the rug.
            axleTurns += gap(runner, from) / std::max(1., 91 * unit);
            axleTurns -= std::floor(axleTurns);
        }
        if (!busy() && clock - actionPause > .72 &&
            ((landed && gap(*landed, runner) < 44) ||
             (f.clip == SCPounce && f.phase > .52 && gap(paw, runner) < 59))) {
            direction = runner.x < w / 2 ? 1 : -1;
            velocity.x = reduced ? 0 : direction * 335;
            actionPause = clock;
            winding = windRest = 0;
            burst(runner);
        }
    }
    if (plumed) {
        jingle = std::max(0., jingle - dt);
        const double flutter = (reduced || dragged == SCRoamFeather) ? 0. : 1.;
        const auto goal = within(perch + Spot{std::sin(clock * 2.8) * 52 * flutter,
                                              (22 + std::cos(clock * 3.3) * 20) * flutter},
                                 41, 18);
        const double drag = std::exp(-12 * dt);
        sway.x = (sway.x + (goal.x - feather.x) * dt * 96) * drag;
        sway.y = (sway.y + (goal.y - feather.y) * dt * 96) * drag;
        feather = reduced ? goal : within(feather + Spot{sway.x * dt, sway.y * dt}, 41, 19);
        if (!jingle && (gap(head, feather) < 38 || (landed && gap(*landed, feather) < 50))) {
            jingle = .63;
            sway.y = 200;
            burst(feather);
        }
    }
    for (auto &s : sparks)
        s.age += dt;
    std::erase_if(sparks, [](const Burst &s) { return s.age > .48; });
}
SCLure PlayRounds::lure(const Floor &floor, SCLure other) const {
    auto want = [&](SCLureKind kind, Spot p, double high = 0) {
        return SCLure{kind, floor.down(p), high * floor.k};
    };
    if (round.finished() || toys.isBusy() || dragged == SCRoamMouse || ball.isBusy())
        return {};
    if (round.game == RoomGame::Find && choice >= 0)
        return want(SCLurePrey, boxCenter(answer));
    if (other.kind != SCLureNone && classic(attending))
        return other;
    if (windup && attending == SCRoamMouse)
        return want(SCLurePrey, runner);
    if (plumed && attending == SCRoamFeather)
        return want(SCLureWings, feather - Spot{0, featherHeight()}, featherHeight());
    if (!bubbles.empty())
        return want(SCLureWings, bubbles.front().base, std::min(83., bubbles.front().height + 10));
    return other;
}

Spot PlayRounds::crate(int i) const {
    auto p = boxCenter(i);
    if (!reduced && i == choice && i != answer)
        p.x += std::sin(curtain * 44) * 5 * std::max(0., 1 - curtain * 3);
    return p;
}
void PlayRounds::below(Ui &ui, const Floor &floor) const {
    if (round.finished())
        return;
    if (activity) return activity->below(ui, floor);
    const auto &art = ToyArt::get(ui);
    if (round.game == RoomGame::Toss)
        ui.place(art[ToyArt::Target], floor.page(target), unit, 1, 0, delay > 0 ? 1 - delay / .48 : .96);
    if (windup) {
        ui.place(art[ToyArt::Shade], floor.page(runner - Spot{0, 17 * unit}), .76 * unit);
        const double turns = mouseTurns();
        ui.place(art.mouse(turns), floor.page(runner), unit, -direction, -.036 * std::sin(6 * pi * turns));
    }
    if (plumed)
        ui.place(art[ToyArt::Shade], floor.page(feather - Spot{0, featherHeight()}), unit * .46, 1, 0,
                 .62);
}
PlayRounds::Peek PlayRounds::peek(int i) const {
    if (!showingBoxes() || round.picking || i != answer || i < 0)
        return {};
    const double end = choice < 0 ? .91 : 1.25;
    if (curtain >= end)
        return {};
    const double lift = reduced ? 1. : std::min({1., curtain * 5, (end - curtain) * 5});
    return {crate(i) + Spot{0, (9 + 27 * lift) * unit}, lift, reduced ? 0. : .65 * curtain};
}
void PlayRounds::above(Ui &ui, const Floor &floor) const {
    const auto &art = ToyArt::get(ui);
    if (activity) activity->above(ui, floor, clock, reduced);
    if (showingBoxes()) {
        // Only the clue goes inside. The painted back includes its own shadow.
        // In ordinary Play the pet can still climb between the layers of Toys::boxPart.
        const double appear = rowEase(rowProgress);
        for (int i = 0; i < 3; ++i) {
            const auto p = floor.page(crate(i));
            ui.place(art[ToyArt::BoxBack], p, .84 * unit, 1, 0, appear);
            if (const auto mouse = peek(i); mouse.lift > 0)
                ui.place(art.mouse(mouse.turns), floor.page(mouse.at), .90 * unit, 1, 0, mouse.lift * appear);
            ui.place(art[ToyArt::BoxFront], p, .84 * unit, 1, 0, appear);
        }
    }
    for (const auto &b : bubbles) {
        const double appear = reduced ? 1. : std::min(1., b.life * 6);
        ui.place(art[ToyArt::Bubble], floor.page(b.center()), b.radius / 22 * appear, 1,
                 reduced ? 0 : .13 * std::sin(b.life * 2.8 + b.phase), .95);
    }
    if (plumed)
        ui.place(art[ToyArt::Feather], floor.page(feather), unit, 1,
                 reduced ? 0 : .34 * std::sin(clock * 5.4) - std::clamp(sway.x / 420, -.68, .68));
    for (const auto &s : sparks) {
        const double t = s.age / .48;
        for (int j = 0; j < 5; ++j) {
            const double a = 2 * pi * j / 5 + .14, radius = reduced ? 13 : 12 + t * 33;
            const auto at =
                s.at + Spot{radius * std::cos(a), radius * std::sin(a) + (reduced ? 0 : 17 * t)};
            ui.place(art[ToyArt::Spark], floor.page(at), (1. - t * .76) * .70, 1, reduced ? 0 : t * .88,
                     1. - t * t);
        }
    }
}
} // namespace win
