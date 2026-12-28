#include "Show.hpp"

namespace win {
namespace {
uint64_t seed() {
    static uint64_t n = GetTickCount64();
    return n = n * 6364136223846793005ull + 1442695040888963407ull;
}
RECT pixels(const Box &b, double k) { return {LONG(std::lround(b.x * k)), LONG(std::lround(b.y * k)), LONG(std::lround(b.right() * k)), LONG(std::lround(b.bottom() * k))}; }

/// Everything of him on a page, with what lies over him in between.
void paint(Ui &ui, Marks &marks, const Cat &cat, const SCPortrait &p, const SCOutput &f, const Box &area, bool outline,
           std::shared_ptr<Studio::Canvas> &spare, const std::function<void()> &above = {}) {
    if (p.boneCount <= 0)
        return;
    const auto root = Place{}(f.anchor);
    const RECT within = pixels(area, ui.k);
    if (p.desk > 0 || marks.hasRings(f))
        ui.raw([&] {
            marks.keyboard(p, root, ui.k);
            marks.rings(f, {}, ui.k);
        });
    outline = outline || !cat.paleLine;
    if (f.opacity > .999) {
        ui.lift();
        ui.studio.draw(cat, p, *ui.page, root.x, root.y, outline, true, &within);
        ui.lower();
    } else if (f.opacity > 0) {
        // Coming out of nowhere he is drawn by himself first, and then laid on the page.
        const double tile = p.span * 4.76;
        const Size need{int(std::ceil(tile * 1.62)), int(std::ceil(tile * 1.54))};
        if (!spare || spare->size.wide < need.wide || spare->size.high < need.high)
            spare = ui.studio.canvas(need);
        if (spare) {
            const double x = std::floor(root.x - tile * .81), y = std::floor(root.y - tile * 1.03);
            ui.lift();
            ui.studio.clear(*spare);
            ui.studio.draw(cat, p, *spare, root.x - x, root.y - y, outline);
            ui.lower();
            ui.clip(area);
            ui.picture(spare->page.get(), {x / ui.k, y / ui.k, spare->size.wide / ui.k, spare->size.high / ui.k}, f.opacity);
            ui.unclip();
        }
    }
    if (above)
        above();
    if (f.speech > .01)
        ui.raw([&] {
            marks.bubble(f, marks.bubbleAt(f, {}, ui.k, {float(within.left), float(within.top), float(within.right), float(within.bottom)}), cat.movement());
        });
}
constexpr SCDisplay everywhere{-90000, -90000, 180000, 180000};
} // namespace

// ---- A hand on him ------------------------------------------------------------------------------------
std::optional<Petting::Contact> Petting::contact(Spot p, Spot root, const SCPortrait &pose) {
    const double unit = pose.span;
    if (unit <= 0 || pose.poolCount < 3)
        return std::nullopt;
    // From here on upward is positive, as on the Mac.
    const double x = (p.x - root.x - pose.head.x) / unit, y = -(p.y - root.y - pose.head.y) / unit;
    if (std::hypot(x / .74, (y - .06) / .70) <= 1 || (std::abs(x) < .54 && y > .4 && y < .95))
        return Contact{x / .57, y / .55, 0};
    // The pools of shade below him are at his hips, his chest and his head, in this order.
    const double c = std::cos(pose.yaw), s = std::sin(pose.yaw);
    const auto touches = [&](const float *pool) {
        const double a = pool[0], b = pool[1], h = pool[2];
        const double dx = a * c - b * s, dy = (a * s + b * c) * std::sin(pose.elevation) + h * std::cos(pose.elevation);
        return std::hypot((p.x - root.x) / unit - dx, -(p.y - root.y) / unit - dy) < .585;
    };
    if (touches(pose.pools[0]) || touches(pose.pools[1]))
        return Contact{std::clamp(x * .58, -.7, .7), .56, 1};
    return std::nullopt;
}
std::optional<Petting::Target> Petting::target(Spot p, Spot root, const SCPortrait &pose) {
    if (pose.span <= 0 || pose.poolCount < 7)
        return {};
    const double x = (p.x - root.x) / pose.span, y = (root.y - p.y) / pose.span;
    const double c = std::cos(pose.yaw), s = std::sin(pose.yaw);
    const auto distance = [&](int i) {
        const auto *pool = pose.pools[i];
        const double a = pool[0], b = pool[1], z = pool[2];
        const double h = (a * s + b * c) * std::sin(pose.elevation) + z * std::cos(pose.elevation);
        return std::hypot(x - a * c + b * s, y - h);
    };
    const double left = distance(3), right = distance(5);
    if (std::min(left, right) < .245)
        return Target{false, left < right ? 1. : -1.};
    if (distance(2) < .68 || distance(1) < .49 || distance(0) < .48)
        return {};
    for (int i = 7; i < std::min(16, int(pose.poolCount)); i++)
        if (distance(i) < .165)
            return Target{true, x < 0 ? -1. : 1.};
    return {};
}
bool Petting::touch(Hand what, Spot p, Spot root, const SCPortrait &pose, double now) {
    if (what == LetsGo) {
        point.reset();
        return std::exchange(pressed, false);
    }
    if (what == Moves)
        pressed = false;
    const auto felt = contact(p, root, pose);
    if (!felt) {
        last.reset();
        point.reset();
        travel = 0, samples = 0;
        return false;
    }
    if (what == Presses)
        pressed = true;
    if (last && now - touched < .22)
        travel += std::min(pose.span * .22, std::hypot(p.x - last->x, p.y - last->y)), samples++;
    else
        travel = 0, samples = 0;
    last = p, touched = now;
    if (pressed)
        point = p;
    if (pressed || (samples >= 3 && travel > pose.span * .34) || now - pulsed < .22) {
        next = felt, pulsed = now;
        return true;
    }
    return false;
}
std::optional<Petting::Contact> Petting::take(Spot root, const SCPortrait &pose) {
    if (next)
        return std::exchange(next, std::nullopt);
    return pressed && point ? contact(*point, root, pose) : std::nullopt;
}

// ---- On show ----------------------------------------------------------------------------------------
/// The one before, on his way out.
struct Performer::Leaver {
    SCCompanion *engine = sc_create(1);
    CatRef cat;
    SCPortrait portrait{};
    std::shared_ptr<Studio::Canvas> spare;
    double until = 0;
    ~Leaver() { sc_destroy(engine); }
};
Performer::Performer(Studio &s) : engine(sc_create(seed())), marks(s) { sc_dog_bubbles(engine, 1); }
Performer::~Performer() {
    leaver.reset();
    sc_destroy(engine);
}
/// Another cat now. He comes running in from the right while the one before leaves by the left,
/// unless he was asleep.
void Performer::takeTheStage(const CatRef &old, const Box &a, const Style &s, const Ui &ui) {
    const bool awake = !dozing && seen && !ui.reduced;
    const double k = ui.k, floor = s.paws.y * k;
    petting = {};
    nosePress.reset();
    asked.reset();
    leaver.reset();
    if (awake) {
        leaver = std::make_unique<Leaver>();
        leaver->cat = old;
        leaver->until = ui.now + 1.6;
        sc_take_over(leaver->engine, engine, {});
        sc_use_model(leaver->engine, old->motion());
        sc_show(leaver->engine, 0, {});
        sc_send(leaver->engine, {SCErrandLeave, {(a.x - 1.4 * s.size) * k, floor}, {}, {}, 0});
    }
    sc_reset(engine);
    if (awake)
        sc_enter(engine, {(a.right() + 1.1 * s.size) * k, floor});
    dozing = false;
}
void Performer::seeOff(Ui &ui, const Box &a, const Style &s, const Company &c) {
    SCOptions o = c.prefs.options();
    o.size = 108;
    SCInput in{};
    in.now = ui.now;
    in.scale = s.size / 108 * ui.k;
    in.screen = everywhere;
    const SCOutput f = sc_step(leaver->engine, o, in);
    if (ui.now > leaver->until || f.anchor.x < (a.x - .8 * s.size) * ui.k) {
        leaver.reset();
        return;
    }
    sc_portrait(leaver->engine, &leaver->portrait);
    paint(ui, marks, *leaver->cat, leaver->portrait, f, a, s.outline, leaver->spare);
}
void Performer::show(Ui &ui, const Box &a, const Style &s, const Company &c, Voice &voice) {
    if (!c.cat)
        return;
    const double k = ui.k;
    if (cat != c.cat) {
        // The engine first, as it looks at the old one until it is told not to.
        sc_use_model(engine, c.cat->motion());
        const CatRef old = std::exchange(cat, c.cat);
        if (old && old->body != cat->body) // or he only wears something else
            takeTheStage(old, a, s, ui);
    }
    if (leaver)
        seeOff(ui, a, s, c);
    if (std::hypot(ui.anywhere.x - mouse.x, ui.anywhere.y - mouse.y) > .4) {
        mouse = ui.anywhere;
        lastMoved = ui.now;
    }
    // A hand strokes him wherever there is something of him to stroke. He only takes the clicks that
    // land on him, and that nothing over him has taken, which is known one picture later.
    const Spot at{ui.in.at.x * k, ui.in.at.y * k};
    const bool feels = s.pettable && !s.asleep && seen && ui.over(a);
    if (!s.pettable || s.asleep || !ui.in.inside)
        petting = {};
    if (!feels || ui.reduced || ui.in.pressed)
        nosePress.reset();
    if (std::exchange(patted, false))
        petting.pat();
    if (const auto click = std::exchange(asked, std::nullopt); click && !ui.caught()) {
        const bool primary = feels && click->button == SCPrimary;
        const auto &part = click->part;
        if (primary && !ui.reduced && click->count < 2 && click->nose) {
            petting = {};
            nosePress = Petting::NosePress{click->at, click->time};
        } else if (primary && !ui.reduced && (click->count >= 2 || part)) {
            petting = {};
            const auto *style = costume(cat->finish.setAction(), cat->family);
            const bool special = style && !cat->finish.regularReaction;
            const int kind = click->count < 2 ? (part->tail ? SCFlourishPlay : SCFlourishWave)
                : special ? style->kind : reaction(c.prefs.profile().favorite, turn);
            if (click->count >= 2)
                turn = (turn + 1) % int(std::size(surprises));
            sc_flourish(engine, kind, part ? part->side : click->at.x < root.x ? -1 : 1);
            note("pet reaction %d", kind);
        } else if (!(primary && petting.touch(Petting::Presses, click->at, root, portrait, ui.now)))
            tap = true;
    }
    if (nosePress) {
        const auto next = nosePress->decide(at, ui.now, portrait.span, ui.in.released & SCPrimary);
        if (next == Petting::NosePress::Sneeze) {
            sc_flourish(engine, SCFlourishSneeze, at.x < root.x ? -1 : 1);
            note("pet reaction %d", int(SCFlourishSneeze));
        } else if (next == Petting::NosePress::Stroke)
            petting.touch(Petting::Presses, nosePress->start, root, portrait, ui.now);
        if (next != Petting::NosePress::Wait)
            nosePress.reset();
    }
    if (ui.in.released & SCPrimary)
        petting.touch(Petting::LetsGo, at, root, portrait, ui.now);
    else if (feels && !nosePress && !ui.in.pressed && (at.x != hand.x || at.y != hand.y) && !(ui.in.held && ui.caught()))
        petting.touch(ui.in.held & SCPrimary ? Petting::Drags : Petting::Moves, at, root, portrait, ui.now);
    hand = at;
    const Box him{s.paws.x - .30 * s.size, s.paws.y - .85 * s.size, .95 * s.size, .95 * s.size};
    if (ui.in.pressed & (SCPrimary | SCSecondary)) {
        const auto part = Petting::target(at, root, portrait);
        const bool nose = feels && Petting::nose(*cat, at, root, portrait);
        if (ui.over(him.shared(a)) || (feels && (nose || part || Petting::contact(at, root, portrait))))
            asked = Click{ui.in.pressed, at, ui.in.clicks, ui.now, nose, part};
    }
    sc_show(engine, s.asleep ? 0 : 1, {mouse.x * k, mouse.y * k});
    if (s.asleep != dozing) {
        dozing = s.asleep;
        sc_request(engine, dozing ? SCSleep : SCPerk);
    }
    SCOptions o = c.prefs.options();
    o.size = 108;
    o.idleDelay = dozing ? 1 : 60;
    SCInput in{};
    in.now = ui.now;
    in.pointer = {s.paws.x * k, s.paws.y * k};
    in.screen = everywhere; // he is cut off by the page, not held back by it
    in.scale = s.size / 108 * k;
    in.pressed = std::exchange(tap, false) ? SCPrimary : 0;
    sc_cursor_mode(engine, 2);
    if (const auto stroke = petting.take(root, portrait); stroke && s.pettable && !s.asleep)
        sc_pet(engine, stroke->side, stroke->up, stroke->back);
    sc_gesture(engine, !s.asleep && ui.in.inside ? c.touch : SCGesture{});
    const SCOutput f = sc_step(engine, o, in);
    if (const bool now_ = f.clip == SCPurr; now_ != petted) {
        petted = now_;
        note(petted ? "he is stroked on his page" : "and that was enough");
        ui.again(); // it is written beside him
    }
    voice.match(cat, o.speed);
    voice.react(f, engine, c.prefs.sound, c.prefs.effectsVolume);
    sc_portrait(engine, &portrait);
    root = {f.anchor.x, f.anchor.y};
    paint(ui, marks, *cat, portrait, f, a, s.outline, spare);
    seen = true;
    // While the mouse moves he follows it with his eyes.
    const bool watchful = (ui.now - lastMoved < .4 && !dozing) || leaver || asked || nosePress;
    ui.again(watchful ? 0 : std::min(f.nextTick, 1 / 20.));
}

// ---- In his room --------------------------------------------------------------------------------------
Room::Room(Studio &s) : engine(sc_create(seed())), marks(s) { sc_dog_bubbles(engine, 1); }
Room::~Room() { sc_destroy(engine); }
void Room::scenery(Ui &ui, const Box &b, int scene) {
    // Choose the closest composition, then crop evenly about the centre.
    // Keep a single D2D texture alive across frames and DPI changes.
    const double ratio = b.w / b.h;
    const int type = ratio < 1.22 ? 0 : ratio < 1.82 ? 1 : ratio < 2.55 ? 2 : 3;
    const int key = (scene * 4 + type) * 2 + int(ui.look.dark);
    if (key != backdropKey) {
        backdropKey = key;
        backdrop = nullptr;
        static const wchar_t *const scenes[] = {L"SUNROOM", L"ORCHARD", L"COAST"};
        static const wchar_t *const shapes[] = {L"COMPACT", L"REGULAR", L"WIDE", L"LONG"};
        const wstring name = wstring(L"PLAY_") + scenes[std::clamp(scene, 0, 2)] + L"_" + shapes[type] +
                             (ui.look.dark ? L"_NIGHT" : L"_DAY");
        int w = 0, h = 0;
        const auto px = decode(Resource::find(name.c_str(), L"PNG"), w, h);
        const auto format = D2D1::BitmapProperties1(
            D2D1_BITMAP_OPTIONS_NONE,
            D2D1::PixelFormat(DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_PREMULTIPLIED), 96, 96);
        if (!px.empty())
            ui.studio.pen()->CreateBitmap(D2D1_SIZE_U{UINT32(w), UINT32(h)}, px.data(), UINT32(w * 4),
                                          &format, backdrop.put());
    }
    if (!backdrop) {
        ui.fill(b, ui.look.room());
        return;
    }
    const auto size = backdrop->GetPixelSize();
    const double factor = std::max(b.w / size.width, b.h / size.height);
    ui.clip(b);
    ui.picture(backdrop.get(), Box::around(b.middle(), factor * size.width, factor * size.height));
    ui.unclip();
}
void Room::ask(int clip) { sc_request(engine, clip); }
void Room::give(Item t, const Spot *at) {
    const Spot to = at ? Spot{at->x - area.x, area.bottom() - at->y} : Spot{};
    rounds.give(t, at ? &to : nullptr);
}
void Room::start(RoomGame game) {
    edges.stop(engine);
    sc_lure(engine, {});
    onFloor = false;
    rounds.start(game);
}
void Room::resetToys() {
    start(RoomGame::None);
}
void Room::stop() {
    dreams.stop();
    edges.stop(engine);
    ball.stop();
    toys.letGo();
    rounds.release();
    onFloor = inside = false;
}
wstring Room::news() {
    if (!rounds.said.empty())
        return std::exchange(rounds.said, {});
    if (!toys.said.empty())
        return std::exchange(toys.said, {});
    return std::exchange(ball.said, {});
}
void Room::draw(Ui &ui, const Box &a, const Company &c, Voice &voice, int pointerMode, double volume, bool outline) {
    if (!c.cat || a.w < 1 || a.h < 1)
        return;
    const double k = ui.k, now = ui.now, dt = ui.elapsed;
    const Floor floor{k, a.w, a.h};
    const SCOptions options = c.prefs.options();
    const auto &art = ToyArt::get(ui);
    if (area.w > 0 && (a.w != area.w || a.h != area.h))
        point = {std::clamp(point.x, 0., a.w), std::clamp(point.y, 0., a.h)};
    area = a;
    ball.resize(a.w, a.h);
    toys.resize(a.w, a.h);
    rounds.resize(a.w, a.h);
    rounds.selectPet(c.prefs.cat);
    if (cat != c.cat) {
        edges.stop(engine);
        sc_use_model(engine, c.cat->motion());
        if (cat && cat->body != c.cat->body)
            sc_request(engine, SCPerk);
        if (cat && cat->name != c.cat->name) {
            rounds.reset();
            sc_lure(engine, {});
            onFloor = false;
        }
        cat = c.cat;
        ball.suit(*cat);
        toys.family = cat->movement();
    }
    if (!live) {
        live = true;
        point = {a.w / 2 - .24 * options.size, a.h / 2 + .39 * options.size};
        sc_cursor_mode(engine, mode = pointerMode);
        sc_reset(engine);
    }

    // The hand. What it has hold of it keeps, wherever it goes. The names of the pages have their
    // own clicks.
    const bool over = ui.enabled && ui.over(a), below = over && ui.in.at.y > a.y + Ball::head;
    const bool busy_ = ball.isBusy() || toys.isBusy() || rounds.busy() || onFloor;
    if (over || busy_) {
        const Spot p{std::clamp(ui.in.at.x - a.x, 0., a.w), std::clamp(ui.in.at.y - a.y, 0., a.h)};
        if (p.x != point.x || p.y != point.y) {
            lastMoved = now;
            rounds.input();
        }
        point = p;
    }
    inside = over || busy_;
    const Spot at{point.x, a.h - point.y};
    rounds.setup(at, now, ui.reduced, c.prefs.independentPlay);
    if (over && (ui.in.wheel || ui.in.held || ui.in.pressed))
        rounds.input();
    auto response = rounds.handle(ui.in, at, below);
    if (response == Ball::Ignored && rounds.showsBall() && !toys.isBusy())
        response = ball.handle(ui.in, at, below, now, ui.reduced);
    if (response == Ball::Ignored && !rounds.progress().active() && !ball.isBusy())
        response = toys.handle(ui.in, at, below);
    SCInput in{};
    in.pressed = (below && response == Ball::Ignored ? ui.in.pressed & 7u : 0u) | (response == Ball::Tapped ? uint32_t(SCPrimary) : 0u);
    // What was pressed on the floor can be pulled across it.
    if (ui.in.pressed & SCPrimary)
        onFloor = below && response == Ball::Ignored;
    onFloor = onFloor && (ui.in.held & SCPrimary);
    in.held = onFloor ? SCPrimary : 0;
    in.scroll = over ? ui.in.wheel * .4 : 0; // about three lines to a notch, as on the desktop
    in.now = now;
    // Only the pet's floor shrinks in Peekaboo. Pointer, input history and all
    // three choices keep their full room coordinates, including at high DPI.
    in.pointer = {point.x * k, point.y * k};
    const SCDisplay room{0, 0, a.w * k, a.h * k};
    in.screen = room;
    in.screen.height = rounds.petHeight(a.h, dt) * k;
    in.scale = k;
    in.hold = ball.held;
    if (over && !ui.trail.empty()) {
        for (auto &s : ui.trail)
            s.p = {s.p.x - a.x * k, s.p.y - a.y * k};
        in.trail = ui.trail.data();
        in.trailCount = int32_t(std::min<size_t>(ui.trail.size(), SCTrailCount));
    }
    sc_gesture(engine, over ? c.touch : SCGesture{});
    sc_nap_after(engine, c.prefs.motion().sleep);
    const bool allowed = over && !rounds.progress().active() && !rounds.needsFrame() && !ui.reduced &&
                         !ball.needsFrame() && !toys.needsFrame() && response == Ball::Ignored &&
                         !c.touch.live;
    edges.prepare(engine, in, options, room, {}, c.prefs.edges, allowed);
    SCOutput f = sc_step(engine, options, in);
    edges.finish(engine, f, now, options.size * k);
    sc_portrait(engine, &portrait);
    ball.grip(portrait, now);
    dreams.update(*cat, portrait, f, in.screen, k, now, c.prefs.tricks && c.prefs.enabled && !ui.reduced);
    // What he would like best: the ball that was thrown, or one of the toys.
    SCLure lure{};
    const SCLure toy = toys.animate(f, floor, dt, rounds.focus());
    const bool chased =
        rounds.showsBall() && ball.animate(f, portrait, floor, now, dt, ui.reduced, lure);
    rounds.update(floor, f, dt);
    if (!chased)
        lure = rounds.lure(floor, toy);
    if (const auto noise = rounds.effect(); noise != Noise::None && c.prefs.sound && volume > 0)
        Foley::play(noise, volume * .9, SCFlourishNone, true);
    sc_lure(engine, lure);
    // With the arrow beside him he goes after them all the same.
    if (const int wanted = lure.kind != SCLureNone || ball.carrying() ? 2 : pointerMode; wanted != mode)
        sc_retarget(engine, mode = wanted, options.size);
    voice.match(cat, options.speed);
    voice.react(f, engine, c.prefs.sound, volume);

    ui.clip(a);
    rounds.below(ui, floor);
    if (rounds.showsBall())
        ball.below(ui, floor, art[ToyArt::YarnBall], art[ToyArt::Tennis]);
    toys.below(ui, floor);
    paint(ui, marks, *cat, portrait, f, a, outline, spare, [&] {
        if (rounds.showsBall())
            ball.above(ui, floor, art[ToyArt::Tennis]);
        toys.above(ui, floor);
        rounds.above(ui, floor);
    });
    if (dreams.active())
        ui.raw([&] { dreams.draw(ui.studio, {}); });
    if (const double repeat = edges.repeatY()) {
        const RECT clip = pixels(a, ui.k);
        ui.lift();
        ui.studio.draw(*cat, portrait, *ui.page, f.anchor.x, f.anchor.y + repeat, outline || !cat->paleLine, true, &clip);
        ui.lower();
    }
    ui.unclip();
    const bool busy = edges.traveling() || (rounds.showsBall() && ball.needsFrame()) ||
                      rounds.needsFrame() || toys.needsFrame() || now - lastMoved < .35 ||
                      f.velocity > 8;
    ui.again(busy ? 0
             : c.prefs.independentPlay && !ui.reduced && !rounds.progress().active()
                 ? std::min(f.nextTick, .065)
                 : f.nextTick);
}
} // namespace win
