#include "Toys.hpp"

namespace win {
// ---- The ball ---------------------------------------------------------------------------------------
bool Yarn::has(Spot p, bool withThread) const {
    const Spot m = middle();
    return std::hypot(p.x - m.x, p.y - m.y) < radius + 14 ||
           (withThread && std::any_of(thread.begin(), thread.end(), [&](Spot t) { return std::hypot(p.x - t.x, p.y - t.y) < 12; }));
}
void Yarn::drop(Spot mouth, Spot feet, bool gently) {
    spot = within({mouth.x, feet.y});
    hop = gently ? 0 : std::max(0., (mouth.y - spot.y) / .951 - radius);
    pace = gently ? Spot{} : Spot{mouth.x > bounds.x + bounds.w / 2 ? -85. : 85., -64};
    quiet = rising = 0;
    held = false;
}
Spot Yarn::within(Spot p) const { return {std::clamp(p.x, bounds.x, bounds.right()), std::clamp(p.y, bounds.y, bounds.bottom())}; }
void Yarn::resize(const Box &area, bool reset) {
    if (area.w <= 80 || area.h <= 80)
        return;
    const Box was = bounds;
    bounds = {radius + 8, 9, area.w - 2 * radius - 24, area.h - 2 * radius - 26};
    if (was.w <= 0 || reset) {
        spot = {area.w * .76, area.h * .27};
        angle = -.27;
        pace = {};
        held = false;
    } else
        spot = within({bounds.x + (spot.x - was.x) * bounds.w / was.w, bounds.y + (spot.y - was.y) * bounds.h / was.h});
    hop = rising = 0;
    thread.clear();
    for (int t = 0; t < 15; t++)
        thread.push_back({spot.x + t * 4.6, spot.y + 2 + 3.4 * std::sin(t * .62)});
    prior = thread;
    quiet = 0;
}
void Yarn::put(Spot p) {
    const auto old = spot;
    spot = within({p.x, p.y - radius * .951});
    for (auto &k : thread)
        k = within(k + (spot - old));
    prior = thread;
    held = false;
    hop = rising = quiet = 0;
    pace = {};
}
void Yarn::aim(Spot p, bool gently) {
    if (held)
        return;
    const double x = p.x - spot.x, y = (p.y - spot.y - radius * .951) / tilt;
    const double distance = std::max(1., std::hypot(x, y));
    const double seconds = (gently ? .84 : .52) + std::clamp((distance - 520.) / 1600., 0., .78);
    // Invert the rolling friction in step() so an accessible toss reaches
    // the other side even in an ultra-wide window. Hand flicks stay capped.
    const double speed =
        (distance + 46. / 1.05 * seconds) * 1.05 / (1 - std::exp(-1.05 * seconds)) - 46. / 1.05;
    pace = {x / distance * speed, y / distance * speed};
    rising = std::max(rising, gently ? 0. : 104.);
    quiet = 0;
}
void Yarn::pickUp(Spot p, Spot press, double time) {
    flick = {press, {}, time, false};
    held = true;
    heldFor = hop = rising = quiet = 0;
    target = {p.x, p.y - radius * .951};
}
void Yarn::drag(Spot p, double time) {
    if (!held || (p.x == flick.at.x && p.y == flick.at.y))
        return;
    target = {p.x, p.y - radius * .951};
    const double dt = std::max(1. / 500, time - flick.time), ease = 1 - std::exp(-dt / .055);
    flick.velocity.x += ((p.x - flick.at.x) / dt - flick.velocity.x) * ease;
    flick.velocity.y += ((p.y - flick.at.y) / (tilt * dt) - flick.velocity.y) * ease;
    flick.at = p;
    flick.time = time;
    flick.pending = true;
}
void Yarn::release(bool gently, double time) {
    if (!held)
        return;
    held = false;
    if (time >= 0) {
        const double rest = std::max(0., time - flick.time);
        if (flick.pending) {
            // A press, drag and release can all arrive before the next tick.
            // Consume the unsampled endpoint once, including the trailing yarn.
            const Spot end = within(target);
            angle -= (end.x - spot.x + (end.y - spot.y) * .6) / radius;
            spot = end;
            if (!thread.empty())
                trail();
            const double coast = std::exp(-rest / .070);
            pace = {flick.velocity.x * coast, flick.velocity.y * coast};
        }
        if (rest >= .14)
            pace = {};
    }
    flick = {};
    // Leave slow placements still and keep a hand throw within reach.
    const double fast = speed(), keep = gently || fast < 60 ? 0 : std::min(1., 1100 / fast);
    pace = {pace.x * keep, pace.y * keep};
    quiet = 0;
}
void Yarn::push(double x, double y, double up) {
    pace = {pace.x + x, pace.y + y};
    rising = std::max(rising, up);
    if (const double fast = speed(); fast > 1500)
        pace = {pace.x * 1500 / fast, pace.y * 1500 / fast};
    quiet = 0;
}
bool Yarn::swat(Spot paw, Spot way, double unit, bool both) {
    if (held)
        return false;
    // The middle of what is seen of it is well above the point where it touches the floor. A click
    // right on the ball has to land, even with the smallest paws.
    const double dx = spot.x - paw.x;
    const bool direct = std::hypot(dx, middle().y - paw.y) <= radius + 6;
    const double dy = direct ? middle().y - paw.y : (spot.y - paw.y) / tilt, gap = std::hypot(dx, dy);
    if (!direct && gap >= radius + 26 * unit + 8)
        return false;
    // Mostly the way the paw went, partly away from where it landed.
    const double facing = std::max(std::hypot(way.x, way.y / tilt), .001), part = gap > 4 ? .45 / gap : 0;
    const double x = way.x / facing + dx * part, y = way.y / tilt / facing + dy * part, total = std::max(std::hypot(x, y), .001);
    const double force = (760 + 160 * unit) * (both ? 1.4 : 1);
    pace = {pace.x * .2, pace.y * .2};
    push(x / total * force, y / total * force, 210);
    return true;
}
bool Yarn::nudge(Spot chest, Spot body, double reach) {
    if (held || hop >= radius * 1.5)
        return false;
    const double dx = spot.x - chest.x, dy = (spot.y - chest.y) / tilt, gap = std::max(std::hypot(dx, dy), .001), near_ = reach + radius;
    if (gap >= near_)
        return false;
    const double x = dx / gap, y = dy / gap;
    spot = within({spot.x + x * (near_ - gap), spot.y + y * (near_ - gap) * tilt});
    const double closing = (body.x - pace.x) * x + (body.y - pace.y) * y;
    if (closing <= 0)
        return false;
    push(x * closing * 1.12, y * closing * 1.12, closing > 500 ? 90 : 0);
    return closing > 40;
}
void Yarn::step(double elapsed) {
    if (!moving() || thread.empty() || elapsed <= 0)
        return;
    for (double left = std::min(.08, elapsed); left > 1e-7;) {
        const double t = std::min(1 / 120., left);
        left -= t;
        const Spot before = spot;
        if (held) {
            flick.pending = false;
            heldFor += t;
            const double take = std::max(1 - std::exp(-t / .035), std::min(1., heldFor / .3));
            spot = within({spot.x + (target.x - spot.x) * take, spot.y + (target.y - spot.y) * take});
            const double ease = 1 - std::exp(-t / .06);
            pace.x += ((spot.x - before.x) / t - pace.x) * ease;
            pace.y += ((spot.y - before.y) / tilt / t - pace.y) * ease;
        } else {
            const double fast = speed(), next = std::max(0., fast * std::exp(-1.05 * t) - 46 * t), keep = fast > 0 ? next / fast : 0;
            pace = {pace.x * keep, pace.y * keep};
            const Spot to{spot.x + pace.x * t, spot.y + pace.y * tilt * t};
            spot = within(to);
            if (to.x != spot.x)
                pace.x *= -.72;
            if (to.y != spot.y)
                pace.y *= -.72;
            if (hop > 0 || rising > 0) {
                rising -= 1500 * t;
                hop += rising * t;
                if (hop <= 0) {
                    hop = 0;
                    rising = rising < -90 ? -rising * .42 : 0;
                }
            }
            quiet = next < 1 && hop == 0 ? quiet + t : 0;
        }
        angle -= (spot.x - before.x + (spot.y - before.y) * .6) / radius;
        trail();
    }
}
/// A short strip of thread. It follows the ball and settles the way it last rolled.
void Yarn::trail() {
    const size_t n = thread.size();
    thread[0] = {spot.x, spot.y + 1.5 + hop * .5};
    for (size_t i = 1; i < n; i++) {
        const Spot at = thread[i], former = prior[i];
        prior[i] = at;
        thread[i] = {at.x + .80 * (at.x - former.x), at.y + .80 * (at.y - former.y)};
    }
    for (int pass = 0; pass < 4; pass++)
        for (size_t i = 1; i < n; i++) {
            const double dx = thread[i].x - thread[i - 1].x, dy = thread[i].y - thread[i - 1].y, far_ = std::hypot(dx, dy);
            if (far_ <= 5)
                continue;
            const double first = i == 1 ? 0 : .42, adjust = 1 - 5 / far_;
            thread[i - 1] = {thread[i - 1].x + first * adjust * dx, thread[i - 1].y + first * adjust * dy};
            thread[i] = {std::clamp(thread[i].x - (1 - first) * adjust * dx, bounds.x - 24, bounds.right() + 24),
                         std::clamp(thread[i].y - (1 - first) * adjust * dy, bounds.y - 6, bounds.bottom() + 34)};
        }
    // A long throw can outrun the slack. Carry it along rather than stretch.
    for (size_t i = 1; i < n; i++) {
        const double dx = thread[i].x - thread[i - 1].x, dy = thread[i].y - thread[i - 1].y, far_ = std::hypot(dx, dy);
        if (far_ > 9)
            thread[i] = {thread[i - 1].x + dx * 9 / far_, thread[i - 1].y + dy * 9 / far_};
    }
}
void Yarn::draw(Ui &ui, const Floor &f, const Art &ball, bool tennis) const {
    if (!tennis && thread.size() > 2) {
        vector<Spot> path{f.page(thread[0])};
        for (size_t i = 1; i + 1 < thread.size(); i++) {
            const Spot a = path.back(), c = f.page(thread[i]), b = f.page({(thread[i].x + thread[i + 1].x) / 2, (thread[i].y + thread[i + 1].y) / 2});
            for (int s = 1; s <= 5; s++) {
                const double t = s / 5., u = 1 - t, m = 3 * u * t * (u + t);
                path.push_back({u * u * u * a.x + m * c.x + t * t * t * b.x, u * u * u * a.y + m * c.y + t * t * t * b.y});
            }
        }
        path.push_back(f.page(thread.back()));
        ui.line(path, {1, 1, 1, .68f}, 4.2);
        ui.line(path, {.95f, .48f, .17f, 1}, 2.2);
    }
    // The shadow stays on the floor and softens as the ball leaves it.
    const double spread = radius * (1 + hop / 120);
    vector<Spot> shade;
    for (int i = 0; i < 48; i++)
        shade.push_back(f.page({spot.x + hop * .3 + spread * std::cos(i * pi / 24), spot.y + spread * .34 * std::sin(i * pi / 24)}));
    ui.shape(shade, {0, 0, 0, float(.13 / (1 + hop / 26))});
    const Spot m = f.page(middle());
    if (tennis) {
        ui.place(ball, m, 2.42 * radius / std::max(1., ball.w), 1, -angle);
        return;
    }
    ui.disc(m, radius + 1.5, {1, 1, 1, .95f});
    ui.place(ball, m, 2 * radius * 1.15 / std::max(1., ball.w), 1, -angle);
}

// ---- In a hand, and in his mouth ---------------------------------------------------------------------------
void Ball::resize(double wide, double high, bool reset) {
    if (wide <= 120 || high <= 120 || (!reset && ready && wide == w && high == h))
        return;
    stop();
    w = wide, h = high;
    yarn.resize({0, 0, w, h - head}, reset);
    ready = true;
}
void Ball::suit(const Cat &pet) {
    lip = canine(pet.movement()) ? mouthRest(pet) : std::array<double, 4>{};
    if (dog == canine(pet.movement()))
        return;
    stop();
    dog = canine(pet.movement());
    resize(w, h, true);
}
void Ball::stop() {
    known = pressing = false;
    held = SCHoldNothing;
    yarn.release(true);
    chaseUntil = leaveAloneUntil = 0;
    carriedSince = releasedAt = -1;
}
void Ball::give(const Spot *at, double now, bool gently) {
    if (!ready || pressing)
        return;
    stop();
    if (at) {
        yarn.put(*at);
    } else {
        if (!gently)
            yarn.swat(yarn.foot(), {yarn.foot().x < w * .5 ? 1. : -1., .11}, 1., false);
        chaseUntil = now + 9;
        said = dog ? L"Fetch!" : L"Yarn tossed";
    }
}
void Ball::toss(Spot target, double now, bool gently) {
    if (!ready || pressing)
        return;
    stop();
    yarn.aim(target, gently);
    leaveAloneUntil = now + (gently ? 1.66 : 1.34);
    chaseUntil = now + 5;
}
void Ball::grip(SCPortrait &p, double now) {
    if (!dog || (!carrying() && releasedAt < 0))
        return;
    const double t = carrying() ? ramp(0, .11, now - carriedSince) : 1 - ramp(0, .16, now - releasedAt);
    if (!carrying() && t <= 0)
        releasedAt = -1;
    p.face.jaw += (.82f - p.face.jaw) * float(t);
    p.face.articulation += (1.f - p.face.articulation) * float(t);
}
void Ball::take() {
    if (held != SCHoldNothing || !pressing)
        return;
    held = SCHoldBall;
    yarn.pickUp(pointer, press, beganAt);
    said = dog ? L"Let go to throw" : L"Yarn";
}
Ball::Response Ball::handle(const Input &in, Spot p, bool here, double now, bool gently) {
    pointer = p;
    const double time = in.mouseTime >= 0 ? in.mouseTime : now;
    if (here && (in.pressed & SCPrimary)) {
        if (carrying() || !yarn.has(p, !dog))
            return Ignored;
        press = p;
        pressing = true;
        chaseUntil = 0;
        pressedAt = now;
        beganAt = time;
        return Taken;
    }
    if (!pressing)
        return Ignored;
    // Ui may consume the last mouse move and button-up in one frame.
    if (std::hypot(press.x - p.x, press.y - p.y) > 4)
        take();
    if (held == SCHoldBall)
        yarn.drag(p, in.movedAt >= 0 ? in.movedAt : time);
    if (in.released & SCPrimary) {
        pressing = false;
        if (std::exchange(held, SCHoldNothing) != SCHoldBall)
            return Tapped;
        yarn.release(gently, time);
        if (yarn.speed() > 60) {
            chaseUntil = now + 9;
            said = dog ? L"Fetch!" : L"Yarn tossed";
        }
        return Ignored;
    }
    return Ignored;
}
/// From where he got hold of it back to the hand. It is only seen in front of his face while that is
/// turned to us.
void Ball::bringBack(const SCOutput &f, const SCPortrait &p, const Floor &room, double elapsed, double now, bool gently) {
    const double k = room.k, span = p.span / k;
    const Spot root = room.up(f.anchor), feet = room.up(f.paws);
    auto bite = lip[3] ? lip : std::array<double, 4>{0, -1.44, 1.183, 1};
    bite[1] -= .106;
    bite[2] -= .13;
    const auto offset = projectFace(p, {}, bite, -2).value_or(p.head);
    const Spot at{root.x + offset.x / k, root.y - offset.y / k};
    const double t = ramp(0, .18, elapsed);
    const double away = std::hypot(f.paws.x - f.hotspot.x, f.paws.y - f.hotspot.y) / k;
    const bool there = elapsed > .38 && away < 22 && f.clip != SCPounce;
    if (there || elapsed > 3.2 || f.clip == SCSpin) {
        carriedSince = -1;
        releasedAt = now;
        yarn.drop(at, feet, gently);
        leaveAloneUntil = now + .8;
        said = L"Another throw?";
        return;
    }
    mouth.at = {mix(caughtAt.x, at.x, t), mix(caughtAt.y, at.y, t)};
    mouth.scale = mix(Yarn::radius, .225 * span, t) / 19;
    mouth.seen = std::clamp(1 + std::cos(p.yaw) * 1.85 * t, 0., 1.);
}
bool Ball::animate(const SCOutput &f, const SCPortrait &p, const Floor &room, double now, double dt, bool gently, SCLure &lure) {
    lure = {};
    if (carrying()) {
        lastRoot = f.anchor;
        bringBack(f, p, room, now - carriedSince, now, gently);
        return true;
    }
    if (pressing && now - pressedAt > .22)
        take();
    const double unit = f.tile / sc_tile_for_size(108) / room.k;
    if (now > chaseUntil)
        chaseUntil = 0;
    const bool chasing = chaseUntil > 0 && !pressing;
    const Spot paw = room.up(f.paws), foot = yarn.foot(), at = room.up(f.anchor);
    const Spot ahead{(f.paws.x - f.anchor.x) / room.k, (f.anchor.y - f.paws.y) / room.k};
    const bool landed = f.clip == SCPounce && f.phase >= .5 && f.phase <= .84 && std::hypot(paw.x - foot.x, paw.y - foot.y) < Yarn::radius + 30 * unit;
    if (chasing && landed && now > leaveAloneUntil) {
        chaseUntil = 0;
        if (dog) {
            caughtAt = yarn.middle();
            carriedSince = now;
            releasedAt = -1;
            bringBack(f, p, room, 0, now, gently);
            return true;
        }
        yarn.swat(foot, ahead, unit, false);
        said = L"Caught it!";
    }
    // Reaching for the ball should not knock it away first.
    const Spot m = yarn.middle();
    const bool aiming = std::hypot(pointer.x - m.x, pointer.y - m.y) < Yarn::radius + 34;
    if (known && dt > 0 && !aiming && held == SCHoldNothing && !chasing && now > leaveAloneUntil) {
        const Spot chest{at.x + ahead.x * .143, at.y + ahead.y * .143};
        const Spot body{(f.anchor.x - lastRoot.x) / room.k / dt, (lastRoot.y - f.anchor.y) / room.k / dt / Yarn::tilt};
        if (yarn.nudge(chest, body, 15 * unit))
            said = dog ? L"Ball rolling" : L"Batting the yarn";
    }
    lastRoot = f.anchor;
    known = true;
    if (!landed && now > leaveAloneUntil)
        for (const auto &r : f.rings)
            if (r.age == 0 && yarn.swat(room.up(r.at), {r.way.x, -r.way.y}, unit, r.reach > 1.2)) {
                if (dog)
                    chaseUntil = now + 9;
                said = dog ? L"Fetch!" : L"Batting the yarn";
            }
    yarn.step(dt);
    if (chaseUntil <= 0)
        return false;
    lure = {SCLurePrey, room.down(yarn.foot()), 0};
    return true;
}
void Ball::below(Ui &ui, const Floor &f, const Art &wool, const Art &tennis) const {
    if (ready && !carrying())
        yarn.draw(ui, f, dog ? tennis : wool, dog);
}
void Ball::above(Ui &ui, const Floor &f, const Art &tennis) const {
    if (ready && carrying())
        ui.place(tennis, f.page(mouth.at), mouth.scale, 1, .52, mouth.seen);
}

// ---- The toys --------------------------------------------------------------------------------------------------
Toys::Toys() : dice(std::random_device{}()) {}
const wchar_t *Toys::name(Toy t, SCSpecies family) {
    static const wchar_t *const names[] = {L"Fish", L"Laser dot", L"Butterfly", L"Cardboard box"};
    static constexpr const wchar_t *treats[] = {L"Fish", L"Biscuit", L"Strawberry", L"Carrot", L"Bamboo shoot", L"Apple", L"Fish", L"Biscuit",
                                               L"Apple", L"Strawberry", L"Apple", L"Carrot", L"Biscuit", L"Fish"};
    static_assert(std::size(treats) == SCSpeciesCount);
    return t == Toy::Fish ? treats[family] : names[int(t)];
}
const wchar_t *Toys::help(Toy t, SCSpecies family) {
    static const wchar_t *const words[] = {L"Drop a fish", L"Switch the laser dot on or off", L"Let a butterfly in or out", L"Put a box down, or take it away"};
    static constexpr const wchar_t *treats[] = {L"Give a fish", L"Give a biscuit", L"Give a strawberry", L"Give a carrot", L"Give a bamboo shoot", L"Give an apple",
                                              L"Give a fish", L"Give a biscuit", L"Give an apple", L"Give a strawberry",
                                              L"Give an apple", L"Give a carrot", L"Give a biscuit", L"Give a fish"};
    static_assert(std::size(treats) == SCSpeciesCount);
    return t == Toy::Fish ? treats[family] : words[int(t)];
}
ToyArt &ToyArt::get(Ui &ui) {
    if (!ui.playArt)
        ui.playArt = std::make_shared<ToyArt>(ui);
    return *ui.playArt;
}
ToyArt::ToyArt(Ui &ui) {
    // One above the other in a picture, made by the Mac's own drawing of them. See Signs.swift.
    struct Cut {
        int w, h;
        double ax, ay;
    };
    // Both parcel layers turn about one floor point. The artwork specifies the
    // anchors from the bottom, while Ui::place measures from the top.
    static constexpr Cut cuts[Berry0] = {{240, 96, .5, .5},       {162, 84, .5, .5},     {162, 84, .5, .5},     {162, 84, .5, .5}, {96, 96, .5, .5},
                                         {66, 93, 3. / 22, 16. / 31}, {42, 72, .5, 13. / 24}, {492, 312, .5, 1 - 34. / 104}, {336, 150, .5, 1 - 16. / 50},
                                         {138, 138, .5, .5},      {186, 126, .5, .5},     {186, 126, .5, .5},     {186, 126, .5, .5}};
    int wide = 0, high = 0, top = 0;
    const auto all = decode(Resource::find(L"TOYS", L"PNG"), wide, high);
    for (int i = 0; i < Berry0; i++) {
        const auto &c = cuts[i];
        if (!all.empty() && c.w <= wide && top + c.h <= high)
            arts[size_t(i)] = ui.art(&all[size_t(top) * wide * 4], c.w, c.h, wide * 4, 3, c.ax, c.ay);
        top += c.h;
    }
    const auto garden = decode(Resource::find(L"GARDEN", L"PNG"), wide, high);
    if (!garden.empty() && wide == 168 && high == (YarnBall - Berry0) * 144)
        for (int row = 0; row < YarnBall - Berry0; row++)
            arts[Berry0 + row] = ui.art(garden.data() + row * 144 * wide * 4, wide, 144, wide * 4, 3, .5, .5);
    const wchar_t *const loose[] = {L"BALL",         L"PLAY_BUBBLE", L"PLAY_MOUSE",
                                    L"PLAY_FEATHER", L"PLAY_SPARK",  L"PLAY_TARGET"};
    for (int i = YarnBall; i < pieces; ++i) {
        const auto px = decode(Resource::find(loose[i - YarnBall], L"PNG"), wide, high);
        if (!px.empty())
            arts[i] = ui.art(px.data(), wide, high, wide * 4, i == YarnBall ? wide / 48. : 3., .5, .5);
    }
    // Cache each cell with its own mip chain. Filtering cannot sample a
    // neighbouring pose and a horizontal flip keeps the runner centred.
    constexpr int width = 216, height = 138, columns = 4;
    const auto cells = decode(Resource::find(L"PLAY_CLOCKWORK", L"PNG"), wide, high);
    if (!cells.empty() && wide == columns * width && high == clockFrames / columns * height)
        for (int n = 0; n < clockFrames; ++n) {
            const int x = n % columns * width, y = n / columns * height;
            clockwork[n] = ui.art(cells.data() + 4 * (y * wide + x), width, height, wide * 4, 3, .5, .5);
        }
}
void Toys::resize(double wide, double high) {
    if (wide <= 120 || high <= 120 || (wide == w && high == h))
        return;
    const double kx = w > 0 ? wide / w : 1, ky = h > 0 ? high / h : 1;
    w = wide, h = high;
    for (auto &f : fish)
        f.at = {f.at.x * kx, f.at.y * ky};
    for (Spot *p : {&box, &dot, &fly, &dashFrom, &dashTo, &goal})
        *p = {p->x * kx, p->y * ky};
}
void Toys::reset() {
    fish.clear();
    eaten = 0;
    wasInside = false;
    rock = 0;
    boxAge = 9;
    said.clear();
    std::fill(std::begin(out), std::end(out), false);
    letGo();
}
void Toys::putAway(Toy t) {
    if (picked == int(t))
        letGo();
    if (t == Toy::Fish)
        fish.clear(), eaten = 0;
    if (t == Toy::Box)
        wasInside = false;
    out[int(t)] = false;
}
Item Toys::heldItem() const {
    constexpr Item items[] = {SCRoamFood, SCRoamLaser, SCRoamButterfly, SCRoamBox};
    return picked < 0 ? SCRoamNone : items[picked];
}
/// Somewhere in the room, not right where he is.
Spot Toys::spot(Spot p, double by, double margin) {
    Spot q{w / 2, h / 3};
    for (int i = 0; i < 24; i++) {
        q = {random(margin, std::max(margin + 1, w - margin)), random(40, std::max(41., h - 130))};
        if (std::hypot(q.x - p.x, q.y - p.y) > by && (!isOut(Toy::Box) || std::hypot(q.x - box.x, q.y - box.y) > 90))
            break;
    }
    return q;
}
void Toys::give(Toy t, Spot pointer, const Spot *at, bool gently) {
    letGo();
    const Spot drop = at ? inside(*at, t) : Spot{};
    if (t == Toy::Fish) {
        if (fish.size() >= 5)
            return;
        Fish f;
        f.at = at ? drop : spot(pointer, 130);
        f.turned = random(0, 1) < .5;
        f.high = gently ? 0 : at ? 35 : 300;
        fish.push_back(f);
        static constexpr const wchar_t *treats[] = {L"A fish!", L"A biscuit!", L"A strawberry!", L"A carrot!", L"A bamboo shoot!", L"An apple!",
                                                  L"A fish!", L"A biscuit!", L"An apple!", L"A strawberry!", L"An apple!",
                                                  L"A carrot!", L"A biscuit!", L"A fish!"};
        static_assert(std::size(treats) == SCSpeciesCount);
        said = treats[family];
        return;
    }
    bool &there = out[int(t)];
    if (there && !at) {
        there = false;
        return;
    }
    if (t == Toy::Laser) {
        dot = at ? drop : spot(pointer, 110);
        rest = random(1.4, 2.2);
        dark = dashFor = 0;
    } else if (t == Toy::Butterfly) {
        fly = at ? Spot{drop.x, drop.y - 41} : Spot{random(0, 1) < .5 ? -20 : w + 20, h * .5};
        flyPace = {};
        height = at ? 46 : 90;
        goalFor = 0;
        misses = 0;
        perched = 0;
    } else {
        there = false; // or it would have to keep away from itself
        box = at ? drop : spot(pointer, 150, 80);
        boxAge = 0;
    }
    there = true;
    said = name(t);
}
/// The nearest place in the room where all of it can be seen.
Spot Toys::inside(Spot p, Toy t) const {
    const double margin = t == Toy::Box ? 74 * unit : std::max(18., 30 * unit), floor = t == Toy::Box ? 42 * unit : t == Toy::Butterfly ? 56 : 28;
    const double ceiling = 50 + (t == Toy::Box ? 75 * unit : 40);
    return {std::min(w - margin, std::max(margin, p.x)), std::min(h - ceiling, std::max(floor, p.y))};
}
void Toys::letGo() {
    if (picked == int(Toy::Laser))
        rest = 2;
    picked = -1;
}
Ball::Response Toys::handle(const Input &in, Spot p, bool here) {
    const auto near_ = [&](Spot q, double far_) { return std::hypot(p.x - q.x, p.y - q.y) < far_; };
    if (here && (in.pressed & SCPrimary)) {
        letGo();
        const auto i = std::find_if(fish.rbegin(), fish.rend(), [&](const Fish &f) { return near_(f.at, 29 * unit); });
        if (isOut(Toy::Butterfly) && near_({fly.x, fly.y + height * .927}, 26))
            picked = int(Toy::Butterfly);
        else if (isOut(Toy::Laser) && dark <= 0 && near_(dot, 22))
            picked = int(Toy::Laser);
        else if (isOut(Toy::Box) && !wasInside && std::abs(p.x - box.x) < 57 * unit && std::abs(p.y - box.y - 18 * unit) < 43 * unit)
            picked = int(Toy::Box);
        else if (i != fish.rend() && !(i + 1 == fish.rend() && eaten > 0)) { // not while he is eating it
            std::rotate(i.base() - 1, i.base(), fish.end());
            picked = int(Toy::Fish);
        } else
            return Ball::Ignored;
        pickedAt = p;
        pickedMoved = false;
        return Ball::Taken;
    }
    if (picked < 0)
        return Ball::Ignored;
    if (in.released & SCPrimary) {
        const bool moved = pickedMoved;
        letGo();
        return moved ? Ball::Taken : Ball::Tapped;
    }
    if (!pickedMoved && near_(pickedAt, 4))
        return Ball::Taken;
    pickedMoved = true;
    const Spot to = inside(p, Toy(picked));
    switch (Toy(picked)) {
    case Toy::Laser:
        dot = to;
        dark = dashFor = 0;
        break;
    case Toy::Box: box = to; break;
    case Toy::Butterfly:
        fly = {to.x, to.y - 41};
        height = 46;
        perched = goalFor = 0;
        flyPace = {};
        break;
    case Toy::Fish:
        if (!fish.empty())
            fish.back() = {to, fish.back().turned, 0, 0, 3};
        break;
    }
    return Ball::Taken;
}
void Toys::Fish::fall(double dt) {
    if (resting())
        return;
    falling -= 2300 * dt;
    high += falling * dt;
    if (high <= 0) {
        high = 0;
        falling = -falling * .34;
        if (++bounces >= 3)
            falling = 0;
    }
}
void Toys::dart() {
    const double way = random(0, 2 * pi), far_ = random(130, 330);
    Spot to{dot.x + std::cos(way) * far_, dot.y + std::sin(way) * far_ * .6};
    if (to.x < 40 || to.x > w - 40)
        to.x = dot.x - std::cos(way) * far_;
    if (to.y < 30 || to.y > h - 110)
        to.y = dot.y - std::sin(way) * far_ * .6;
    dashFrom = dot;
    dashTo = {std::min(w - 30, std::max(30., to.x)), std::min(h - 90, std::max(26., to.y))};
    dashAge = 0;
    dashFor = std::max(.16, std::hypot(dashTo.x - dot.x, dashTo.y - dot.y) / 1050);
    rest = random(2.2, 3.6);
}
void Toys::runLaser(const Spot *landed, double dt) {
    if (dark > 0) {
        dark -= dt;
        if (dark <= 0) {
            dot = spot(dot, 120);
            rest = random(1.8, 2.8);
        }
        return;
    }
    if (dashFor > 0) {
        dashAge += dt;
        const double u = std::min(1., dashAge / dashFor), e = u * u * (3 - 2 * u);
        dot = {dashFrom.x + (dashTo.x - dashFrom.x) * e, dashFrom.y + (dashTo.y - dashFrom.y) * e};
        if (u >= 1)
            dashFor = 0;
        return;
    }
    rest -= dt;
    if (landed && std::hypot(landed->x - dot.x, landed->y - dot.y) < 44 * unit) {
        // Under his paws. Now and then it really is gone, for a moment.
        if (random(0, 1) < .3) {
            dark = 1.3;
            said = L"Got it! Or not?";
        } else {
            said = L"Almost!";
            dart();
        }
    } else if (rest <= 0)
        dart();
}
void Toys::runButterfly(const SCOutput &f, Spot crown, Spot him, double dt) {
    const bool leaping = f.clip == SCLeap;
    if (leaping && !wasLeaping && std::hypot(fly.x - him.x, fly.y - him.y) < 110 * unit) {
        misses++;
        lifted = 1;
        flyPace.x += (fly.x > him.x ? 1 : -1) * 150;
        said = L"Missed!";
    }
    wasLeaping = leaping;
    if (perched > 0) {
        perched -= dt;
        // It holds on to one of his ears.
        fly = {crown.x, him.y};
        height = (crown.y - him.y) / .927;
        if (perched <= 0) {
            lifted = .8;
            misses = 0;
            goalFor = 0;
        }
        return;
    }
    goalFor -= dt;
    if (goalFor <= 0) {
        // Mostly round and about, and then right over his nose.
        goal = random(0, 1) < .55 ? Spot{him.x + random(-60, 60), him.y + random(-36, 22)} : spot(him, 90);
        goalFor = random(1.3, 2.9);
    }
    lifted = std::max(0., lifted - dt / 1.1);
    // Tired of the game, it sits down on the best seat in the room.
    const bool brave = misses >= 3 && lifted == 0 && !leaping;
    if (brave)
        goal = him;
    const Spot to = goal - fly;
    const double far_ = std::max(1., std::hypot(to.x, to.y)), pace = std::min(135., far_ * 1.8);
    flyPace.x += (to.x / far_ * pace - flyPace.x) * std::min(1., dt * 2.6) + std::sin(clock * 5.1) * 46 * dt * 6;
    flyPace.y += (to.y / far_ * pace - flyPace.y) * std::min(1., dt * 2.6) + std::cos(clock * 4.3) * 26 * dt * 6;
    fly = {std::min(w - 14, std::max(14., fly.x + flyPace.x * dt)), std::min(h - 70, std::max(16., fly.y + flyPace.y * dt))};
    const double level = (brave ? 72 : 64) + 17 * std::sin(clock * 2.3) + 6 * std::sin(clock * 7.9) + 74 * std::sin(pi * std::min(1., lifted));
    height += (level * unit - height) * std::min(1., dt * 7);
    if (brave && std::hypot(fly.x - him.x, fly.y - him.y) < 13 * unit) {
        perched = 3.6;
        said = L"Shh. Don’t move.";
    }
}
SCLure Toys::animate(const SCOutput &f, const Floor &room, double dt, Item focus) {
    unit = f.tile / sc_tile_for_size(108) / room.k;
    clock += dt;
    his = room.up(f.anchor);
    Spot landing;
    const Spot *landed = nullptr;
    for (const auto &r : f.rings)
        if (r.age == 0 && !landed) {
            landing = room.up(r.at);
            landed = &landing;
        }
    for (auto &one : fish)
        one.fall(dt);
    if (f.clip == SCEat && !fish.empty() && picked != int(Toy::Fish)) {
        eaten += dt;
        if (eaten > meal) {
            fish.erase(fish.begin());
            eaten = 0;
            said = fish.empty() ? L"All gone" : L"And another one";
        }
    }
    if (isOut(Toy::Laser) && picked != int(Toy::Laser))
        runLaser(landed, dt);
    if (isOut(Toy::Butterfly) && picked != int(Toy::Butterfly))
        runButterfly(f, room.up(f.crown), his, dt);
    boxAge += dt;
    if ((f.boxed != 0) != wasInside)
        rock = 1;
    wasInside = f.boxed != 0;
    rock *= std::exp(-dt / .16);

    if (picked >= 0)
        return {};
    const auto want = [&](SCLureKind kind, Spot p, double high = 0) { return SCLure{kind, room.down(p), high * room.k}; };
    if (focus == SCRoamLaser && isOut(Toy::Laser) && dark <= 0)
        return want(SCLurePrey, dot);
    if (focus == SCRoamButterfly && isOut(Toy::Butterfly) && perched <= 0)
        return want(SCLureWings, fly, height);
    if (focus == SCRoamBox && isOut(Toy::Box))
        return want(SCLureBox, box);
    if (!fish.empty() && fish[0].bounces > 0)
        return want(SCLureFood, fish[0].at);
    if (isOut(Toy::Laser) && dark <= 0)
        return want(SCLurePrey, dot);
    if (isOut(Toy::Butterfly) && perched <= 0)
        return want(SCLureWings, fly, height);
    if (isOut(Toy::Box))
        return want(SCLureBox, box);
    return {};
}
bool Toys::needsFrame() const {
    return picked >= 0 || std::any_of(fish.begin(), fish.end(), [](const Fish &f) { return !f.resting(); }) || eaten > 0 || isOut(Toy::Laser) ||
           isOut(Toy::Butterfly) || boxAge < .6 || rock > .01;
}
void Toys::boxPart(Ui &ui, const Floor &room, bool front) const {
    const double t = std::min(1., boxAge / .32), pop = ui.reduced ? 1 : 1 + .16 * std::sin(pi * t) * (1 - t) - .45 * std::pow(1 - t, 3);
    ui.place(ToyArt::get(ui)[front ? ToyArt::BoxFront : ToyArt::BoxBack], room.page(box), unit * pop, 1,
             -.035 * rock * std::sin(clock * 24));
}
void Toys::below(Ui &ui, const Floor &room) const {
    const auto &arts = ToyArt::get(ui);
    using enum ToyArt::Piece;
    // Fish. The one he is at gets less with every round.
    for (size_t i = 0; i < fish.size(); i++) {
        const auto &one = fish[i];
        const int part = i == 0 ? std::min(2, int(eaten / meal * 3)) : 0;
        const double nibble = i == 0 && eaten > 0 ? .6 * std::sin(eaten * 14) : 0;
        ui.place(arts[Shade], room.page(one.at), unit * (.36 + one.high / 900), 1, 0, .9 / (1 + one.high / 60));
        ui.place(arts[size_t(ToyArt::treat(family) + part)],
                 room.page({one.at.x + nibble, one.at.y + 5 * unit + one.high * .927}), unit,
                 one.turned ? -1 : 1, one.resting() ? 0 : -one.high / 160);
    }
    // The dot of light lies flat on the floor, on top of the box if it runs over it.
    if (isOut(Toy::Laser) && dark <= 0)
        ui.place(arts[Dot], room.page({dot.x + .7 * std::sin(clock * 13), dot.y + .5 * std::cos(clock * 11)}),
                 unit * (1 + .10 * std::sin(clock * 31) + .05 * std::sin(clock * 53)));
    if (isOut(Toy::Butterfly) && perched <= 0)
        ui.place(arts[Shade], room.page(fly), unit * .26, 1, 0, .55 / (1 + height / 130));
    // The box is behind him, in front of him, or round him.
    if (isOut(Toy::Box)) {
        const bool behind = his.y > box.y + 2;
        if (wasInside || !behind)
            boxPart(ui, room, false);
        if (!wasInside && !behind)
            boxPart(ui, room, true);
    }
}
void Toys::above(Ui &ui, const Floor &room) const {
    const auto &arts = ToyArt::get(ui);
    using enum ToyArt::Piece;
    if (isOut(Toy::Box)) {
        const bool behind = his.y > box.y + 2;
        if (!wasInside && behind)
            boxPart(ui, room, false);
        if (wasInside || behind)
            boxPart(ui, room, true);
    }
    // The butterfly beats its wings, and more slowly when it sits.
    if (isOut(Toy::Butterfly)) {
        const double beat = perched > 0 ? .62 + .38 * std::cos(clock * 5) : std::abs(std::cos(clock * 27)) * .86 + .14;
        const Spot p = room.page({fly.x, fly.y + height * .927});
        const double lean = perched > 0 ? 0 : -std::clamp(-flyPace.x / 260, -.5, .5);
        ui.place(arts[Wing], p, unit, -beat, lean);
        ui.place(arts[Wing], p, unit, beat, lean);
        ui.place(arts[Body], p, unit, 1, lean);
    }
}
void ToyArt::button(Ui &ui, Item t, Spot at, double scale, SCSpecies family) const {
    const auto icon = [&](Piece a, double fraction, double dx = 0, double dy = 0) {
        ui.place(arts[a], at + Spot{dx * scale, dy * scale}, scale * fraction);
    };
    switch (t) {
    case SCRoamBall:
        icon(ball(family), .93);
        break;
    case SCRoamFood:
        icon(treat(family), treat(family) == Biscuit0 ? .79 : .9);
        break;
    case SCRoamBubbles:
        icon(Bubble, .65, -6, 4);
        icon(Bubble, .43, 9, -10);
        icon(Bubble, .24, 13, 9);
        break;
    case SCRoamMouse:
        icon(Mouse, .68);
        break;
    case SCRoamFeather:
        icon(Feather, .67);
        break;
    case SCRoamLaser:
        icon(Dot, 1.32);
        break;
    case SCRoamButterfly:
        ui.place(arts[Wing], at, scale, -.93);
        ui.place(arts[Wing], at, scale, .93);
        icon(Body, 1);
        break;
    case SCRoamBox:
        icon(BoxBack, .355, 0, 5);
        icon(BoxFront, .355, 0, 5);
        break;
    default:
        break;
    }
}
} // namespace win
