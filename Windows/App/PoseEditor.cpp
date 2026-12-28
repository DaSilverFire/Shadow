#include "PoseEditor.hpp"

namespace win {
namespace {
wstring pct(double x) {
    return std::to_wstring(int(std::lround(100 * x))) + L"%";
}
bool button(Ui &ui, Id key, Box at, const wstring &label, bool on = false, Icon icon = Icon::None,
            const wstring &hint = {}) {
    ui.describe(key, at, hint.empty() ? label : hint);
    const auto style = Press{on ? Press::Strong : Press::Pale, at.h, 8, 14, 700};
    return ui.press(key, at, style, label, icon, hint);
}
bool menu(Ui &ui, Id key, Box at, const wstring &label, const wstring &hint) {
    ui.describe(key, at, hint + L", " + label);
    ui.help(key, at, hint);
    return ui.press(key, at, Press::pill(), [&](const Box &b, Colour ink) {
        const Box name{b.x + 12, b.y, b.w - 38, b.h};
        ui.words(label, name, ui.fitted(label, {14, 700}, name.w, .65), ink);
        ui.icon(Icon::Down, {b.right() - 16, b.middle().y}, 12, ink);
    });
}
} // namespace

PoseEditor::PoseEditor(const CatRef &base, const Profile &source, const MeshRef &geometry,
                       double heading, int room)
    : profile(source), mesh(geometry), scene(room), yaw(heading) {
    auto plain = profile;
    plain.animations.reset();
    original = customized(base, plain, mesh);
    dressed = customized(original, profile, mesh);
    if (profile.animations)
        book.takes = *profile.animations;
    for (const auto &a : book.takes)
        if (a.clip >= 0) {
            book.slot = a.clip;
            break;
        }
}
void PoseEditor::seek(double t) {
    book.phase = std::clamp(t, 0., 1.);
    playing = false;
}
void PoseEditor::update(const PoseBook &next) {
    if (next.takes != book.takes) {
        auto trial = profile;
        trial.animations = checkedActions(next.takes);
        dressed = customized(original, trial, mesh);
        profile = std::move(trial);
    }
    book = next;
    comparing = false;
    seek(next.phase);
    notice.clear();
}
void PoseEditor::edit(const std::function<void(PoseBook &)> &apply, Id drag) {
    try {
        auto next = book;
        apply(next);
        if (next == book)
            return;
        auto old = book;
        update(next);
        if (!drag || adjusting != drag) {
            if (before.size() == 40)
                before.pop_front();
            before.push_back(std::move(old));
        }
        adjusting = drag;
        after.clear();
    } catch (const std::exception &e) {
        error = wide(e.what());
    }
}
void PoseEditor::history(bool undo) {
    auto &from = undo ? before : after, &to = undo ? after : before;
    if (from.empty())
        return;
    try {
        auto old = book;
        update(from.back());
        from.pop_back();
        to.push_back(std::move(old));
        adjusting = 0;
    } catch (const std::exception &e) {
        error = wide(e.what());
    }
}
void PoseEditor::importFile(const wstring &path) {
    if (incoming.valid() || rename)
        return;
    incoming = std::async(std::launch::async, [path] { return exchange::readClips(path); });
}

void PoseEditor::takes(Ui &ui, House &house, Box b) {
    const int index = book.index();
    const auto name = index < 0 ? L"Family animation" : book.takes[index].name;
    if (menu(ui, id("saved takes"), {b.x, b.y, b.w - 130, 32}, name, L"Saved takes")) {
        vector<wstring> options;
        vector<int> positions;
        const auto option = [&](const wstring &title, int value) {
            options.push_back(title);
            positions.push_back(value);
        };
        if (index >= 0) {
            option(L"Rename take…", -1);
            option(L"Use family animation", -2);
        }
        for (int i = 0; i < int(book.takes.size()); ++i)
            if (book.takes[i].clip < 0)
                option(L"Use " + book.takes[i].name, i);
        if (!options.empty())
            option({}, -3);
        if (index >= 0)
            option(L"Delete this take", -4);
        for (int i = 0; i < int(book.takes.size()); ++i)
            if (book.takes[i].clip < 0)
                option(L"Delete spare · " + book.takes[i].name, -5 - i);
        if (options.empty())
            notice = L"Try a move or add a pose to start a take.";
        else {
            const int i = house.audition(options);
            if (i >= 0 && size_t(i) < options.size()) {
                const int value = positions[i];
                if (value == -1)
                    rename = true, proposed = name;
                else if (value == -2 || value >= 0)
                    edit([&](auto &state) { state.use(value); });
                else if (value <= -4)
                    edit([&](auto &state) {
                        state.takes.erase(state.takes.begin() + (value == -4 ? index : -value - 5));
                    });
            }
        }
        ui.again();
    }
    if (button(ui, id("try a move"), {b.right() - 122, b.y, 122, 32}, L"Try a move", false,
               Icon::Down)) {
        vector<wstring> titles;
        for (const auto &a : PoseBook::examples())
            titles.push_back(a.name);
        const int selected = house.audition(titles);
        if (selected >= 0)
            edit([&](auto &state) { state.example(selected); });
        ui.again();
    }
}

void PoseEditor::controls(Ui &ui, House &house, Box b) {
    static const vector<int> groups[] = {
        {SCMotionTilt, SCMotionNod, SCMotionLook, SCMotionEarL, SCMotionEarR},
        {SCMotionBlink, SCMotionJaw, SCMotionGazeX, SCMotionGazeY},
        {SCMotionPawL, SCMotionPawR, SCMotionReachL, SCMotionReachR, SCMotionFootL, SCMotionFootR},
        {SCMotionTail, SCMotionRaise, SCMotionCurl},
        {SCMotionSway, SCMotionBow, SCMotionRise, SCMotionHop, SCMotionSquash},
        {SCMotionTwist, SCMotionRoll, SCMotionPitch}};
    const auto text = ui.look.ink(), soft = ui.look.soft();
    const size_t active =
        std::count_if(book.takes.begin(), book.takes.end(), [](auto &a) { return a.clip >= 0; });
    const auto count = std::to_wstring(active) + L" custom  ·  " +
                       std::to_wstring(book.takes.size() - active) + L" spare";
    ui.words(L"Pose editor", {b.x, b.y, b.w, 23}, {19, 800}, text);
    ui.words(count, {b.x, b.y, b.w, 23}, {13, 650}, soft, Side::Right);
    takes(ui, house, {b.x, b.y + 31, b.w, 32});
    zone = ui.segments(id("pose zone"), {b.x, b.y + 71, b.w, 30},
                       {L"Head", L"Face", L"Paws", L"Tail", L"Body", L"Turn"}, zone);
    zone = std::clamp(zone, 0, 5);
    const auto &group = groups[zone];
    const double bottom = b.bottom() - 112;
    const double space = bottom - b.y - 108;
    const double step = std::min(43., space / group.size());
    double y = b.y + 108 + (space - step * group.size()) / 2;
    const auto values = book.sample();
    for (const int lane : group) {
        double value = values.value[lane];
        const auto key = id("pose value", lane);
        const Box bar{b.x + 98, y, b.w - 184, step};
        const auto label = lanes[lane].label;
        ui.words(label, {b.x, y, 96, step}, {13.5, 650}, text);
        ui.words(pct(value), {bar.right(), y, 50, step}, {12.5, 650}, soft, Side::Right);
        if (ui.slide(key, bar, value, -1., 1., .01).changed)
            edit([&](auto &state) { state.edit([&](auto &pose) { pose.set(lane, value); }); }, key);
        const auto reset = id("reset lane", lane);
        if (button(ui, reset, {b.right() - 26, y + (step - 24) / 2, 26, 24}, L"", false, Icon::Undo,
                   L"Reset " + wstring(label)) &&
            value)
            edit([&](auto &state) { state.edit([&](auto &pose) { pose.set(lane, 0.); }); });
        y += step;
    }
    const int selected = book.selected(), n = book.index();
    const bool middle = selected > 0 && selected + 1 < int(book.takes[n].frames.size());
    const double at = bottom + 5;
    if (middle && !playing) {
        const auto &keys = book.takes[n].frames;
        const double from = keys[selected - 1].at + .00016, to = keys[selected + 1].at - .00016;
        double phase = book.phase;
        ui.words(L"Pose time", {b.x, at, 82, 28}, {13, 700}, text);
        ui.words(pct(phase), {b.right() - 48, at, 48, 28}, {13, 600}, soft, Side::Right);
        const Id move = id("move pose");
        if (to > from &&
            ui.slide(move, {b.x + 82, at, b.w - 134, 28}, phase, from, to, .0002, 5).changed)
            edit(
                [&](auto &state) {
                    state.takes[n].frames[selected].at = phase;
                    state.phase = phase;
                },
                move);
    } else {
        const auto hint = n < 0 ? L"Move a slider to create your first pose."
                                : L"Choose a diamond on the timeline to edit a pose.";
        ui.words(hint, {b.x, at, b.w, 28}, ui.fitted(hint, {13, 550}, b.w, .78), soft);
    }
    ui.words(L"Easing", {b.x, at + 36, 78, 29}, {13, 700}, text);
    const int curve = std::max(0, book.sample().curve);
    bool live = ui.enabled;
    ui.enabled = live && book.phase < 1;
    const int interpolation = ui.segments(id("ease pose"), {b.x + 82, at + 36, b.w - 82, 29},
                                          {L"Smooth", L"Linear", L"Hold"}, curve);
    if (interpolation != curve && interpolation >= 0)
        edit([&](auto &state) { state.edit([&](auto &pose) { pose.curve = interpolation; }); });
    ui.enabled = live;
    const double w = (b.w - 8) / 2;
    if (button(ui, id("add pose"), {b.x, b.bottom() - 33, w, 33}, L"Add pose", true, Icon::Plus))
        edit([](auto &state) { state.add(); });
    ui.enabled = live && middle;
    if (button(ui, id("remove pose"), {b.x + w + 8, b.bottom() - 33, w, 33}, L"Remove pose", false,
               Icon::Minus))
        edit([](auto &state) { state.removeKey(); });
    ui.enabled = live;
}

void PoseEditor::timeline(Ui &ui, Box b) {
    const int n = book.index();
    const Id scrub = id("pose seek");
    const Box track{b.x, b.y + 10, b.w, 28};
    const double start = b.x + 12, width = b.w - 24;
    if (n >= 0) {
        const auto &frames = book.takes[n].frames;
        int nearest = -1;
        double distance = 10;
        for (int i = 0; i < int(frames.size()); ++i) {
            const double x = start + frames[i].at * width;
            const double d = std::abs(ui.in.at.x - x);
            if (d < distance)
                nearest = i, distance = d;
            const double y = b.y + 5, size = !playing && i == book.selected() ? 5.8 : 3.7;
            ui.shape({{x, y - size}, {x + size, y}, {x, y + size}, {x - size, y}}, ui.look.strong());
        }
        if (nearest >= 0 && ui.over({b.x, b.y - 5, b.w, 17}) && (ui.in.pressed & SCPrimary))
            seek(frames[nearest].at);
    }
    double next = book.phase;
    auto change = ui.slide(scrub, track, next, 0., 1., .001, 5);
    if (change.changed)
        seek(next);
    if (change.ended && n >= 0)
        for (const auto &key : book.takes[n].frames)
            if (std::abs(key.at - book.phase) * width < 3) {
                seek(key.at);
                break;
            }
    const auto skip = [&](bool forward) {
        double next = forward ? 1. : 0.;
        if (n >= 0)
            for (const auto &p : book.takes[n].frames) {
                if (forward && p.at > book.phase + .00005)
                    next = std::min(next, p.at);
                if (!forward && p.at < book.phase - .00005)
                    next = std::max(next, p.at);
            }
        seek(next);
    };
    double y = b.y + 42;
    if (button(ui, id("previous pose"), {b.x, y, 32, 32}, L"", false, Icon::Previous, L"Previous pose"))
        skip(false);
    if (button(ui, id("play pose"), {b.x + 38, y, 32, 32}, L"", true, playing ? Icon::Pause : Icon::Play,
               playing ? L"Pause" : L"Play")) {
        if (!playing && book.phase >= 1)
            book.phase = 0;
        playing = !playing;
        ui.again();
    }
    if (button(ui, id("next pose"), {b.x + 76, y, 32, 32}, L"", false, Icon::Next, L"Next pose"))
        skip(true);
    ui.words(pct(book.phase), {b.x + 110, y, b.w - 210, 32}, {13, 700}, ui.look.ink(), Side::Middle);
    if (button(ui, id("compare pose"), {b.right() - 100, y, 100, 32}, comparing ? L"Family" : L"Compare",
               comparing, Icon::None, L"Show the original family animation"))
        comparing = !comparing;
    const auto slider = [&](Id key, double dy, const wstring &label, double &v, double from, double to,
                            double step, const wstring &unit) {
        ui.words(label, {b.x, dy, 78, 28}, {13, 700}, ui.look.ink());
        ui.words(unit, {b.right() - 48, dy, 48, 28}, {13, 700}, ui.look.soft(), Side::Right);
        return ui.slide(key, {b.x + 78, dy, b.w - 128, 28}, v, from, to, step).changed;
    };
    slider(id("preview speed"), y + 40, L"Speed", speed, .25, 2., .05, number(speed) + L"×");
    double strength = n < 0 ? 1. : book.takes[n].strength.value_or(1.);
    const bool live = ui.enabled;
    ui.enabled = live && n >= 0;
    const Id key = id("pose strength");
    if (slider(key, y + 70, L"Strength", strength, 0., 1., .01, pct(strength)))
        edit([&](auto &state) { state.takes[n].strength = strength; }, key);
    ui.enabled = live;
}

void PoseEditor::preview(Ui &ui, Studio &studio, House &house, Box b) {
    const double dt = std::clamp(ui.now - last, 0., .08);
    last = ui.now;
    if (playing) {
        book.phase =
            std::fmod(book.phase + dt * speed / std::max(.01, double(sc_clip(book.slot).seconds)), 1.);
        ui.again(1 / 60.);
    }
    const auto title = wide(sc_model_clip(original->motion(), book.slot).title);
    if (menu(ui, id("pose action"), {b.x, b.y, b.w, 34}, title, L"Action to animate")) {
        vector<wstring> names;
        for (int i = 0; i < SCClipCount; ++i) {
            const bool used =
                std::any_of(book.takes.begin(), book.takes.end(), [&](auto &a) { return a.clip == i; });
            names.emplace_back((used ? L"◆  " : L"") + wide(sc_model_clip(original->motion(), i).title));
        }
        int i = house.audition(names);
        if (i >= 0 && i < SCClipCount)
            book.slot = i, comparing = false, seek(.42);
        ui.again();
    }
    const auto &pet = comparing ? original : dressed;
    const double side = std::min(b.w - 4, b.h - 196);
    const Box plate = Box::around({b.middle().x, b.middle().y - 56}, side, side);
    if (ui.over(plate) && (ui.in.pressed & SCPrimary) && !ui.caught())
        turning = true, xFrom = ui.in.at.x, yawFrom = yaw;
    if (turning) {
        yaw = yawFrom + 6.28318530718 * (ui.in.at.x - xFrom) / side;
        turning = (ui.in.held & SCPrimary) != 0;
        ui.again();
    } else
        ui.help(id("turn pose"), plate, L"Drag to turn the preview");
    scenery.paint(ui, Home::Fitting, plate, scene, {side * .5, side * .85}, side / 468, side * .18);
    framing.look(*pet, book.slot, yaw);
    SCPortrait p{};
    sc_model_portrait(pet->motion(), book.slot, book.phase, yaw, framing.scale * side * ui.k, &p);
    ui.lift();
    studio.draw(*pet, p, *ui.page, (plate.x + framing.middle.x * side) * ui.k,
                (plate.y + framing.middle.y * side) * ui.k, !pet->paleLine, true);
    ui.lower();
    if (!notice.empty())
        ui.words(notice, {b.x, b.bottom() - 163, b.w, 19}, ui.fitted(notice, {12, 650}, b.w, .65),
                 ui.look.ink(), Side::Middle);
    timeline(ui, {b.x, b.bottom() - 141, b.w, 141});
}

PoseEditor::Result PoseEditor::draw(Ui &ui, Studio &studio, House &house, Box all, vector<Box> &top) {
    if (incoming.valid()) {
        if (incoming.wait_for(std::chrono::seconds(0)) == std::future_status::ready) {
            try {
                const auto takes = incoming.get();
                edit([&](auto &state) { state.append(*takes); });
                if (error.empty())
                    notice = L"Imported " + std::to_wstring(takes->size()) +
                             L" · Open Saved takes for spares";
            } catch (const std::exception &e) {
                error = wide(e.what());
            }
        } else
            ui.again(.04);
    }
    Result outcome = Editing;
    const bool live = !rename;
    top.clear();
    adjusting = ui.isDown(adjusting) ? adjusting : 0;
    ui.enabled = live;
    ui.words(L"Animate", {24, 10, 145, 38}, {22, 800}, ui.look.ink());
    double x = all.w - 3 * Pages::buttonWide - 12;
    const auto command = [&](Id key, double width, const wchar_t *name, bool on = false,
                             Icon icon = Icon::None, const wstring &hint = {}) {
        x -= width;
        top.push_back({x, 10, width, 38});
        x -= 8;
        return button(ui, key, top.back(), name, on, icon, hint);
    };
    ui.enabled = live && !incoming.valid();
    if (command(id("apply poses"), 82, L"Apply", true))
        outcome = Apply;
    ui.enabled = live;
    if (command(id("cancel poses"), 82, L"Cancel") || (live && ui.take(VK_ESCAPE)))
        outcome = Cancel;
    ui.enabled = live && !incoming.valid();
    if (command(id("import clips"), 115, incoming.valid() ? L"Reading…" : L"Import clips"))
        house.pick(true);
    ui.enabled = live && !after.empty();
    if (command(id("redo pose"), 38, L"", false, Icon::Redo, L"Redo") ||
        (ui.enabled && ui.take('Y', true)))
        history(false);
    ui.enabled = live && !before.empty();
    if (command(id("undo pose"), 38, L"", false, Icon::Undo, L"Undo") ||
        (ui.enabled && ui.take('Z', true)))
        history(true);
    ui.enabled = live;
    const auto outer = ui.look;
    const double w = std::min(1060., all.w - 44), h = std::min(648., all.h - 84),
                 form = std::clamp(w * .54, 392., 512.);
    const double left = (all.w - w) / 2, y = 64 + (all.h - 84 - h) / 2;
    const Box card{left + w - form, y, form, h};
    ui.fill(card, outer.card(), 24);
    ui.look = outer.onCard();
    controls(ui, house, card.in(18, 15));
    ui.look = outer;
    preview(ui, studio, house, {left, y, w - form - 22, h});
    if (rename) {
        ui.enabled = true;
        auto b = ui.card(L"Rename take", all, 392, 180, rename, false);
        bool accept =
            ui.field(id("take name"), {b.x, b.y, b.w, 36}, proposed, L"Name", {15, 650}, 40).done;
        if (button(ui, id("cancel rename"), {b.right() - 180, b.bottom() - 34, 83, 34}, L"Cancel"))
            rename = false;
        accept |=
            button(ui, id("accept rename"), {b.right() - 90, b.bottom() - 34, 90, 34}, L"Rename", true);
        if (accept && rename && book.index() >= 0) {
            edit([&](auto &state) { state.takes[state.index()].name = proposed; });
            rename = !error.empty();
        }
        ui.look = outer;
    }
    if (!error.empty())
        house.issue(std::exchange(error, {}));
    return outcome;
}
} // namespace win
