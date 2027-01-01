#include "PhotoBooth.hpp"
#include "Letters.hpp"
#include "NewYearArt.hpp"
#include "PictureCorners.hpp"

namespace win {
namespace {
// The same Direct2D context draws both the page and the still. Finish the
// outer draw before touching an offscreen target, then restore all its clips.
struct Offscreen {
    Ui &u;
    explicit Offscreen(Ui &ui) : u(ui) { u.lift(); }
    ~Offscreen() { u.lower(); }
};

void checkers(Ui &u, Box b) {
    const double step = std::max(7., b.w / 18);
    u.fill(b, {.74f, .74f, .74f});
    for (int row = 0; row * step < b.h; ++row)
        for (int col = (row + 1) % 2; col * step < b.w; col += 2)
            u.fill(b.shared({b.x + col * step, b.y + row * step, step, step}), {.61f, .61f, .61f});
}

bool button(Ui &u, Id key, Box b, const Press &style, const wstring &name, Icon icon = Icon::None,
            const wstring &tip = {}) {
    const auto fired = u.press(key, b, style, name, icon, tip);
    u.describe(key, b, name.empty() ? tip : name);
    return fired;
}

wstring percent(double n) {
    return number(std::round(n * 100)) + L"%";
}

void slider(Ui &u, Id key, Box b, const wstring &label, double &v, double low, double high, double step,
            double stride) {
    const auto height = std::min(28., b.h);
    const Box track{b.x + 64, b.middle().y - height * .5, b.w - 112, height};
    u.slide(key, track, v, low, high, step, stride);
    const auto value = low < 0 ? number(v) + L"°" : percent(v);
    u.words(label, b, {14}, u.look.ink());
    u.words(value, b, {13, 700}, u.look.soft(), Side::Right);
    u.describe(key, track, label + L", " + value + L". Use arrow keys to adjust");
}

constexpr auto field = id("photo caption");
constexpr auto poseKey = id("photo pose");
constexpr auto turnKey = id("photo preview");
} // namespace

void PhotoBooth::feedback(const wstring &message) {
    status = message;
    until = 0;
}

void PhotoBooth::reset() {
    shot = {};
    shot.year = celebrationYear();
    stopFireworks();
    letters::replace(shot.caption, 0, 0, called, 32, 1024);
    tab = group = 0;
    chooser = dragging = false;
    last.reset();
    print.reset();
    feedback({});
}

void PhotoBooth::animate(Ui &u, Box controls) {
    // Keep the frame being viewed when Reduce Motion changes or a picker
    // opens. A replay uses the same still as the original print at both ends.
    if (u.reduced || chooser || pending)
        stopFireworks();
    if (playingFrom) {
        const double elapsed = u.now - *playingFrom;
        if (!(elapsed >= 0 && elapsed < double(SCNewYearSeconds))) {
            shot.fireworks = 0;
            stopFireworks();
        } else {
            shot.fireworks = elapsed;
            u.again(1. / 30);
        }
    }
    const wstring action = u.reduced ? L"Next sky" : playingFrom ? L"Pause" :
                           shot.fireworks > 0 ? L"Resume" : L"Play";
    const auto title = u.reduced ? action : action + L" fireworks";
    const auto icon = u.reduced ? Icon::Sparkle : playingFrom ? Icon::Pause : Icon::Play;
    const Id key = id("photo fireworks");
    if (u.press(key, controls, {Press::Strong, 32, 8, controls.w < 100 ? 13. : 14.},
                controls.w < 100 ? action : title, icon,
                u.reduced ? L"Choose another still sky" : L"Pause the sky to keep this moment")) {
        if (u.reduced) {
            shot.fireworks += 1.5;
            if (shot.fireworks >= double(SCNewYearSeconds))
                shot.fireworks = 0;
        } else if (playingFrom)
            stopFireworks();
        else
            playingFrom = u.now - shot.fireworks;
        u.again();
    }
    u.describe(key, controls, title);
}

void PhotoBooth::preview(Ui &u, Studio &s, const CatRef &cat, Box area) {
    const double w = std::min(area.w, area.h * shot.aspect());
    const auto b = Box::around(area.middle(), w, w / shot.aspect());
    if (print) {
        u.hit(turnKey, b);
        if (u.isDown(turnKey) && (u.in.pressed & SCPrimary)) {
            dragging = true;
            startX = u.in.at.x;
            startAngle = shot.degrees;
        }
        if (dragging && (u.isDown(turnKey) || (u.in.released & SCPrimary))) {
            const double angle = startAngle + (u.in.at.x - startX) * 300 / std::max(1., b.w);
            shot.degrees = std::round(angle - 360 * std::floor((angle + 180) / 360));
        }
        if (!(u.in.held & SCPrimary))
            dragging = false;
        if (u.selected(turnKey)) {
            const int dir = u.take(VK_LEFT) ? -1 : u.take(VK_RIGHT) ? 1 : 0;
            shot.degrees = std::clamp(shot.degrees + dir * 5., -180., 180.);
        }
    }
    if (!last || *last != shot) {
        last = shot;
        feedback({});
        Offscreen pause(u);
        print = cat ? lens.preview(s, *cat, shot) : nullptr;
        if (!playingFrom)
            u.again();
    }
    if (!print) {
        const auto retry = Box::around(b.middle() + Spot{0, 13}, std::min(132., b.w), 30);
        u.words(L"Preview unavailable", retry.moved(0, -30), {13, 700}, u.look.soft(), Side::Middle);
        if (button(u, id("photo retry"), retry, Press::pill(), L"Try again")) {
            last.reset();
            u.again();
        }
        return;
    }
    u.shadow(b, 6, 7, 4, .18);
    if (shot.sticker())
        checkers(u, b);
    u.picture(print->page.get(), b);
    pictureCorners(u, b, 6, u.look.page());
    if (u.focus(turnKey))
        u.focusRing(b, 6);
    u.describe(turnKey, b,
               called + L", " + shot.choice().title(*cat) + L", " + photo::scenes[shot.scene] + L", " +
                   number(shot.degrees) + L"°. Drag or use arrow keys to turn");
    u.help(turnKey, b, L"Drag left or right to turn your pet");
}

void PhotoBooth::backdrops(Ui &u, Box area) {
    constexpr int count = int(std::size(photo::scenes));
    constexpr double gap = 6;
    const double width = (area.w - (count - 1) * gap) / count;
    vector<Box> boxes;
    std::array<ID2D1Bitmap1 *, count> thumbnails{};
    for (int i = 0; i < count; ++i)
        boxes.push_back({area.x + i * (width + gap), area.y, width, area.h});
    for (int i = 0; i < count; ++i)
        thumbnails[i] = lens.tile(u, photo::Scene(i), shot.year);
    const auto key = id("photo scene");
    const auto next =
        u.choice(key, boxes, shot.scene, [&](int i, Box b, bool on, double lit, bool focus) {
            const Box image{b.x, b.y, b.w, b.h - 19};
            if (i == photo::Sticker) {
                checkers(u, image);
                u.icon(Icon::Paw, image.middle() + Spot{0, 1.5}, 22, {0, 0, 0, .25f});
                u.icon(Icon::Paw, image.middle(), 22, with(white));
            } else {
                u.clip(image);
                u.picture(thumbnails[i], i == photo::NewYear ? image : RoomArt::cover(image, RoomArt::panorama));
                u.unclip();
            }
            pictureCorners(u, image, 9, u.look.raised ? u.look.card() : u.look.page());
            u.edge(image, u.look.strong(on ? 1 : .16 + .54 * lit), on ? 2.5 : 1 + lit, 9);
            if (on) {
                const Spot check{image.right() - 11, image.y + 11};
                u.disc(check, 8.5, u.look.strong());
                u.icon(Icon::Check, check, 11, u.look.onStrong());
            }
            const wstring label = photo::scenes[i];
            u.words(label, {b.x, image.bottom() + 1, b.w, 18},
                    u.fitted(label, {12, on ? 800 : 550}, b.w, .72), on ? u.look.ink() : u.look.soft(),
                    Side::Middle);
            if (focus)
                u.focusRing(image, 9, 0);
            u.describe(Ui::choiceKey(key, i), b, label, Ui::Role::Option, on, key);
        });
    if (next != shot.scene) {
        shot.scene = photo::Scene(next);
        stopFireworks();
        u.again();
    }
    if (shot.sticker() && tab == 2)
        tab = 0;
}

void PhotoBooth::framing(Ui &u, Box b) {
    if (!shot.sticker())
        shot.portrait =
            u.segments(id("photo framing"), b, {L"Full body", L"Portrait"}, shot.portrait) == 1;
    else
        u.words(L"Transparent PNG  ·  1536 × 1536", b, {13, 700}, u.look.soft(), Side::Middle);
}

void PhotoBooth::poses(Ui &u, const Cat &cat, Box area) {
    const double h = std::min(34., area.h * .255), side = h + 7;
    Press arrows = Press::disc(h);
    arrows.size = 13;
    if (button(u, id("photo previous"), {area.x, area.y, h, h}, arrows, L"", Icon::Previous,
               L"Previous pose"))
        shot.choose(shot.pose - 1);
    const auto title = shot.choice().title(cat);
    const Box center{area.x + side, area.y, area.w - 2 * side, h};
    const bool open = u.press(poseKey, center, Press::pill(), [&](const Box &b, Colour c) {
        const Box room{b.x + 9, b.y, b.w - 34, b.h};
        u.words(title, room, u.fitted(title, {15, 750}, room.w, .50), c, Side::Middle);
        u.icon(Icon::Down, {b.right() - 16, b.middle().y}, 13, c);
    });
    u.describe(poseKey, center, L"Choose pose, " + title);
    u.help(poseKey, center, L"Choose a pose or trick");
    if (button(u, id("photo next"), {area.right() - h, area.y, h, h}, arrows, L"", Icon::Next,
               L"Next pose"))
        shot.choose(shot.pose + 1);
    if (open || (u.selected(poseKey) && u.take(VK_DOWN))) {
        chooser = true;
        group = shot.choice().group;
        u.forget();
        u.focusKey(id("photo option", shot.pose), !u.in.released);
    }
    const double row = (area.h - h - 3) / 3.;
    const Box line{area.x, area.y + h + 3, area.w, row};
    slider(u, id("photo moment"), line, L"Moment", shot.phase, 0, .998, .002, 10);
    slider(u, id("photo angle"), line.moved(0, row), L"Angle", shot.degrees, -180, 180, 1, 5);
    slider(u, id("photo size"), line.moved(0, row * 2), L"Size", shot.size, .55, 1, .01, 2);
}

void PhotoBooth::caption(Ui &u, Box b) {
    if (shot.sticker()) {
        u.icon(Icon::Paw, {b.middle().x, b.middle().y - 11}, 22, u.look.ink(.8));
        u.words(L"Sticker includes a paper edge", b.moved(0, 12), {13, 650}, u.look.soft(),
                Side::Middle);
        return;
    }
    const Box title{b.x, b.y, b.w, 19};
    u.words(L"Caption", title, {15, 750}, u.look.ink());
    u.words(std::to_wstring(letters::stops(shot.caption).size() - 1) + L" / 32", title, {12, 600},
            u.look.soft(), Side::Right);
    const Box input{b.x, b.y + 22, b.w - 37, b.h - 22};
    if (u.field(field, input, shot.caption, L"Add a caption", {15}, 32, false, 1024).done)
        u.focusKey(0, false);
    u.describe(field, input, L"Caption, " + shot.caption, Ui::Role::Edit);
    if (!shot.caption.empty()) {
        const auto clear = Box::around({b.right() - 15, input.middle().y}, 30, 30);
        if (button(u, id("photo clear"), clear, Press::bare(30, 14), L"", Icon::Cross,
                   L"Remove caption")) {
            shot.caption.clear();
            u.focusKey(field, false);
        }
    }
}

void PhotoBooth::menu(Ui &u, const Cat &cat, Box area) {
    u.isolate();
    const auto before = u.look;
    const auto level = u.level;
    u.level = level + 1;
    u.fill(area, {0, 0, 0, u.look.dark ? .35f : .19f});
    const bool narrow = area.w < 565;
    const double width = std::min(area.w - 24, narrow ? 362. : 560.);
    const double height = std::min(area.h - 24, 452.);
    const Box card = Box::around(area.middle(), width, height);
    const auto room = card.in(narrow ? 12 : 16);
    u.look = before.onCard();
    u.shadow(card, 24, 14, 6, .16);
    u.fill(card, u.look.card(), 24);
    u.edge(card, u.look.ink(.1), 1, 24);
    u.words(L"Choose a pose", {room.x + 3, room.y, room.w - 39, 30}, {19, 800}, u.look.ink());
    bool dismiss = u.take(VK_ESCAPE) || ((u.in.pressed & SCPrimary) && !card.has(u.in.at));
    if (button(u, id("photo dismiss"), {room.right() - 30, room.y, 30, 30}, Press::disc(30), L"",
               Icon::Cross, L"Close pose picker"))
        dismiss = true;

    constexpr Id categories = id("photo groups");
    vector<Box> boxes;
    for (int i = 0; i < int(std::size(photo::groups)); ++i) {
        const int columns = i < 4 ? 4 : 3;
        const double width = (room.w - (columns - 1) * 5) / columns;
        boxes.push_back({room.x + (i % 4) * (width + 5), room.y + (i < 4 ? 39 : 75), width, 31});
    }
    group = u.choice(
        categories, boxes, group,
        [&](int i, Box b, bool on, double lit, bool focus) {
            const wstring name = photo::groups[i];
            u.fill(b, on ? u.look.strong() : mix(u.look.pale(), u.look.paleLit(), lit), 11);
            u.words(name, b, u.fitted(name, {13.5, 750}, b.w - 6, .70),
                    on ? u.look.onStrong() : u.look.ink(), Side::Middle);
            if (focus)
                u.focusRing(b, 11, 0);
            u.describe(Ui::choiceKey(categories, i), b, name, Ui::Role::Tab, on, categories);
        },
        {}, 4);

    vector<int> items;
    const auto &list = photo::poses();
    for (int i = 0; i < int(list.size()); ++i)
        if (list[i].group == group)
            items.push_back(i);
    const int n = int(items.size());
    if (u.selected(categories) && (u.take(VK_RETURN) || u.take(VK_SPACE)))
        u.focusKey(id("photo option", items.front()));
    for (int i = 0; i < n; ++i) {
        if (!u.selected(id("photo option", items[i])))
            continue;
        const int next = u.take(VK_HOME)    ? 0
                         : u.take(VK_END)   ? n - 1
                         : u.take(VK_LEFT)  ? i - 1
                         : u.take(VK_RIGHT) ? i + 1
                         : u.take(VK_DOWN)  ? i + 2
                         : u.take(VK_UP)    ? i - 2
                                            : i;
        if (next < 0)
            u.focusKey(categories);
        else if (next < n && next != i)
            u.focusKey(id("photo option", items[next]));
        break;
    }
    const double top = room.y + 119, row = std::min(40., (room.bottom() - top + 5) / ((n + 1) / 2));
    const double tile = (room.w - 7) / 2;
    int selected = -1;
    for (int i = 0; i < n; ++i) {
        const int index = items[i];
        const Box b{room.x + (i % 2) * (tile + 7), top + row * (i / 2), tile, row - 5};
        const auto key = id("photo option", index);
        const auto name = list[index].title(cat);
        const bool on = shot.pose == index;
        if (u.hit(key, b))
            selected = index;
        const double lit = u.lit(key, u.over(b));
        u.fill(b, on ? u.look.strong() : mix(u.look.pale(), u.look.paleLit(), lit), 11);
        const auto ink = on ? u.look.onStrong() : u.look.ink();
        const Box text{b.x + 9, b.y, b.w - (on ? 35 : 18), b.h};
        u.words(name, text, u.fitted(name, {14, 700}, text.w, .50), ink);
        if (on)
            u.icon(Icon::Check, {b.right() - 14, b.middle().y}, 14, ink);
        if (u.focus(key))
            u.focusRing(b, 11, 0);
        u.describe(key, b, name, Ui::Role::Option, on);
    }
    u.look = before;
    u.level = level;
    if (selected >= 0 || dismiss) {
        if (!dismiss)
            shot.choose(selected);
        chooser = false;
        u.forget();
        u.focusKey(poseKey, !u.in.released && !u.in.pressed);
    }
}

void PhotoBooth::actions(Ui &u, Studio &s, const CatRef &cat, Box area, bool compact) {
    if (!status.empty()) {
        if (!until)
            until = u.now + 3;
        if (until <= u.now)
            feedback({});
        else
            u.again(until - u.now);
    }
    const double h = compact ? 38 : 40;
    const Box save{area.right() - 126, area.middle().y - h / 2, 126, h};
    const Box copy{save.x - 101, save.y, 91, h};
    const Box msg{area.x, area.y, copy.x - area.x - 7, area.h};
    const auto hint = status.empty() ? L"Drag to turn" : status;
    const Type type{compact ? 12.5 : 14., 650};
    if (u.wide(hint, type) <= msg.w)
        u.words(hint, msg, type, u.look.soft());
    else if (!status.empty())
        u.paragraph(hint, msg, {11.5, 650}, u.look.ink());
    const bool enabled = u.enabled;
    u.enabled = enabled && cat && print && !pending;
    const bool copying = button(u, id("photo copy"), copy, {Press::Pale, h, 10, 15}, L"Copy", Icon::Copy,
                                L"Copy the full-size PNG (Ctrl+C)") ||
                         (!u.selected(field) && u.take('C', true));
    const bool saving = button(u, id("photo save"), save, {Press::Strong, h, 12, 15}, L"Save PNG",
                               Icon::Export, L"Save a PNG file (Ctrl+S)") ||
                        u.take('S', true);
    if (u.enabled && (copying || saving)) {
        Offscreen pause(u);
        stopFireworks();
        auto png = lens.png(s, *cat, shot);
        if (png.empty())
            feedback(L"Try another pose");
        else
            pending = PhotoOutput{std::move(png), shot.filename(called), copying};
        u.again();
    }
    u.enabled = enabled;
}

bool PhotoBooth::draw(Ui &u, Studio &s, const CatRef &cat, const wstring &name, Box area, bool compact) {
    if (const auto serial = cat ? cat->serial : 0; serial != subject || name != called) {
        subject = serial;
        called = name;
        reset();
    }
    if (!chooser && u.take(VK_ESCAPE)) {
        if (!u.selected(field))
            return true;
        u.focusKey(0, false);
    }
    // Only the open sheet may act on this frame's clicks and keystrokes.
    const bool modal = chooser;
    auto input = modal ? std::exchange(u.in, Input{}) : Input{};
    compact |= area.w < 680 || area.h < 406;
    const double inset = compact ? 14 : 20, head = compact ? 48 : 53, foot = compact ? 54 : 58;
    const Box top{area.x + inset, area.y, area.w - 2 * inset, head};
    const Box body{top.x, top.bottom(), top.w, area.h - head - foot - 4};
    const Box bottom{top.x, area.bottom() - foot, top.w, foot};
    const Box back{top.x, top.middle().y - 16, 32, 32};
    u.clip(area);
    u.fill(area, u.look.page());
    const bool close = button(u, id("photo close"), back, Press::disc(32), L"",
                              compact ? Icon::Cross : Icon::Previous, L"Close Photo studio");
    const double playWidth = shot.scene != photo::NewYear ? 0 : compact ? 89 : 170;
    const Box title{back.right() + 9, top.y, top.w - 125 - playWidth, top.h};
    u.words(L"Photo studio", title, u.fitted(L"Photo studio", {compact ? 19. : 22., 800}, title.w, .72),
            u.look.ink());
    if (playWidth)
        animate(u, {top.right() - 81 - playWidth, back.y, playWidth, 32});
    if (button(u, id("photo reset"), {top.right() - 74, back.y, 74, 32}, Press::pill(), L"Reset")) {
        reset();
        u.again();
    }

    Box view;
    if (compact) {
        const double rows = std::clamp(body.h - 151, 124., 150.);
        const Box controls{body.x, body.bottom() - rows, body.w, rows};
        const Box tabs{body.x, controls.y - 43, body.w, 35};
        view = {body.x, body.y + 1, body.w, std::max(36., tabs.y - body.y - 11)};
        vector<wstring> titles{L"Scene", L"Pose"};
        if (!shot.sticker())
            titles.push_back(L"Caption");
        tab = u.segments(id("photo tabs"), tabs, titles, tab);
        if (tab == 0) {
            backdrops(u, {controls.x, controls.y, controls.w, rows - 73});
            framing(u, {controls.x, controls.bottom() - 69, controls.w, 34});
            slider(u, id("photo size"), {controls.x, controls.bottom() - 31, controls.w, 31}, L"Size",
                   shot.size, .55, 1, .01, 2);
        } else if (tab == 1 && cat)
            poses(u, *cat, controls);
        else if (tab == 2)
            caption(u, Box::around(controls.middle(), controls.w, 58));
    } else {
        const double width = std::clamp(area.w * .42, 336., 410.);
        const double height = std::min(body.h, 400.);
        const Box panel{body.right() - width, body.middle().y - height / 2, width, height};
        const auto old = u.look;
        u.look = old.onCard();
        u.fill(panel, u.look.card(), 25);
        u.edge(panel, u.look.ink(.05), .9, 25);
        const auto controls = panel.in(height < 350 ? 14 : 19);
        const double gap = height < 350 ? 10 : 17;
        const double sceneH = std::clamp(height * .19, 55., 73.);
        const Box scenes{controls.x, controls.y + 23, controls.w, sceneH};
        const Box text{controls.x, controls.bottom() - 57, controls.w, 57};
        u.words(L"Backdrop", {controls.x, controls.y, controls.w, 18}, {15, 750}, u.look.ink());
        backdrops(u, scenes);
        if (cat)
            poses(u, *cat,
                  {controls.x, scenes.bottom() + gap, controls.w, text.y - scenes.bottom() - 2 * gap});
        caption(u, text);
        u.look = old;
        const double room = panel.x - body.x - 20;
        const double image = std::min(room / shot.aspect(), body.h - 51);
        const double topY = body.middle().y - (image + 48) * .5;
        view = {body.x, topY, room, image};
        framing(u, Box::around({view.middle().x, view.bottom() + 31}, std::min(room, 268.), 35));
    }
    preview(u, s, cat, view);
    actions(u, s, cat, bottom, compact);
    if (modal)
        u.in = input;
    if (chooser && cat)
        menu(u, *cat, area);
    u.unclip();
    return close;
}
} // namespace win
