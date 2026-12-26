// Where a pet gets a name, another look, something to wear and a personality, and where new cats are
// made. One draft for one pet: neither the one on the desktop nor what is kept about him changes
// before Done. The counterpart of PetStudio.swift, WardrobeShelf.swift, StudioPreview.swift and
// PetColors.swift. And at the end where the dot gets its colours, as in DotEditor.swift.
#include "Pages.hpp"

namespace win {
namespace {
struct Swatch {
    const wchar_t *name;
    uint32_t dye;
};
enum Family { Coat, Eyes, Beans, Paper, Fabric, Mark, Cloth };
constexpr Swatch swatches[][7] = {
    {{L"Midnight", 0x282239}, {L"Slate", 0x707a96}, {L"Cocoa", 0x8c533e}, {L"Ginger", 0xde7131}, {L"Honey", 0xf1b051}, {L"Cream", 0xffe7c5}, {L"Snow", 0xfaf8ff}},
    {{L"Gold", 0xffb741}, {L"Chestnut", 0x985938}, {L"Green", 0x8ed359}, {L"Sea glass", 0x52c6ab}, {L"Sky", 0x62c9ff}, {L"Iris", 0x9992ff}, {L"Rose", 0xfd90af}},
    {{L"Pink", 0xfa95ae}, {L"Coral", 0xf3736b}, {L"Peach", 0xffbd9a}, {L"Mulberry", 0xa35873}, {L"Lavender", 0xc6a6fb}, {L"Mocha", 0x985e53}, {L"Ink", 0x362b45}},
    {{L"Sunshine", 0xffd357}, {L"Melon", 0xffa477}, {L"Blossom", 0xffbbd1}, {L"Lilac", 0xc0afff}, {L"Bluebell", 0x91caff}, {L"Mint", 0x82dfb9}, {L"Milk", 0xf2e9d9}},
    {{L"Red", 0xe84850}, {L"Honey", 0xf99829}, {L"Emerald", 0x009269}, {L"Lake", 0x2a94de}, {L"Navy", 0x334584}, {L"Grape", 0x8861cc}, {L"Candy", 0xec639b}},
    {{L"Snow", 0xffffff}, {L"Ink", 0x1a141f}, {L"Gold", 0xffba40}, {L"Rose", 0xff557f}, {L"Mint", 0x32d797}, {L"Sky", 0x459fff}, {L"Iris", 0x9c72fa}},
    {{L"Red", 0xe84850}, {L"Honey", 0xf99829}, {L"Emerald", 0x009269}, {L"Lake", 0x2a94de}, {L"Navy", 0x334584}, {L"Grape", 0x8861cc}, {L"Candy", 0xec639b}},
};
constexpr double facing = -.42; // how he stands at first

/// Where he stands in a round picture, so that a whole turn of what he does fits into it. A wagging
/// tail must neither be cut off nor move the camera.
struct Framing {
    uint64_t body = 0;
    int clip = -1;
    bool tall = false;
    double yaw = 0, scale = 1;
    Spot middle;
    static double first(int clip) { return clip == SCDuck ? .405 : clip == SCBoth ? .191 : .085; }
    void look(const Cat &c, int what, double to) {
        if (body == c.body && clip == what && yaw == to && tall == c.finish.tall())
            return;
        body = c.body, clip = what, yaw = to, tall = c.finish.tall();
        const int samples = what == SCBoth || what == SCDuck ? 1 : 24;
        const double cy = std::cos(to), sy = std::sin(to);
        double left = 0, right = 0, up = 0, down = 0;
        for (int i = 0; i < samples; i++) {
            SCPortrait p{};
            sc_model_portrait(c.model, what, samples == 1 ? first(what) : double(i) / samples, to, 1, &p);
            for (int j = 0; j < p.poolCount; j++) {
                const double x = p.pools[j][0], y = p.pools[j][1], z = p.pools[j][2], radius = p.pools[j][3] + (j >= 7 ? .20 : .12);
                const double across = x * cy - y * sy, high = z * std::cos(p.elevation) + (x * sy + y * cy) * std::sin(p.elevation);
                left = std::max(left, (radius - across) * p.span);
                right = std::max(right, (across + radius) * p.span);
                up = std::max(up, (high + radius + (j == 2 ? (tall ? .495 : .36) : 0)) * p.span);
                down = std::max(down, (radius - high) * p.span);
            }
        }
        const double most = samples == 1 ? 1.10 : .83;
        scale = std::min({most, .92 / std::max(.001, left + right), .92 / std::max(.001, up + down)});
        middle = {.5 + (left - right) * scale * .5, .5 + (up - down) * scale * .5};
    }
};
Tone toneOf(uint32_t dye) {
    const auto c = Finish::rgb(dye);
    return {c[0], c[1], c[2]};
}
uint32_t dyeOf(Tone t) {
    const auto f = [](double v) { return uint32_t(std::lround(std::clamp(v, 0., 1.) * 255)); };
    return f(t.r) << 16 | f(t.g) << 8 | f(t.b);
}
} // namespace

struct Pages::Draft {
    wstring who;        // whom one was looking at when it began
    bool fresh = false; // it is going to be another cat
    wstring base;       // whose body he has
    Profile profile;
    CatRef dressed;
    Sheet sheet = Sheet::Colours;
    Rack rack = Rack::Neck;
    std::optional<Finish> before; // what he wore before a whole set was put on him
    double yaw = facing, yawFrom = 0, xFrom = 0, phase = Framing::first(SCIdle), last = 0;
    bool turning = false, paused = false, paws = false, leaving = false;
    int clip = SCIdle;
    Framing framing;
    /// What there is to wear, on himself. One for each rack.
    struct Samples {
        vector<std::shared_ptr<Studio::Canvas>> pictures;
        Finish on;
        uint64_t body = 0;
        int side = 0;
        bool seen = false; // the one he wears has been scrolled to
        /// Starts anew if they show another pet, or him with something else about him.
        void of(const Cat &c, const Finish &f, int s, size_t many) {
            if (pictures.size() == many && on == f && body == c.body && side == s)
                return;
            pictures.assign(many, nullptr);
            on = f, body = c.body, side = s;
        }
    } samples[6];
};
namespace {
/// How he stands while one looks for something of this kind.
double facingFor(Pages::Rack r) {
    switch (r) {
    case Pages::Rack::Christmas: return -.56;
    case Pages::Rack::Clothes: return -.82;
    case Pages::Rack::Glasses: return -.10;
    case Pages::Rack::Back: return -2.10;
    default: return -.38;
    }
}
template <size_t n> vector<wstring> namesOf(const wchar_t *const (&all)[n]) { return {all, all + n}; }
/// One of each kind can be worn at a time: which it is, its colour, what there is, and what it is called.
template <class F> void slot(Pages::Rack r, Finish &f, const F &use) {
    switch (r) {
    case Pages::Rack::Hats: return use(f.hat, f.hatDye, racks::hats, L"Hat", L"hats");
    case Pages::Rack::Clothes: return use(f.clothes, f.clothDye, racks::clothes, L"Clothes", L"outfits");
    case Pages::Rack::Glasses: return use(f.glasses, f.glassDye, racks::glasses, L"Frame", L"frames");
    case Pages::Rack::Back: return use(f.back, f.backDye, racks::backs, L"Back", L"back accessories");
    case Pages::Rack::Christmas:
    case Pages::Rack::Neck: return;
    }
}
/// In December they come first.
Pages::Rack firstRack() {
    SYSTEMTIME t{};
    GetLocalTime(&t);
    return t.wMonth == 12 ? Pages::Rack::Christmas : Pages::Rack::Neck;
}
} // namespace
Pages::Pages(Studio &s, Prefs &p, House h) : ui(s), studio(s), prefs(p), house(std::move(h)) {}
Pages::~Pages() = default;
void Pages::putAside() {
    draft.reset();
    mixing.row = -1;
}

void Pages::customize(bool fresh) {
    const auto *file = prefs.file();
    if (fresh && file && file->dog)
        file = CatFile::named(L"Shadow");
    const auto who = file ? file->open() : nullptr;
    if (!who)
        return;
    if (page != Page::Cats)
        turn(Page::Cats);
    tidy();
    draft = std::make_unique<Draft>();
    Draft &d = *draft;
    d.who = prefs.cat, d.fresh = fresh, d.base = file->name, d.rack = firstRack();
    if (fresh)
        d.profile.nickname = prefs.newName(), d.sheet = Sheet::Features;
    else
        d.profile = prefs.profile();
    d.dressed = dressed(who, d.profile.finish);
    d.paused = ui.reduced;
    Studio::foresee();
    ui.again();
}
void Pages::sketch(Sheet s, const Profile &p, Rack rack, bool fresh) {
    if (!draft)
        customize(fresh);
    if (draft)
        draft->sheet = s, draft->rack = rack, draft->profile = p;
}
bool Pages::isFor(const wstring &pet) const { return draft && draft->who == pet; }
std::array<float, 3> Pages::groundOf(const Cat &c) const {
    const Finish::Dye chosen = draft ? draft->profile.page : prefs.profile().page;
    return chosen ? Finish::rgb(*chosen) : draft ? draft->dressed->eye : c.eye;
}

void Pages::done() {
    Draft &d = *draft;
    const wstring as = d.fresh ? Prefs::newId() : d.who;
    const Profile was = prefs.profile(as);
    Profile p = d.profile.clean(as);
    const auto *file = CatFile::named(d.base);
    CatRef he = d.dressed->name == d.base || !file ? d.dressed : file->open();
    he = dressed(he ? he : d.dressed, p.finish);
    if (d.fresh || was.isMade()) {
        uint64_t last = 0;
        for (const auto &id : prefs.made())
            last = std::max(last, prefs.profile(id).made);
        p.base = he->name;
        p.made = was.isMade() ? was.made : std::max(uint64_t(std::time(nullptr)), last + 1); // they stand in this order
        if (p.nickname.empty())
            p.nickname = d.fresh ? prefs.newName() : prefs.called(d.who);
    }
    if (p.finish.plain())
        p.face.clear();
    else if (!(p.finish == was.finish) || p.base != was.base || p.face.empty()) {
        ui.lift();
        p.face = studio.face(*he, file ? file->brow : .64);
        ui.lower();
    }
    prefs.keep(as, p);
    if (d.fresh)
        prefs.choose(as);
    known = false;
    portraits.erase(as);
    draft.reset();
    ui.forget();
    changed();
}

void Pages::tailor() {
    Draft &d = *draft;
    const Look outer = ui.look;
    if (d.dressed->name != d.base) {
        // Until the other one is there he stays as he is.
        const auto *file = CatFile::named(d.base);
        if (const auto next = file ? file->fetch() : nullptr)
            d.dressed = next, d.yaw = -.47;
        else if (file && file->opens())
            ui.again(.01);
        else
            d.base = d.dressed->name;
    }
    d.dressed = dressed(d.dressed, d.profile.finish);
    const bool made_ = !d.fresh && prefs.profile(d.who).isMade();
    const double w = std::min(all.w - 48, 1060.), h = std::min(all.h - 88, 558.), form = std::min(498., std::max(392., w * .52));
    const double left = (all.w - w) / 2, top_ = 60 + (all.h - 60 - 22 - h) / 2;
    ui.enabled = mixing.row < 0 && !d.leaving;
    // Its own row at the top. The three buttons of the window are to the right of it.
    const double y = 11;
    ui.words(d.fresh ? L"Create a cat" : L"Customize", {24, y, 200, 38}, {19, 800}, ui.look.ink());
    double x = all.w - 3 * buttonWide - 14;
    top.clear();
    bool save = false, leave_ = false;
    const auto button = [&](const char *name, const Press &s, const wchar_t *text, const wchar_t *help_) {
        const double wide = ui.widthOf(s, text);
        x -= wide;
        const Box b{x, y, wide, 38};
        top.push_back(b);
        x -= 8;
        return ui.press(id(name), b, s, text, Icon::None, help_);
    };
    save |= button("done tailoring", Press::strong(38), d.fresh ? L"Create" : L"Done", L"");
    leave_ |= button("cancel", Press::pale(38), L"Cancel", L"");
    Press bare = Press::bare(38, 15, false);
    bare.side = 14, bare.corner = 19;
    if (button("start over", bare, L"Reset", L"Restore the original name, appearance and shared motion")) {
        d.profile = {};
        d.before.reset();
        if (d.fresh || made_)
            d.profile.nickname = d.fresh ? prefs.newName() : prefs.called(d.who);
        d.yaw = facing;
        d.paws = false;
        ui.again();
    }
    if (made_) {
        const Box b{x - 36, y + 1, 36, 36};
        top.push_back(b);
        Press disc = Press::disc(36);
        disc.size = 15;
        if (ui.press(id("remove"), b, disc, L"", Icon::Bin, L"Remove this custom cat"))
            d.leaving = true;
    }
    // The words are what one writes in first, so they come before the buttons for the keyboard.
    const Box card{left + w - form, top_, form, h};
    const double in = h < 435 ? 19 : 24;
    ui.fill(card, ui.look.card(), 28);
    ui.look = ui.look.onCard();
    const Box inner{card.x + 22, card.y + in, card.w - 44, card.h - 2 * in};
    const Type label{15, 700};
    const double says = ui.wide(L"Name", label) + 12;
    ui.words(L"Name", {inner.x, inner.y, says, 38}, label, ui.look.ink());
    save |= ui.field(id("nickname"), {inner.x + says, inner.y, inner.w - says, 38}, d.profile.nickname, d.base, {16, 700}, Profile::longest).done;
    const Sheet was = d.sheet;
    d.sheet = Sheet(ui.segments(id("sheets"), {inner.x, inner.y + 53, inner.w, 40}, {L"Features", L"Colors", L"Outfit", L"Personality"}, int(d.sheet)));
    if (d.sheet != was) {
        d.paws = false;
        d.yaw = d.sheet == Sheet::Personality ? -1.16 : d.sheet == Sheet::Outfit ? facingFor(d.rack) : -.38;
    }
    const Box rest{inner.x, inner.y + 108, inner.w, inner.h - 108};
    switch (was) {
    case Sheet::Features: features(rest); break;
    case Sheet::Colours: colours(rest); break;
    case Sheet::Outfit: outfit(rest); break;
    case Sheet::Personality: personality(rest); break;
    }
    ui.look = outer;
    preview({left, top_, w - form - 22, h});
    if (const int row = mixing.row; row >= 0) {
        if (blend()) {
            const uint32_t dye = dyeOf(mixing.tone);
            Finish &f = d.profile.finish;
            switch (row) {
            case 0: f.coat = dye; break;
            case 1: f.eyes = dye; break;
            case 2: f.otherEye = dye; break;
            case 3: f.beans = dye; break;
            case 4: d.profile.page = dye; break;
            case 6: slot(d.rack, f, [&](auto &, Finish::Dye &its, const auto &, const wchar_t *, const wchar_t *) { its = dye; }); break;
            case 8: f.markDye = dye; break;
            default: f.fabric = dye;
            }
        }
    } else if (d.leaving)
        return farewell();
    else if (ui.take(VK_ESCAPE))
        leave_ = true;
    else if (ui.take(VK_RETURN))
        save = true;
    if (save)
        done();
    else if (leave_) {
        draft.reset();
        ui.forget();
        ui.again();
    }
}
/// He is only gone once somebody has said so twice.
void Pages::farewell() {
    Draft &d = *draft;
    const Look outer = ui.look;
    ui.enabled = true;
    bool open = true;
    const wstring name = prefs.called(d.who), says = L"The original cat and your other designs will stay in Pets.";
    const Type small_{15, 500};
    const double wide = 420, high = ui.high(says, small_, wide - 40);
    const Box in = ui.card(L"Remove " + name + L" from Pets?", all, wide, 64 + high + 20 + 40 + 18, open, false);
    ui.paragraph(says, {in.x, in.y, in.w, high}, small_, ui.look.ink(.84));
    const Press pale = Press::pale(40), strong = Press::strong(40);
    const double w = ui.widthOf(strong, L"Remove cat"), c = ui.widthOf(pale, L"Cancel"), y = in.bottom() - 40;
    if (ui.press(id("stay"), {in.right() - w - 8 - c, y, c, 40}, pale, L"Cancel"))
        open = false;
    const Box go{in.right() - w, y, w, 40};
    const bool gone = ui.press(id("go"), go, strong, [&](const Box &, Colour) {
        const double lit = ui.lit(id("go", 1), ui.over(go));
        ui.fill(go, {float(mix(.77, .85, lit)), float(mix(.17, .24, lit)), float(mix(.11, .18, lit)), 1}, 20);
        ui.words(L"Remove cat", go, {strong.size, strong.weight}, {1, 1, 1, 1}, Side::Middle);
    });
    ui.look = outer;
    ui.level = 0;
    d.leaving = open;
    if (!gone)
        return;
    portraits.erase(d.who);
    prefs.remove(d.who);
    known = false;
    draft.reset();
    ui.forget();
    changed();
}
/// Him on a turntable. The plate turns when it is pulled to the side.
void Pages::preview(const Box &b) {
    Draft &d = *draft;
    const wstring typed = d.profile.clean({}).nickname, name = typed.empty() ? d.base : typed;
    const double side = std::min(b.w, b.h - 114), high = 37 + 10 + side + 10 + 40, y = b.y + (b.h - high) / 2;
    ui.words(name, {b.x, y, b.w, 37}, ui.fitted(name, {31, 800, -.85}, b.w, .55), ui.look.dark ? ui.look.strong() : ui.look.ink(), Side::Middle);
    const Box plate{b.x + (b.w - side) / 2, y + 47, side, side};
    const Spot m = plate.middle();
    ui.disc(m, side / 2, ui.look.moon());
    const int clip = d.sheet == Sheet::Outfit        ? d.rack == Rack::Christmas || d.rack == Rack::Clothes || d.rack == Rack::Back ? SCIdle : SCSit
                     : d.sheet == Sheet::Personality ? SCWalk
                     : d.paws                        ? (d.dressed->dog ? SCBoth : SCDuck)
                                                     : SCIdle;
    if (clip != d.clip)
        d.clip = clip, d.phase = Framing::first(clip);
    // By the hand, and by the keyboard once it is on it.
    const Id one = id("turntable");
    const bool there = ui.over(plate) && std::hypot(ui.in.at.x - m.x, ui.in.at.y - m.y) < side / 2;
    if (there && (ui.in.pressed & SCPrimary) && !ui.caught())
        d.turning = true, d.yawFrom = d.yaw, d.xFrom = ui.in.at.x;
    if (d.turning) {
        d.yaw = d.yawFrom + 2 * pi * (ui.in.at.x - d.xFrom) / side;
        d.turning = (ui.in.held & SCPrimary) != 0;
        ui.again();
    }
    if (!d.turning)
        ui.help(one, plate, L"Drag to turn " + name);
    const bool plays = !d.paused && !d.paws;
    const double dt = std::clamp(now - d.last, 0., .08);
    d.last = now;
    if (plays) {
        d.phase = std::fmod(d.phase + dt * d.profile.motion.value_or(prefs.shared).speed / sc_clip(clip).seconds, 1.);
        ui.again(clip == SCWalk ? 0 : 1 / 30.);
    }
    d.framing.look(*d.dressed, clip, d.yaw);
    SCPortrait p{};
    sc_model_portrait(d.dressed->model, clip, d.phase, d.yaw, d.framing.scale * side * k, &p);
    const RECT within{LONG(plate.x * k), LONG(plate.y * k), LONG(plate.right() * k), LONG(plate.bottom() * k)};
    ui.lift();
    studio.draw(*d.dressed, p, *ui.page, (plate.x + d.framing.middle.x * side) * k, (plate.y + d.framing.middle.y * side) * k, !d.dressed->paleLine, true, &within);
    ui.lower();
    const Press disc = [] { Press s = Press::disc(40); s.size = 15; return s; }();
    const double row = plate.bottom() + 10, x = m.x - 20;
    if (ui.press(id("turn left"), {x - 52, row, 40, 40}, disc, L"", Icon::Undo, L"Turn left"))
        d.yaw -= pi / 6;
    if (ui.press(id("still"), {x, row, 40, 40}, disc, L"", plays ? Icon::Pause : Icon::Play, plays ? L"Pause preview" : L"Play preview"))
        d.paws ? d.paws = false : d.paused = !d.paused;
    if (ui.press(id("turn right"), {x + 52, row, 40, 40}, disc, L"", Icon::Redo, L"Turn right"))
        d.yaw += pi / 6;
}

bool Pages::blend() {
    ui.enabled = true;
    bool open = true;
    const Tone before = mixing.tone;
    const bool other = ui.palette(id("palette", mixing.row), mixing.well, mixing.tone, open) && !(before == mixing.tone);
    if (!open)
        mixing.row = -1;
    ui.enabled = true;
    return other;
}
/// One thing that can be dyed: the way it came, seven colours that go well with it, and any other.
bool Pages::dyes(int row, const Box &b, const wchar_t *name, int family, Finish::Dye &dye, uint32_t original) {
    const auto &those = swatches[family];
    const bool own = family != Fabric; // there is nothing it had before
    constexpr double side = 26, gap = 4, well = 32;
    vector<Box> boxes;
    vector<wstring> help_;
    const int n = 7 + own;
    const double from = b.right() - well - 6 - (n * (side + gap) - gap), y = b.middle().y;
    int chosen = own && !dye ? 0 : -1;
    for (int i = 0; i < n; i++) {
        boxes.push_back({from + i * (side + gap), y - side / 2, side, side});
        const auto *s = own && i == 0 ? nullptr : &those[i - own];
        help_.push_back(wstring(name) + L" · " + (s ? s->name : L"Original"));
        if (s && dye && *dye == s->dye)
            chosen = i;
    }
    const Type t{14, 700};
    ui.words(name, {b.x, b.y, from - b.x - 6, b.h}, ui.fitted(name, t, from - b.x - 6, .85), ui.look.ink());
    const int next = ui.choice(id("dye", row), boxes, chosen, [&](int i, const Box &at, bool on, double lit, bool focused) {
        const Spot m = at.middle();
        const bool original = own && i == 0;
        const Tone c = original ? Tone{} : toneOf(those[i - own].dye);
        ui.disc(m, side / 2 - 2, original ? ui.look.pale() : with(c));
        ui.ring(m, side / 2 - 2, ui.look.ink(.16), 1);
        if (original)
            ui.icon(Icon::Undo, m, 14, ui.look.ink());
        else if (on)
            ui.icon(Icon::Check, m, 14, with(Look::light(c) > .35 ? Look::soot : white));
        if (on)
            ui.ring(m, side / 2, ui.look.ink(), 2);
        else if (lit > 0)
            ui.ring(m, side / 2, ui.look.ink(.5 * lit), 1);
        if (focused)
            ui.focusRing(at, side / 2, .5);
    }, help_);
    bool picked = next != chosen;
    if (picked)
        dye = own && next == 0 ? Finish::Dye{} : Finish::Dye(those[next - own].dye);
    // Any other colour. It shows the one there is, if that is none of these.
    const Box w{b.right() - well, y - 13, well, 26};
    const Id one = id("well", row);
    const bool fired = ui.hit(one, w);
    const double glow = ui.lit(one, ui.over(w));
    const Tone c = toneOf(dye.value_or(original ? original : those[0].dye));
    ui.fill(w, with(c), 8);
    ui.edge(w, ui.look.ink(mix(.28, .6, glow)), 1.5, 8);
    if (chosen < 0)
        ui.edge(w.in(-3), ui.look.ink(), 2, 11);
    else // three dots, for there are more
        for (int i = -1; i < 2; i++)
            ui.disc({w.middle().x + i * 6, y}, 1.6, with(Look::light(c) > .35 ? Look::soot : white, .85));
    if (ui.focus(one))
        ui.focusRing(w, 8, chosen < 0 ? 3 : .5);
    wstring small = name;
    small[0] = wchar_t(towlower(small[0]));
    ui.help(one, w, L"Any color for the " + small);
    if (fired) {
        mixing = {row, c, w};
        picked = true;
    }
    if (picked)
        ui.again();
    return picked;
}
void Pages::colours(const Box &b) {
    Draft &d = *draft;
    Finish &f = d.profile.finish;
    const int rows = f.otherEye ? 5 : 4;
    const double fixed = 27 + 9 + 3, high = std::min(63., (b.h - fixed) / rows);
    double y = b.y;
    const auto row = [&](int n, const wchar_t *name, int family, Finish::Dye &dye) {
        if (dyes(n, {b.x, y, b.w, high}, name, family, dye)) {
            // So that one sees what it is about.
            d.paws = family == Beans;
            if (family == Beans || family == Eyes)
                d.yaw = 0;
        }
        y += high;
    };
    const auto line = [&] {
        ui.fill({b.x, y, b.w, 1}, ui.look.ink(.10));
        y += 1;
    };
    row(0, L"Coat", Coat, f.coat);
    line();
    const bool split = f.otherEye.has_value();
    row(1, split ? L"Left eye" : L"Eyes", Eyes, f.eyes);
    if (split)
        row(2, L"Right eye", Eyes, f.otherEye);
    bool two = f.otherEye.has_value();
    if (ui.toggle(id("two eyes"), {b.x, y + 13}, L"Different eye colors", {13.5, 600}, two)) {
        d.paws = false;
        d.yaw = 0;
        f.otherEye = two ? Finish::Dye(f.eyes == Finish::Dye(0x62c9ffu) ? 0xffb741u : 0x62c9ffu) : std::nullopt;
    }
    y += 27 + 9;
    line();
    row(3, L"Toe beans", Beans, f.beans);
    line();
    row(4, L"Page", Paper, d.profile.page);
}
/// Another shape for his head and his tail, and for one who is made here, whose body he has.
void Pages::features(const Box &b) {
    Draft &d = *draft;
    Finish &f = d.profile.finish;
    const Type label{14, 700};
    constexpr double says = 47 + 8, high = 37, gap = 7;
    double y = b.y;
    if (d.fresh || prefs.profile(d.who).isMade()) {
        const auto files = CatFile::kind(false);
        const int n = int(files.size());
        const double side = std::min(34., (b.w - says + 3) / std::max(1, n) - 3);
        ui.words(L"Base", {b.x, y, says, 34}, label, ui.look.ink());
        vector<Box> boxes;
        vector<wstring> names;
        int chosen = -1;
        for (int i = 0; i < n; i++) {
            boxes.push_back({b.x + says + i * (side + 3), y + 17 - side / 2, side, side});
            names.push_back(L"Base · " + files[size_t(i)]->name);
            if (files[size_t(i)]->name == d.base)
                chosen = i;
        }
        const int next = ui.choice(id("base"), boxes, chosen, [&](int i, const Box &at, bool on, double lit, bool focused) {
            const auto &file = *files[size_t(i)];
            const Spot m = at.middle();
            ui.disc(m, side / 2, with({file.eye[0], file.eye[1], file.eye[2]}));
            if (const auto &art = portrait(L"/" + file.name, file.face))
                ui.place(art, {m.x, m.y}, (side - 4) / art.w);
            if (on || lit > 0)
                ui.ring(m, side / 2, on ? ui.look.strong() : ui.look.ink(.55 * lit), on ? 2.5 : 1.5);
            if (focused)
                ui.focusRing(at, side / 2, .5);
        }, names);
        if (next != chosen && next >= 0) {
            d.base = files[size_t(next)]->name;
            ui.again();
        }
        y += 34 + gap;
    }
    // He turns so that one sees what it is about.
    const auto feature = [&](const char *name, const wchar_t *what, const vector<wstring> &names, auto &value, double yaw) {
        ui.words(what, {b.x, y, says, high}, label, ui.look.ink());
        const int was = int(value), next = ui.segments(id(name), {b.x + says, y, b.w - says, high}, names, was);
        if (next != was && next >= 0) {
            value = std::remove_reference_t<decltype(value)>(next);
            d.yaw = yaw;
        }
        y += high + gap;
    };
    feature("head", L"Face", {L"Original", L"Round", L"Narrow"}, f.face, -.14);
    feature("ears", L"Ears", {L"Original", L"Short", L"Tall", L"Tilted"}, f.ears, -.16);
    feature("tail", L"Tail", {L"Original", L"Slim", L"Plume", L"Brush"}, f.tail, -1.08);
    feature("marks", L"Marks", {L"Original", L"Socks", L"Blaze", L"Spots"}, f.marks, -.5);
    if (f.marks != Finish::OwnMarks)
        dyes(8, {b.x, y, b.w, 35}, L"Markings", Coat, f.markDye, Finish::cream);
}
void Pages::outfit(const Box &b) {
    Draft &d = *draft;
    const Rack was = d.rack;
    // Six of them are a tight fit, so not all are as wide.
    static const vector<wstring> names_{L"Christmas", L"Neck", L"Hats", L"Clothes", L"Glasses", L"Back"};
    const double tight = 45, broad = 78, other = (b.w - 8 - 5 - broad - 2 * tight) / 3;
    vector<Box> boxes;
    double x = b.x + 4;
    for (int i = 0; i < 6; i++) {
        const double wide = i == int(Rack::Christmas) ? broad : i == int(Rack::Neck) || i == int(Rack::Back) ? tight : other;
        boxes.push_back({x, b.y + 4, wide, 29});
        x += wide + 1;
    }
    ui.fill({b.x, b.y, b.w, 37}, ui.look.pale(), 18.5);
    d.rack = Rack(ui.choice(id("rack"), boxes, int(was), [&](int i, const Box &at, bool on, double lit, bool focused) {
        Colour ground = on ? ui.look.strong() : ui.look.paleLit();
        ground.a *= float(on ? 1 : lit);
        ui.fill(at, ground, at.h / 2);
        ui.words(names_[size_t(i)], at, ui.fitted(names_[size_t(i)], {13, 700}, at.w - 8, .83), on ? ui.look.onStrong() : ui.look.ink(), Side::Middle);
        if (focused)
            ui.focusRing(at, at.h / 2, 1);
    }));
    if (d.rack != was) {
        d.yaw = facingFor(d.rack);
        d.samples[int(d.rack)].seen = false;
        ui.again();
        return;
    }
    const Box rest{b.x, b.y + 47, b.w, b.h - 47};
    was == Rack::Christmas ? christmas(rest) : was == Rack::Neck ? neckwear(rest) : shelf(rest);
}
void Pages::neckwear(const Box &b) {
    Draft &d = *draft;
    Finish &f = d.profile.finish;
    constexpr double gap = 6;
    double y = b.y;
    f.wear = Wear(ui.segments(id("wear"), {b.x, y, b.w, 40}, namesOf(racks::wears), int(f.wear)));
    y += 40 + gap;
    if (f.wear != Wear::none) {
        const double high = std::clamp(b.bottom() - y - gap - 40 - (f.wear == Wear::collar ? 3 * gap + 18 + 40 : 0), 36., 63.);
        Finish::Dye dye = f.fabric;
        dyes(5, {b.x, y, b.w, high}, L"Fabric", Fabric, dye);
        f.fabric = dye.value_or(Finish::red);
        y += high + gap;
        f.pattern = Pattern(ui.segments(id("pattern"), {b.x, y, b.w, 40}, namesOf(racks::patterns), int(f.pattern)));
        y += 40 + gap;
        if (f.wear == Wear::collar) {
            ui.words(L"Tag", {b.x, y, b.w, 18}, {15, 700}, ui.look.ink());
            y += 18 + gap;
            f.charm = Charm(ui.segments(id("tag"), {b.x, y, b.w, 40}, namesOf(racks::charms), int(f.charm)));
        }
        return;
    }
    // What there is, on himself.
    static constexpr Wear wears[] = {Wear::collar, Wear::bandana, Wear::bow};
    static const wchar_t *const names_[] = {L"Collar", L"Bandana", L"Bow"};
    const double each = (b.w - 44) / 3, side = 92, high = side + 5 + 17, top_ = y + std::max(0., (b.bottom() - y - high) / 2);
    const int pixels = int(std::lround(side * k));
    auto &those = d.samples[int(Rack::Neck)];
    those.of(*d.dressed, f, pixels, 3);
    if (!those.pictures[0]) {
        ui.lift();
        for (int i = 0; i < 3; i++) {
            Finish g = f;
            g.wear = wears[i];
            those.pictures[size_t(i)] = sample(*dressed(d.dressed, g), SCSit, -.21, pixels);
        }
        ui.lower();
    }
    for (int i = 0; i < 3; i++) {
        const Box all_{b.x + i * (each + 22), top_, each, high};
        const Spot m{all_.middle().x, top_ + side / 2};
        Press s = Press::bare(high, 13, false);
        s.corner = 20;
        if (ui.press(id("try", i), Box::around(all_.middle(), std::min(each, 112.), high + 14), s, [&](const Box &, Colour c) {
                ui.disc(m, side / 2, ui.look.pale());
                if (const auto &one = those.pictures[size_t(i)])
                    ui.picture(one->page.get(), {std::round((m.x - side / 2) * k) / k, std::round(top_ * k) / k, pixels / k, pixels / k});
                ui.words(names_[i], {all_.x, top_ + side + 5, each, 17}, {13, 700}, c, Side::Middle);
            }))
            f.wear = wears[i];
    }
}
/// Him with something on, for a small picture.
std::shared_ptr<Studio::Canvas> Pages::sample(const Cat &c, int clip, double yaw, int side) {
    Framing framing;
    framing.look(c, clip, yaw);
    SCPortrait p{};
    sc_model_portrait(c.model, clip, Framing::first(clip), yaw, framing.scale * side, &p);
    auto made_ = studio.canvas({side, side});
    if (made_) {
        studio.clear(*made_);
        studio.draw(c, p, *made_, framing.middle.x * side, framing.middle.y * side, !c.paleLine);
    }
    return made_;
}
void Pages::tile(const Box &c, const std::shared_ptr<Studio::Canvas> &art, int pixels, const wchar_t *name, bool on, double lit, bool focused, bool nothing) {
    const double side = pixels / k, x = c.middle().x, words = c.bottom() - 23, top_ = c.y + std::max(2., (words - c.y - side) / 2);
    ui.fill(c, on ? ui.look.full() : mix(ui.look.pale(), ui.look.paleLit(), lit), 15);
    if (on)
        ui.edge(c, ui.look.strong(), 2, 15);
    if (nothing)
        ui.icon(Icon::Never, {x, top_ + side / 2}, 21, ui.look.soft());
    else if (art)
        ui.picture(art->page.get(), {std::round((x - side / 2) * k) / k, std::round(top_ * k) / k, side, side});
    ui.words(name, {c.x, words, c.w, 17}, ui.fitted(name, {13, on ? 800 : 600}, c.w - 10, .84), ui.look.ink(), Side::Middle);
    if (on) {
        const Spot m{c.right() - 6 - 7.5, c.y + 6 + 7.5};
        ui.disc(m, 7.5, ui.look.strong());
        ui.icon(Icon::Check, m, 9, ui.look.onStrong());
    }
    if (focused)
        ui.focusRing(c, 15, 1);
}
/// A whole set with one click. Every piece of it can be changed or taken off again on the other racks.
void Pages::christmas(const Box &b) {
    Draft &d = *draft;
    Finish &f = d.profile.finish;
    constexpr int many = int(std::size(racks::christmas));
    constexpr double gap = 6;
    const double wide = (b.w - 2 * gap) / 3, high = (b.h - 8 - 36 - gap) / 2, side = std::min(high - 25, wide);
    const int pixels = std::max(8, int(std::lround(side * k)));
    auto &s = d.samples[int(Rack::Christmas)];
    s.of(*d.dressed, f.in({}), pixels, many);
    int chosen = -1, made_ = 0;
    vector<Box> boxes;
    for (int i = 0; i < many; i++) {
        const Finish set = f.in(Finish::christmas(ChristmasLook(i)));
        if (set == f)
            chosen = i;
        boxes.push_back({b.x + i % 3 * (wide + gap), b.y + i / 3 * (high + gap), wide, high});
        if (s.pictures[size_t(i)] || d.dressed->name != d.base)
            continue;
        if (++made_ > 3) {
            ui.again();
            continue;
        }
        ui.lift();
        s.pictures[size_t(i)] = sample(*dressed(d.dressed, set), SCIdle, -.54, pixels);
        ui.lower();
    }
    const auto put = [&](const Finish &outfit) {
        if (!d.before)
            d.before = f;
        f = f.in(outfit);
        ui.again();
    };
    const int next = ui.choice(id("christmas"), boxes, chosen, [&](int i, const Box &c, bool on, double lit, bool focused) {
        tile(c, s.pictures[size_t(i)], pixels, racks::christmas[i], on, lit, focused);
    }, {}, 3);
    if (next != chosen && next >= 0)
        put(Finish::christmas(ChristmasLook(next)));
    const Box row{b.x, b.bottom() - 36, b.w, 36};
    const double y = row.middle().y;
    ui.icon(Icon::Flake, {row.x + 9, y}, 16, ui.look.ink());
    ui.words(L"Christmas sets", {row.x + 25, row.y, 150, row.h}, {14, 700}, ui.look.ink());
    Press pale = Press::pale(32);
    pale.side = 12, pale.size = 14;
    const double off = ui.widthOf(pale, L"Take off"), back = ui.widthOf(pale, L"Undo set");
    const bool any = !(f.in({}) == f), was = ui.enabled;
    ui.enabled = was && any, ui.fade = any ? 1 : .4;
    if (ui.press(id("take off"), {row.right() - off, y - 16, off, 32}, pale, L"Take off", Icon::None, L"Remove all clothing and accessories"))
        put({});
    ui.enabled = was, ui.fade = 1;
    if (d.before && ui.press(id("undo set"), {row.right() - off - 7 - back, y - 16, back, 32}, pale, L"Undo set")) {
        f = f.in(*d.before);
        d.before.reset();
        ui.again();
    }
}
/// Everything of one kind, each on a picture of him without the rest, and the colour of what he has
/// chosen. Two rows at a time, and beside them the way to the next.
void Pages::shelf(const Box &b) {
    Draft &d = *draft;
    slot(d.rack, d.profile.finish, [&](auto &worn, Finish::Dye &dye, const auto &pieces, const wchar_t *name, const wchar_t *all_) {
        using Kind = std::remove_reference_t<decltype(worn)>;
        const int many = int(std::size(pieces)), chosen = int(worn);
        constexpr double gap = 6, below = 23, edge = 3, beside = 27; // the words in a tile, what is around all of them, and the arrows
        const Box view{b.x - edge, b.y, b.w - beside - gap + edge, b.h - 8 - 36};
        const double wide = (view.w - 2 * edge - 2 * gap) / 3, high = std::max(68., (view.h - 12) / 2), side = std::min(high - below - 6, wide - 12);
        const double length = double((many + 2) / 3) * (high + gap) - gap + 2 * edge;
        // Him without anything that could hide a small thing.
        Finish bare = d.profile.finish;
        bare.wear = Wear::none, bare.hat = Hat::none, bare.clothes = Clothes::none, bare.glasses = Eyewear::none, bare.back = Back::none;
        bare.hatDye = bare.clothDye = bare.glassDye = bare.backDye = {};
        const int pixels = std::max(8, int(std::lround(side * k)));
        auto &s = d.samples[int(d.rack)];
        s.of(*d.dressed, bare, pixels, size_t(many));
        const Id list = id("shelf", int(d.rack));
        const int sheets = (many + 5) / 6;
        const double each = 2 * (high + gap);
        const auto open = [&](int sheet) { ui.reveal(list, sheet * each, sheet * each + view.h, view.h, true); };
        if (!std::exchange(s.seen, true))
            open(chosen / 6);
        const double down = ui.scroll(list, view, length);
        const int sheet = std::clamp(int(std::lround(down / each)), 0, sheets - 1);
        // A few with every picture, those one can see first.
        if (d.dressed->name == d.base) {
            const auto *file = CatFile::named(d.base);
            const int first = int((down + high / 2) / (high + gap)) * 3;
            vector<int> missing;
            for (int i = 1; i < many; i++)
                if (!s.pictures[size_t(i)])
                    missing.push_back(i);
            std::stable_sort(missing.begin(), missing.end(), [&](int x, int y) { return std::abs(x - first - 2) < std::abs(y - first - 2); });
            if (missing.size() > 3)
                missing.resize(3), ui.again();
            if (!missing.empty())
                ui.lift();
            for (const int i : missing) {
                Finish g = bare;
                slot(d.rack, g, [&](auto &its, Finish::Dye &, const auto &, const wchar_t *, const wchar_t *) { its = std::remove_reference_t<decltype(its)>(i); });
                const auto one = dressed(d.dressed, g);
                s.pictures[size_t(i)] = d.rack == Rack::Clothes ? sample(*one, SCIdle, facingFor(d.rack), pixels)
                                        : d.rack == Rack::Back  ? studio.load(*one, facingFor(d.rack), pixels)
                                                                : studio.bust(*one, file ? file->brow : .64, pixels);
            }
            if (!missing.empty())
                ui.lower();
        }
        vector<Box> boxes;
        for (int i = 0; i < many; i++)
            boxes.push_back({b.x + i % 3 * (wide + gap), view.y + edge + i / 3 * (high + gap) - down, wide, high});
        ui.clip(view);
        const int next = ui.choice(id("piece", int(d.rack)), boxes, chosen, [&](int i, const Box &c, bool on, double lit, bool focused) {
            if (c.bottom() < view.y || c.y > view.bottom())
                return;
            tile(c, s.pictures[size_t(i)], pixels, pieces[i].name, on, lit, focused, i == 0);
        }, {}, 3);
        ui.unclip();
        if (next != chosen && next >= 0) {
            worn = Kind(next);
            const double top_ = next / 3 * (high + gap);
            if (next / 6 != sheet) // by the keyboard
                ui.reveal(list, top_, top_ + high + 2 * edge, view.h);
            ui.again();
        }
        // For a hand without a wheel, and to see how much there is.
        if (sheets > 1) {
            const double x = b.right() - beside / 2, tall = 2 * beside + 2 * gap + sheets * 17;
            double y = view.y + std::max(0., (view.h - tall) / 2);
            Press disc = Press::disc(beside);
            disc.size = 12;
            const auto turn_ = [&](const char *name, Icon icon, const wchar_t *what, int to) {
                const bool can = to >= 0 && to < sheets, was = ui.enabled;
                const double solid = ui.fade;
                ui.enabled = was && can, ui.fade = can ? solid : solid * .4;
                if (ui.press(id(name, int(d.rack)), Box::around({x, y + beside / 2}, beside, beside), disc, L"", icon, what))
                    open(to), ui.again();
                ui.enabled = was, ui.fade = solid;
            };
            turn_("sheet before", Icon::Up, L"Previous page", sheet - 1);
            y += beside + gap;
            for (int i = 0; i < sheets; i++, y += 17) {
                const Box dot{x - 12, y, 24, 17};
                const bool there = ui.over(dot);
                ui.disc(dot.middle(), 3.5 + .8 * ui.lit(id("sheet", i), there && i != sheet), i == sheet ? ui.look.strong() : [&] { Colour c = ui.look.soft(); c.a *= .37f; return c; }());
                if (there && (ui.in.pressed & SCPrimary) && !ui.caught())
                    open(i), ui.again();
            }
            y += gap;
            turn_("sheet after", Icon::Down, L"Next page", sheet + 1);
        }
        const Box row{b.x, b.bottom() - 36, b.w, 36};
        if (chosen > 0) {
            dyes(6, row, name, Cloth, dye, pieces[chosen].dye);
            return;
        }
        const Colour soft = ui.look.soft();
        const wstring how = std::to_wstring(many - 1) + L" " + all_, more = L"Scroll to browse";
        const double y = row.middle().y;
        ui.icon(Icon::Grid, {row.x + 13, y}, 14, soft);
        ui.words(how, {row.x + 28, row.y, 200, row.h}, {14, 700}, soft);
        ui.icon(Icon::Down, {row.right() - 13, y}, 11, soft);
        ui.words(more, {row.right() - 26 - 160, row.y, 160, row.h}, {13, 500}, soft, Side::Right);
    });
}
void Pages::personality(const Box &b) {
    Draft &d = *draft;
    static const Motion moods[] = {mellow, curious, playful};
    int chosen = d.profile.motion ? -1 : 0;
    for (int i = 0; i < 3; i++)
        if (d.profile.motion == moods[i])
            chosen = i + 1;
    const int next = ui.segments(id("moods"), {b.x, b.y, b.w, 40}, {L"Shared", L"Mellow", L"Curious", L"Playful"}, chosen);
    if (next != chosen)
        d.profile.motion = next <= 0 ? std::nullopt : std::optional<Motion>(moods[next - 1]);
    const wstring typed = d.profile.clean({}).nickname, name = typed.empty() ? d.base : typed;
    const wstring says = !d.profile.motion ? L"Uses the motion in Settings." : (chosen < 0 ? L"Custom motion for " : L"Motion for ") + name + L".";
    ui.words(says, {b.x, b.y + 45, b.w, 17}, ui.fitted(says, {13, 600}, b.w, .75), ui.look.soft());
    Motion m = d.profile.motion.value_or(prefs.shared.safe());
    const Type t{14, 700};
    const double each = std::min(57., (b.h - 45 - 17 - 5) / 4);
    double y = b.y + 45 + 17 + 5;
    bool any = false;
    const auto tune = [&](const char *name_, const wchar_t *what, const wstring &said_, double &v, double from, double to, double step, const wchar_t *help_ = L"") {
        const double words = std::min(18., each * .42);
        ui.words(what, {b.x, y, b.w, words}, t, ui.look.ink());
        ui.words(said_, {b.x, y, b.w, words}, t, ui.look.ink(), Side::Right);
        const Box groove{b.x, y + words, b.w, std::min(28., each - words)};
        any |= ui.slide(id(name_), groove, v, from, to, step).changed;
        ui.help(id(name_), groove, help_);
        y += each;
    };
    tune("own speed", L"Animation speed", number(m.speed) + L"×", m.speed, .5, 2, .05);
    tune("own sense", L"Mouse sensitivity", std::to_wstring(int(std::lround(m.sensitivity * 100))) + L"%", m.sensitivity, .45, 2.25, .05);
    tune("own sit", L"Sit after", std::to_wstring(int(m.sit)) + L" sec", m.sit, 1, 60, 1);
    tune("own sleep", L"Sleep after", wait(m.sleep), m.sleep, Motion::soonest(m.sit), Motion::latest, 5, L"Total quiet time, including the time spent standing");
    if (any)
        d.profile.motion = m.safe();
}

// ---- The dot ------------------------------------------------------------------------------------------
/// The way Pointer::picture() draws it.
void Pages::dotSample(Spot m, double scale) {
    const DotStyle &s = prefs.dot;
    const auto ink = [](const DotStyle::Dye &d, uint32_t original, double alpha = 1) { return with(toneOf(d.value_or(original)), alpha); };
    const double line = s.line() * scale;
    ui.disc(m, s.radius() * scale, ink(s.outer, DotStyle::cream, s.rim()));
    ui.disc(m, s.innerRadius() * scale, ink(s.inner, DotStyle::gold));
    ui.ring(m, s.innerRadius() * scale, ink(s.outline, DotStyle::ink), line); // on the inside of that
}
void Pages::dotButton(double right, double y, double high) {
    static const wstring text = L"Cursor dot";
    Press s = Press::pale(high);
    s.side = 12, s.size = 15;
    const Type t{15, 700};
    const double w = 12 + 24 + 7 + ui.wide(text, t) + 12;
    const Box b{right - w, y, w, high};
    if (ui.press(id("dot"), b, s, [&](const Box &q, Colour c) {
            dotSample({q.x + 24, q.middle().y}, 1.45);
            ui.words(text, {q.x + 43, q.y, w, q.h}, t, c);
        }))
        editing = true;
    ui.help(id("dot"), b, L"Customize the inner circle, outline and outer ring");
}
/// In place of the settings. The real pointer changes along with it, as it is the dot over the app.
void Pages::editDot() {
    const bool window = where == Where::Window;
    DotStyle &s = prefs.dot;
    const DotStyle before = s;
    const double w = std::min(all.w - 36, window ? 482. : 344.), left = (all.w - w) / 2, gap = window ? 12 : 10;
    const double shown = window ? 91 : 99, rows = window ? 118 : 125, says = window ? 17 : 34;
    const double from = head + 6, to = all.h - (window ? 12 : foot + 6), high = 36 + shown + rows + (38 + 7 + 38) + says + 4 * gap;
    double y = from + std::max(0., (to - from - high) / 2);
    ui.enabled = mixing.row < 0;
    ui.words(L"Cursor dot", {left, y, w / 2, 36}, {21, 800}, ui.look.ink());
    const Press strong = Press::strong(36);
    Press bare = Press::bare(36, 15, false);
    bare.side = 12;
    const double done_ = ui.widthOf(strong, L"Done"), reset = ui.widthOf(bare, L"Reset");
    if (ui.press(id("dot reset"), {left + w - done_ - 8 - reset, y, reset, 36}, bare, L"Reset", Icon::None, L"Restore the original gold dot"))
        s = {};
    bool leave_ = ui.press(id("dot done"), {left + w - done_, y, done_, 36}, strong, L"Done");
    y += 36 + gap;
    // As large as it is, and close up, on a pale page and on a dark one.
    const Colour pale = with(toneOf(0xfff9f1)), dark = with(toneOf(0x282434));
    ui.fill({left, y, w / 2 + 22, shown}, pale, 22);
    ui.fill({left + w / 2, y, w / 2, shown}, dark, 22);
    ui.fill({left + w / 2, y, 22, shown}, dark);
    for (int i = 0; i < 2; i++) {
        const double between = window ? 27 : 20, x = left + w / 4 + i * w / 2 - (20 + between + 74) / 2;
        dotSample({x + 10, y + shown / 2}, 1);
        dotSample({x + 20 + between + 37, y + shown / 2}, 4);
    }
    y += shown + gap;
    const double each = (rows - 2) / 3;
    dyes(10, {left, y, w, each}, L"Outer", Mark, s.outer, DotStyle::cream);
    dyes(11, {left, y + each + 1, w, each}, L"Outline", Mark, s.outline, DotStyle::ink);
    dyes(12, {left, y + 2 * (each + 1), w, each}, L"Inner", Mark, s.inner, DotStyle::gold);
    y += rows + gap;
    ui.bar(id("dot size"), {left, y, w, 38}, L"Dot size", std::to_wstring(int(s.diameter)) + L" px", s.diameter, DotStyle::least, DotStyle::most, 1);
    ui.bar(id("dot inside"), {left, y + 45, w, 38}, L"Inner circle", std::to_wstring(int(s.innerPercent)) + L"%", s.innerPercent, DotStyle::leastInner, DotStyle::mostInner, 5);
    y += 83 + gap;
    const Type small_{14, 500};
    if (window)
        ui.words(L"Applies to all pets. The center stays on your click point.", {left, y, w, 17}, small_, ui.look.ink(), Side::Middle);
    else {
        ui.words(L"Applies to all pets.", {left, y, w, 17}, small_, ui.look.ink(), Side::Middle);
        ui.words(L"The center stays on your click point.", {left, y + 17, w, 17}, small_, ui.look.ink(), Side::Middle);
    }
    if (const int row = mixing.row; row >= 0) {
        if (blend())
            (row == 10 ? s.outer : row == 11 ? s.outline : s.inner) = dyeOf(mixing.tone);
    } else if (ui.take(VK_ESCAPE) || ui.take(VK_RETURN))
        leave_ = true;
    if (!(s == before))
        changed();
    if (leave_) {
        editing = false;
        ui.forget();
        ui.again();
    }
}
} // namespace win
