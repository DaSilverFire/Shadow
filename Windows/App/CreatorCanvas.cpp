#include "CreatorRoom.hpp"
#include "FaceDesk.hpp"
#include "CreatorControls.hpp"

namespace win {
using namespace workshop;
namespace {
RECT pixels(Box b, double k) {
    return {LONG(std::ceil(b.x * k)), LONG(std::ceil(b.y * k)), LONG(std::floor(b.right() * k)), LONG(std::floor(b.bottom() * k))};
}
constexpr int clips[] = {SCIdle, SCWalk, SCRun, SCIdle, SCIdle, SCIdle, SCMeow, SCLeft, SCSleep};
constexpr double seconds[] = {1.78, 1.70, 1.45, 1.25, 1.25, .94, 1.62, 1.45, 2.36};
static_assert(std::size(clips) == actCount && std::size(seconds) == actCount);
double spanAt(const Cat &cat, double size) {
    SCPortrait p{};
    sc_model_portrait(cat.motion(), SCIdle, .085, 0, size, &p);
    return std::max(.01, p.span);
}
Finish undressed(Finish f) {
    // Expose the actual coat while painting. A hidden jacket cannot intercept
    // a pick or take the color, and the inset always wears the whole outfit.
    f.hat = Hat::none;
    f.clothes = Clothes::none;
    f.glasses = Eyewear::none;
    f.wear = Wear::none;
    f.back = Back::none;
    f.wearMeme(nullptr);
    if (f.creator && !f.creator->parts.empty()) {
        auto d = f.creator.get();
        d.parts.clear();
        f.creator = CreatorRef(std::move(d));
    }
    return f;
}
} // namespace

void CreatorRoom::changeView(Ui &u, Box b) {
    const bool narrow = b.w < 452;
    double x = b.x;
    const auto toggle = [&](Camera value, const wchar_t *text, double width, Icon icon, const wchar_t *tip) {
        const Box slot{x, b.y, width, b.h};
        x += width + 4;
        if (button(u, id("work camera", int(value)), slot, text, icon, camera == value, true, tip)) {
            camera = camera == value ? Camera::Edit : value;
            u.again();
        }
    };
    toggle(Camera::Turn, L"Turn", narrow ? 51. : 74., narrow ? Icon::None : Icon::Redo, L"Turn with a drag or hold Space");
    toggle(Camera::Pan, L"Pan", narrow ? 45. : 71., narrow ? Icon::None : Icon::Hand, L"Drag to move the view");
    const double width = narrow ? 103 : 150;
    const Box check{b.right() - width, b.y, width, b.h};
    if (button(u, id("work motion"), check, moving ? (narrow ? L"Edit" : L"Back to edit") : narrow ? L"Motion" : L"Check in motion",
               narrow ? Icon::Film : Icon::None, moving, true, L"Review nine motions")) {
        editor->history();
        moving = !moving;
        compare = false;
        playing = moving && !u.reduced;
        phase = 0;
        act = 0;
        drag = Drag::None;
        camera = Camera::Edit;
        u.again();
    }
    const double mid = (x + check.x - 4) * .5;
    const Box labelBox{mid - 27, b.y, 54, b.h};
    for (int dir : {-1, 1}) {
        const Box at{dir < 0 ? labelBox.x - 32 : labelBox.right() + 2, b.y, 30, b.h};
        if (button(u, id("work zoom", dir + 1), at, L"", dir < 0 ? Icon::Minus : Icon::Plus,
                   false, dir < 0 ? zoom > .65 : zoom < 4., dir < 0 ? L"Zoom out" : L"Zoom in")) {
            zoom = std::clamp(zoom * (dir < 0 ? 1 / 1.18 : 1.18), .65, 4.);
            u.again();
        }
    }
    if (button(u, id("work center"), labelBox, std::to_wstring(std::lround(zoom * 100)) + L"%",
               Icon::None, false, true, L"Reset zoom and position", true)) {
        zoom = 1;
        pan = {};
        u.again();
    }
}

void CreatorRoom::motion(Ui &u, Box b) {
    label(u, row(b, b.y, 29), L"Check in motion", 19, 830);
    hint(u, row(b, b.y + 30, 21), L"See the finished pet from every angle.");
    const double line = std::clamp((b.h - 174) / 3., 35., 65.);
    double y = b.y + 61;
    for (int i = 0; i < actCount; ++i) {
        auto at = column(row(b, y + i / 3 * (line + 5), line), i % 3, 3, 5);
        if (button(u, id("work act", i), at, acts[i], Icon::None, act == i)) {
            act = i;
            phase = playing ? 0 : .5;
            u.again();
        }
    }
    y += 3 * (line + 5) + 12;
    const Box play{b.x, y, 38, 35};
    if (button(u, id("work play"), play, L"", playing ? Icon::Pause : Icon::Play,
               true, true, playing ? L"Pause motion" : L"Play all motions")) {
        playing = !playing;
        u.again();
    }
    const Box track{b.x + 49, y, b.w - 100, 35};
    const auto scrub = id("work scrub");
    u.describe(scrub, track, L"Motion position", Ui::Role::Slider);
    if (u.slide(scrub, track, phase, 0, 1, .005, 2).changed) playing = false;
    hint(u, {b.right() - 50, y, 50, 35}, std::to_wstring(std::lround(100 * phase)) + L"%", Side::Right);
    if (button(u, id("work edit"), row(b, y + 51, 36), L"Return to editing", Icon::Pencil)) {
        moving = playing = false;
        u.again();
    }
}

// All geometry delivered to the hit tester is in logical window units. The
// matching draw uses the device scale exactly once, including on mixed DPI.
void CreatorRoom::preview(Ui &u, Stage &s, const CatRef &pet, bool small) {
    const auto k = u.k;
    const auto clip = pixels(s.area, k);
    const int clipID = moving ? clips[act] : editor->playing() ? editor->clip() : SCIdle;
    const bool blinkNow = (moving && act == 5) || editor->blink();
    if (blinkNow && !blink) {
        SCMotionKey keys[5]{};
        const float time[]{0.f, .33f, .5f, .67f, 1.f};
        for (int i = 0; i < 5; ++i) keys[i].phase = time[i];
        keys[2].channel[SCMotionBlink] = 1;
        blink.reset(sc_motion_actor(source->motion(), keys, 5), sc_model_close);
    }
    const auto *actor = blinkNow && blink ? blink.get() : pet->motion();
    const double a = moving && (act == 3 || act == 4)
                         ? yaw + (act == 3 ? -1. : 1.) * 1.34 * std::pow(std::sin(phase * BrushMark::pi), 2) : yaw;
    const double moment = editor->playing() ? editor->progress() :
                          !moving ? .085 : (act == 3 || act == 4) ? .085 : phase;
    if (small) {
        if (view == 3 && !moving && !editor->playing()) sc_model_beans(actor, 1, a, s.side * k, &s.pose);
        else sc_model_portrait(actor, clipID, moment, a, s.side * k, &s.pose);
        s.root = {s.area.middle().x, s.area.middle().y + s.pose.span * 1.07 / k};
    } else {
        const double fit = pet->finish.proportions.headroom(pet->longEars());
        double lens = pet->longEars() ? .210 : .238;
        if (mode == Wearables && book.mount() == SCWearBackpack) lens *= .91;
        if (source->finish.tall() && mode != Face) lens *= .94;
        const bool close = mode == Face && view != 2 && view != 3;
        const double unit = s.side * lens / fit;
        const double base = s.side * unit / spanAt(*pet, s.side);
        SCPortrait still{};
        sc_model_portrait(pet->motion(), SCIdle, .085, a, base, &still);
        if (view == 3 && !moving && !editor->playing())
            sc_model_beans(actor, 1, a, base * zoom * k, &s.pose);
        else sc_model_portrait(actor, clipID, moment, a, base * zoom * k, &s.pose);
        const double x = s.area.middle().x - still.head.x * (zoom - 1);
        const double y = close ? s.area.middle().y + .02 * s.side - still.head.y * zoom
                               : s.area.middle().y + .288 * s.side - still.head.y * (zoom - 1);
        s.root = {x + pan.x, y + pan.y};
    }
    u.lift();
    const bool drew = u.studio.draw(*pet, s.pose, *u.page, s.root.x * k, s.root.y * k, !pet->paleLine, true, &clip,
                                    true, SCArtNone, editor->pin());
    u.lower();
    if (!drew) notice(u, L"Couldn’t draw this preview. Your edits are still here.");
}
void CreatorRoom::canvas(Ui &u, Box b, double desktopSize) {
    const auto before = u.look;
    u.fill(b, u.look.room(), 23);
    u.edge(b, u.look.ink(.07), 1, 23);
    const Box toolbar{b.x + 11, b.y + 11, b.w - 22, 32};
    changeView(u, toolbar);
    const Box feet{b.x + 12, b.bottom() - 46, b.w - 24, 34};
    const auto views = Box{feet.x, feet.y, feet.w - 50, 34};
    const wchar_t *names[]{L"Front", L"Side", L"Back", L"Paws"};
    for (int i = 0; i < 4; ++i)
        if (button(u, id("work view", i), column(views, i, 4, 4), names[i], Icon::None,
                   view == i, !moving || i != 3)) chooseCamera(i);
    if (button(u, id("work inset"), {feet.right() - 40, feet.y, 40, 34}, L"", Icon::Screen, actual,
               true, L"Preview desktop size")) {
        actual = !actual;
        u.again();
    }
    Stage s;
    s.area = {b.x + 5, toolbar.bottom() + 6, b.w - 10, feet.y - toolbar.bottom() - 38};
    const double miniSize = desktopSize;
    // Reserve room for the real-size view. In the compact window it used
    // to cover the left eye, a collar or a hand while zooming.
    const double edge = std::ceil(miniSize * 1.36 + 9);
    if (actual) {
        s.mini = {s.area.x + 7, s.area.middle().y - edge * .5, edge, edge};
        const double reserved = edge + 10;
        s.area.x += reserved;
        s.area.w -= reserved;
    }
    s.side = std::min(s.area.w * .995, s.area.h * .985);
    if (s.side <= 1) return;
    if (moving && playing && menu == Menu::None) {
        phase += u.elapsed / seconds[act];
        if (phase >= 1.) {
            phase = 0;
            act = (act + 1) % actCount;
        }
        u.again(1. / 45.);
    }
    if (u.over(s.area) && u.in.wheel && drag == Drag::None) {
        const double before = zoom;
        zoom = std::clamp(zoom * std::exp(-u.in.wheel * .00165), .65, 4.);
        const auto d = u.in.at - s.area.middle() - pan;
        pan = pan + Spot{d.x * (1 - zoom / before), d.y * (1 - zoom / before)};
        u.again();
    }
    const double limit = std::max(1., zoom - .55) * s.side * .72;
    pan.x = std::clamp(pan.x, -limit, limit);
    pan.y = std::clamp(pan.y, -limit, limit);
    const auto &shown = compare ? book.original : book.finish();
    if (!current || current->finish != shown) {
        auto value = shown;
        if (!source->costumesAllowed()) value.wearMeme(nullptr);
        current = dressed(source, value);
        bare.reset();
    }
    const bool strip = mode == Paint && !moving && !fullLook;
    if (strip && !bare) bare = dressed(current, undressed(current->finish));
    u.clip(s.area);
    // A quiet circle behind the pet keeps the silhouette readable in either theme.
    const auto center = s.area.middle();
    u.disc(center, s.side * .468, with(u.look.dark ? u.look.eye : white, u.look.dark ? .105 : .46));
    u.ring(center, s.side * .468, u.look.ink(.034), 1);
    u.icon(Icon::Sparkle, center + Spot{-.395 * s.side, -.317 * s.side}, 18, u.look.ink(.14));
    u.icon(Icon::Sparkle, center + Spot{ .377 * s.side,  .296 * s.side}, 13, u.look.ink(.14));
    preview(u, s, strip ? bare : current, false);
    if (mode == Face && zoom > 1.23) {
        // Let the paws or tail fade out of a close-up. Nested washes also work
        // on D2D implementations that flatten transparent gradient stops.
        auto wash = u.look.room();
        const int edge = int(std::min(23., s.area.h * .07));
        for (int i = edge; i > 0; --i) {
            wash.a = 1.f / i;
            u.fill({s.area.x, s.area.y, s.area.w, double(i)}, wash);
            u.fill({s.area.x, s.area.bottom() - i, s.area.w, double(i)}, wash);
        }
    }
    u.unclip();
    if (s.mini.w > 0) {
        u.fill(s.mini, u.look.card(), 15);
        u.edge(s.mini, u.look.ink(.1), 1, 15);
        Stage small;
        small.area = s.mini.in(2);
        small.side = miniSize;
        preview(u, small, current, true);
        const auto dot = Spot{s.mini.right() - 11, s.mini.y + 12};
        u.disc(dot, 5, with(white));
        u.disc(dot, 3.8, with(Look::soot));
        u.disc(dot, 2, with(u.look.eye));
        hint(u, {s.mini.x - 3, s.mini.bottom() + 4, s.mini.w + 6, 22}, L"Desktop size", Side::Middle);
        u.help(id("work inset hint"), s.mini, L"Desktop size with the whole outfit");
    }
    u.clip(s.area);
    // The inset may need a different fit to show an outfit. Borrow the
    // editing surface last, only for the duration of this event.
    if (u.enabled && !moving && !compare && !fullLook && !editingDetail() && !editor->active() &&
        (mode != Wearables || (paintingItem() && book.part() && !book.finish().coversMount(book.mount())))) {
        auto p = s.pose;
        p.span /= u.k;
        if (!u.studio.contact(strip ? *bare : *current, p, mode == Paint, s.hit, paintingItem()))
            notice(u, paintingItem() ? L"Choose a visible accessory to paint." : L"Couldn’t place a handle on this coat.");
    }
    if (u.enabled) actions(u, s);
    u.unclip();
    u.look = before;
    const bool note = !message.empty() && noticeUntil > u.now;
    const bool locked = compare || moving || fullLook;
    const auto tip = note ? message :
        blocked ? L"Draft recovery unavailable. Export to keep a copy." :
        compare ? L"Before  ·  Choose After to continue editing." :
        moving ? wstring(acts[act]) + L"   ·   Drag to turn   ·   Wheel to zoom" :
        fullLook ? L"Outfit preview  ·  Back to paint resumes editing." :
        camera == Camera::Turn ? L"Drag to turn  ·  Choose Turn again to finish" :
        camera == Camera::Pan ? L"Drag to pan  ·  Choose Pan again to finish" :
        editor->active() || editingDetail() || (mode == Wearables && accessory == AccessoryTab::Motion)
            ? L"Drag to turn  ·  Shift to pan  ·  Wheel to zoom" :
        mode == Face ? L"Drag a handle  ·  Space to turn  ·  Wheel to zoom" :
        paintingItem() ? (placing ? L"Tap the accessory to paint  ·  Space to turn" : L"Drag a mark to move it  ·  Space to turn") :
        mode == Wearables ? L"Drag to place  ·  Space to turn  ·  Wheel to zoom" :
        tool == Sample ? L"Choose a color on the coat." :
        brush.shape ? L"Drag to place  ·  Select a stamp to edit it" :
        L"Drag to paint  ·  Space to turn  ·  Wheel to zoom";
    hint(u, {b.x + 11, feet.y - 29, b.w - 22, 24}, tip, Side::Middle);
    if (note) u.again(noticeUntil - u.now);
    if (locked && (u.in.pressed & SCPrimary) && u.over(s.area)) u.again();
}
} // namespace win
