#include "Pages.hpp"
#include "NewPets.hpp"
#include "PetFiles.hpp"

namespace win {
namespace {
wstring percent(double v) { return std::to_wstring(int(std::lround(v * 100))) + L"%"; }
wstring rate(double v) { return number(v) + L"×"; }
/// He stands so on show that his middle, tail and all, lies this far to the right of his paws.
constexpr double stance = .33;
constexpr double leastSize = 38, mostSize = 132;
} // namespace

// ---- One picture ----------------------------------------------------------------------------------------------
double Pages::height(Page p) {
    switch (p) {
    case Page::Cats: return 598;
    case Page::Play: return 620;
    case Page::Studio: return 636;
    case Page::Settings: return 616;
    }
    return 598;
}
CatRef Pages::cat() {
    const auto *file = prefs.file();
    if (file && !file->matches(current)) {
        // Until he is there the one before stays.
        if (const auto next = current ? file->fetch() : file->open())
            current = next;
        else if (file->opens())
            ui.again(.01);
    }
    if (current && file && current->name == file->name)
        current = forProfile(current, prefs.profile(), prefs.cat, prefs.modelDirectory);
    return current;
}
void Pages::changed() {
    house.changed();
    ui.again();
}
void Pages::turn(Page p) {
    if (page == p)
        return;
    page = p;
    tidy();
}
void Pages::leave() { tidy(); }
void Pages::tidy() {
    soundsPage.reset();
    movePad.reset();
    keyPage.reset();
    livingRoom.reset();
    pad.reset();
    stopRhythmDemo();
    rhythmOpen = confirmAudio = false;
    rhythmApp.clear();
    rhythmTaps = {};
    ui.keepPath = false;
    ui.path.clear();
    booth.reset();
    trickBadges.clear();
    badgePet = 0;
    lookName.clear();
    lookIssue.clear();
    lastLook.reset();
    lastStyle.reset();
    tool = Tool::Tricks;
    familyAnchor.reset();
    home.clear();
    closeLibrary();
    updatesOpen = help = programs = aiming = edging = zooming = editing = dragging = known = false;
    cursorSheet = 0;
    picker = {};
    topic = -1;
    accents.stop();
    previewBeat = -1;
    divider = {};
    split = .38;
    practice = L"Shadow is sleeping.";
    sightPage = 0;
    fromGames = pickingInstalled = false;
    gamesTab = 0;
    focusApp.clear();
    demoToy = SCRoamNone;
    spareDemo = -1;
    sparePreview.reset();
    followerPreview.reset();
    edgePreview.reset();
    dragged = -1;
    playVolume = effectsOpen = false;
    putAside();
    if (room)
        room->stop();
    // Whoever comes here next finds him as if he had just arrived.
    stage.reset();
    small.reset();
    ui.forget();
}
wstring Pages::wait(double v) {
    const int all = int(std::lround(v)), m = all / 60, s = all % 60;
    if (m == 0)
        return std::to_wstring(s) + L" sec";
    return s == 0 ? std::to_wstring(m) + L" min" : std::to_wstring(m) + L"m " + std::to_wstring(s) + L"s";
}
double Pages::draw(Studio::Canvas &c, double scale, double t, Where w, bool dark) {
    themeTargets = {};
    gripArea = shelfArea = {};
    toolCells = {};
    k = scale, now = t, where = w;
    // Consume a completed transfer before choosing the page to draw. In
    // particular there must be no empty frame between the library and Pets.
    if (browsing && !draft) {
        const bool busy = house.downloads->busy();
        const auto selected = house.downloads->poll();
        if (busy && !house.downloads->busy() && current && current->previousBody &&
            !PetSupply::shared().updateAvailable(current->name))
            changed();
        if (!selected.empty() && prefs.available(selected)) activate(selected);
        if (busy && !house.downloads->busy() && house.downloads->selecting()) {
            selectionTab = 3; // show every unfinished pet, including those hidden by a filter
            resettingLibrary = true;
        }
    }
    const auto who = cat();
    if (draft && (!who || w != Where::Window || page != Page::Cats || !isFor(prefs.cat)))
        putAside();
    // Another pet brings another colour, and the pages go over to it. Whoever he belongs to can have
    // chosen one.
    if (who) {
        const auto rgb = groundOf(*who);
        const Tone to = Look::readable({rgb[0], rgb[1], rgb[2]});
        if (!(to == eyeTo)) {
            eyeAt = eyeTo.r > 0 ? now : -10;
            eyeFrom = eye, eyeTo = to;
        }
    }
    const double u = ui.reduced ? 1 : std::clamp((now - eyeAt) / .3, 0., 1.);
    eye = mix(eyeFrom, eyeTo, u < .5 ? 2 * u * u : 1 - 2 * (1 - u) * (1 - u));
    ui.begin(c, scale, t, {eye, dark});
    if (ui.in.held || ui.in.pressed || ui.in.wheel || ui.in.movedAt >= 0 || ui.in.letter || ui.in.key)
        interactedAt = now;
    all = {0, 0, c.size.wide / k, c.size.high / k};
    if (const auto *file = prefs.file(); u < 1 || (who && file && who->name != file->name && file->opens()))
        ui.again(.005);
    ui.fill(all, ui.look.page());
    // Keep the surface behind the grid visible, but route this entire input
    // frame (including Escape, scrolling and clicks on page tabs) to the grid.
    const bool covered = choosingFamily();
    const auto input = covered ? std::exchange(ui.in, Input{}) : Input{};
    std::function<void()> after;
    if (draft)
        tailor();
    else {
        if (who)
            switch (page) {
            case Page::Cats: cats(); break;
            case Page::Play: play(); break;
            case Page::Studio: studioPage(); break;
            case Page::Settings: settings(); break;
            }
        if (removing.empty() && requested.empty()) names();
    }
    if (where == Where::Window)
        frame();
    if (where == Where::Panel && !browsing) {
        const double y = all.h - 18 - 46, each = (all.w - 36 - 10) / 2;
        ui.level = 2;
        pause({18, y, each, 46}, 46);
        ui.describe(id("quit"), {28 + each, y, each, 46}, house.preview ? L"Quit preview" : L"Quit");
        if (ui.press(id("quit"), {28 + each, y, each, 46}, Press::pale(46), L"Quit"))
            after = house.quit;
    }
    if (covered)
        ui.in = input;
    if (choosingFamily())
        familyPicker();
    fine = ui.end();
    if (soundsPage) chooseSound();
    const double rest = ui.wait;
    // The list of programs has pictures of its own drawn while it is open, so this one has to be
    // done first.
    if (std::exchange(choosing, false)) {
        const bool follow = pickingFollow();
        for (const auto &[exe, title] : house.programs()) {
            if (rhythmOpen) {
                if (musicTab) {
                    // A changed player never inherits permission from a
                    // game or a previous player at another path.
                    MusicPlayer chosen{exe, {title, demoBpm, false}};
                    if (!chosen.valid())
                        continue;
                    prefs.rhythm.player = std::move(chosen);
                    prefs.music = true;
                    confirmAudio = true;
                    rhythmTaps = {};
                    demoStart = demoRunning ? now : 0;
                    break;
                } else if (prefs.rhythm.add(exe, title)) {
                    rhythmApp = exe;
                    prefs.rhythm.rules.at(exe).bpm = demoBpm;
                    confirmAudio = true;
                    rhythmTaps = {};
                    demoStart = demoRunning ? now : 0;
                } else if (prefs.rhythm.rules.size() == RhythmGames::limit)
                    house.issue(L"Remove a game before adding another.");
            } else if (pad) {
                prefs.drawing.add(exe, title);
            } else if (follow) {
                prefs.follow(exe, title);
                focusApp = exe;
            } else
                (aiming ? prefs.sight.games : prefs.excluded)[exe] = title;
        }
        pickingInstalled = false;
        if (follow && prefs.followed.contains(focusApp)) {
            int index = 0;
            for (const auto &[id, rule] : prefs.followed)
                if (rule.name < prefs.followed.at(focusApp).name)
                    ++index;
            const double step = where == Where::Window ? 81. : 77.;
            ui.reveal(id("follow list"), step * index, step * (index + 1),
                      where == Where::Window ? 245. : 176.);
        }
        changed();
        return 0;
    }
    if (after)
        after();
    return rest;
}
void Pages::names() {
    static const wchar_t *const titles[] = {L"Pets", L"Play", L"Studio", L"Settings"};
    static constexpr Page shortcuts[]{Page::Cats, Page::Play, Page::Settings, Page::Studio};
    constexpr int many = std::size(titles);
    const Look before = ui.look;
    ui.level = 2;
    ui.enabled = true;
    if (prefs.playInverted && page == Page::Play)
        ui.look = ui.look.switched();
    static constexpr Icon icons[]{Icon::Paw, Icon::Ball, Icon::Sparkle, Icon::Cog};
    const bool panel = where == Where::Panel;
    // Mirror the Mac title bar for Windows. The caption buttons keep their normal hit areas.
    const Box group{panel ? 14. : 18., panel ? 10. : 7., panel ? all.w - 28 : 388., 42};
    ui.fill(group, ui.look.card(), 17);
    ui.edge(group, ui.look.ink(.09), .85, 17);
    vector<Box> boxes;
    const double left = group.x + 4, width = group.w - 8;
    const double portions[] = {0, .218, .434, .693, 1};
    for (int i = 0; i < many; ++i)
        boxes.push_back(
            {left + portions[i] * width, group.y + 4, (portions[i + 1] - portions[i]) * width, 34});
    top = boxes;
    const bool homeSettings = page == Page::Settings && !editing && !updatesOpen && !aiming &&
                              !edging && !pad && !rhythmOpen && !soundsPage && !keyPage && !movePad;
    if (!panel && homeSettings)
        top.push_back({all.w - 3 * buttonWide - 138, 8, 128, 40});
    if (homeSettings && !panel && all.w >= 850 && !draft) {
        const Box shortcut{group.right() + 10, 10, 150, 36};
        top.push_back(shortcut);
        ui.describe(id("sound shortcut"), shortcut, L"Sound library");
        if (ui.press(id("sound shortcut"), shortcut, Press::pill(10, 14.5), L"Sound library", Icon::Wave))
            openSounds();
    } else if (house.preview && !panel && all.w >= 850 && !(page == Page::Cats && browsing)) {
        const Box badge{group.right() + 11, 12, 145, 31};
        ui.words(L"Playroom preview", badge, {13, 750}, ui.look.soft(), Side::Middle);
    }
    const int was = int(page);
    const int next = ui.choice(
        id("pages"), boxes, was, [&](int i, const Box &b, bool chosen, double lit, bool focused) {
            const auto color = chosen ? ui.look.onStrong() : ui.look.ink();
            ui.fill(b, chosen ? ui.look.strong() : ui.look.ink(.083 * lit), 13);
            const Type font{panel ? 14. : 15., chosen ? 850 : 750};
            const double x = b.middle().x - (ui.wide(titles[i], font) + 22) / 2;
            ui.icon(icons[i], {x + 8, b.middle().y}, 17.5, color);
            ui.words(titles[i], {x + 22, b.y, 0, b.h}, font, color);
            if (focused)
                ui.focusRing(b, 13, 1);
            ui.describe(Ui::choiceKey(id("pages"), i), b, titles[i], Ui::Role::Tab, chosen, id("pages"));
        });
    for (int i = 0; i < many; i++)
        if (ui.take(UINT('1' + i), true))
            turn(shortcuts[i]);
    if (ui.take(VK_OEM_COMMA, true))
        turn(Page::Settings);
    // On the other pages it has a place of its own.
    if (where == Where::Window && page == Page::Play) {
        const double w = ui.widthOf(Press::strong(38), prefs.enabled ? L"Pause" : L"Resume", Icon::Pause);
        top.push_back({all.w - 3 * buttonWide - 14 - w, 9, w, 38});
        pause(top.back(), 38);
    }
    ui.look = before;
    if (next != was)
        turn(Page(next));
}
/// The three buttons of a window.
void Pages::frame() {
    static constexpr Icon icons[] = {Icon::Smaller, Icon::Larger, Icon::Close};
    const Look before = ui.look;
    if (prefs.playInverted && page == Page::Play)
        ui.look = ui.look.switched();
    for (int i = 0; i < 3; i++) {
        const Box b{all.w - (3 - i) * buttonWide, 0, buttonWide, buttonHigh};
        const bool lit = buttons.lit == i, down = lit && buttons.down == i, red = i == 2 && lit;
        if (lit)
            ui.fill(b, red ? Colour{.77f, .17f, .11f, down ? .8f : 1.f} : ui.look.ink(down ? .16 : .10));
        const Spot m = b.middle();
        ui.icon(i == 1 && buttons.large ? Icon::Restore : icons[i], {std::round(m.x * k) / k, std::round(m.y * k) / k}, 10,
                red ? Colour{1, 1, 1, 1} : ui.look.ink(buttons.active || lit ? 1 : .5));
    }
    ui.look = before;
}
void Pages::pause(const Box &b, double high, bool quiet) {
    const wstring who = prefs.called();
    auto style = quiet && prefs.enabled ? Press::pale(high) : Press::strong(high);
    if (quiet)
        style.size = 15.5;
    ui.describe(id("pause"), b, prefs.enabled ? L"Pause" : L"Resume");
    if (ui.press(id("pause"), b, style, prefs.enabled ? L"Pause" : L"Resume",
                 prefs.enabled ? Icon::Pause : Icon::Play,
                 house.preview   ? (prefs.enabled ? L"Pause the preview" : L"Resume the preview")
                 : prefs.enabled ? wstring(L"Gives you the normal arrow back")
                                 : who + L" comes back to the desktop")) {
        prefs.enabled = !prefs.enabled;
        changed();
    }
}

// ---- Who is on the desktop, large, and everyone else ---------------------------------------------------------
const wchar_t *Pages::petStatus() const {
    if (!house.preview)
        return house.status();
    if (!prefs.enabled)
        return L"Preview paused";
    if (where == Where::Panel)
        return L"In Playroom preview";
    constexpr const wchar_t *views[] = {L"In the sunroom", L"In the orchard", L"By the sea",
                                        L"In the mountains", L"By the pond"};
    return views[std::clamp(prefs.playScene, 0, int(std::size(views)) - 1)];
}

void Pages::cats() {
    if (browsing) {
        collection();
        return;
    }
    if (house.downloads->busy()) {
        house.downloads->stay();
        house.downloads->poll();
        ui.again(.12);
    }
    const auto family = prefs.family();
    const auto count = prefs.everyone(family).size();
    const bool window = where == Where::Window, twoRows = count > (window ? 11 : 6);
    // The same fixed anchor drives the rug, the standing pet and the gesture target.
    const bool stacked = window && all.h >= 736 && all.h >= .94 * all.w;
    const double zoom = !window   ? .50
                        : stacked ? std::min({2.45, (all.h - 335) / 490, all.w / 548})
                                  : std::clamp(std::min(all.w / 862, all.h / 541), .8, 3.);
    const double grown = stacked ? 1 : std::max(1., zoom / 1.25);
    const Spot m = !window   ? Spot{all.w / 2, 244}
                   : stacked ? Spot{all.w / 2, all.h / 2 - 22}
                             : Spot{all.w - 211 * zoom, all.h / 2 + 25 * zoom};
    const double diameter = window ? 432 * zoom : 192;
    const Box moon = Box::around(m, diameter, diameter);
    const double left = window ? 36 : 22;
    const double type = !window ? 43 : stacked ? std::min(76., all.w * .072) : 88 * zoom;
    const double words = (!window || stacked) ? all.w - 2 * left : moon.x - left - 6;
    double size = window ? 278 * zoom : 147;
    Spot paws{m.x - stance * size - (window ? (stacked ? 10 : 12) * zoom : 0),
              window ? m.y + 158 * zoom : 326};
    home.paint(ui, window && !stacked ? Home::Seat : Home::Panel, all, prefs.playScene, {m.x, paws.y},
               zoom);
    // Match the Mac's fixed framing across a complete wag, including a raised tail
    // during a catch. Keep the paws still throughout a gesture.
    struct RoomFor { double scale, reach; };
    static const std::map<wstring, RoomFor> roomFor{
        {L"Frankie", {.82, .935}}, {L"Pretzel", {.82, .935}},  {L"Schnitzel", {.82, .935}},
        {L"Brook", {.84, 1.02}},   {L"Kelp", {.84, 1.02}},     {L"Skipper", {.84, 1.02}},
        {L"Flynn", {.84, 1.02}},   {L"Onyx", {.84, 1.02}},     {L"Kodiak", {.84, 1.02}},
        {L"Noodle", {.79, 1.11}},  {L"Pearl", {.79, 1.11}},    {L"Churro", {.79, 1.11}},
        {L"Skye", {.91, .84}},     {L"Sunny", {.825, 1.04}},   {L"Pepper", {.87, .988}},
        {L"Miso", {.87, .988}},    {L"Dumpling", {.87, .988}}, {L"Pebble", {.87, .988}},
        {L"Mochi", {.91, .956}},   {L"Bruno", {.91, .956}},    {L"Chai", {.91, .956}},
        {L"Mango", {.91, .956}},   {L"Poppy", {.91, .956}},    {L"Atlas", {.91, .956}},
        {L"Ranger", {.825, 1.04}}, {L"Dash", {.825, 1.04}},    {L"Fifi", {.825, 1.04}},
        {L"Ember", {.85, 1.04}},   {L"Frost", {.85, 1.04}},    {L"Cinder", {.85, 1.04}},
        {L"Dune", {.805, 1.04}},   {L"Yuzu", {.94, .88}},      {L"Maple", {.94, .88}},
        {L"Cloud", {.85, .88}},    {L"Clover", {.85, .88}},    {L"Button", {.85, .88}},
        {L"Sage", {.85, 1.065}},   {L"Birch", {.85, 1.065}},   {L"Rowan", {.85, 1.065}},
        {L"Radar", {.805, 1.065}}, {L"Freckles", {.85, .88}},  {L"Truffle", {.85, .88}},
        {L"Thistle", {.85, .88}},  {L"Pip", {.92, .88}},       {L"Bandit", {.85, 1.065}},
        {L"Nutmeg", {.85, 1.065}}, {L"Ash", {.85, 1.065}},     {L"Jun", {.805, 1.16}},
        {L"Cedar", {.805, 1.16}},  {L"Saffron", {.805, 1.16}}, {L"Hazel", {.80, 1.10}},
        {L"Pecan", {.80, 1.10}},   {L"Soot", {.80, 1.10}},     {L"Stripe", {.80, 1.10}},
        {L"Petal", {.80, 1.10}},   {L"Mallow", {.80, 1.10}},   {L"Timber", {.89, 1.09}},
        {L"Tundra", {.89, 1.09}},  {L"Nova", {.89, 1.09}},     {L"Reed", {.89, 1.09}},
        {L"Ripple", {.89, 1.09}},  {L"Marsh", {.89, 1.09}},    {L"Dusk", {.89, 1.09}},
        {L"Taffy", {.89, 1.09}},   {L"Smudge", {.89, 1.09}},   {L"Sorrel", {.89, 1.09}},
        {L"Russet", {.89, 1.09}},  {L"Copper", {.89, 1.09}},   {L"Brie", {.89, 1.09}},
        {L"Comet", {.89, 1.09}},   {L"Auburn", {.89, 1.09}},   {L"Velvet", {.89, 1.09}},
        {L"Olive", {.89, 1.09}},   {L"Moss", {1., 1.09}},      {L"Pesto", {1., 1.09}},
        {L"Honey", {1., 1.09}},    {L"Berry", {1., 1.09}},     {L"Bjorn", {1., 1.09}},
        {L"Nibbles", {1., 1.09}},  {L"Sesame", {1., 1.09}},    {L"Boba", {1., 1.09}},
        {L"Crumble", {1., 1.09}},  {L"Fudge", {1., 1.09}},     {L"Wisp", {1., 1.09}},
        {L"Oat", {.94, 1.08}}, {L"Clove", {.94, 1.08}},
        {L"Nimbus", {.80, 1.10}}, {L"Lilac", {.80, 1.10}},
        {L"Burr", {.92, 1.08}}, {L"Posy", {.92, 1.08}},
        {L"Lotus", {.87, 1.09}}, {L"Kiwi", {.89, 1.09}}, {L"Shelly", {1., 1.09}},
        {L"Biscuit", {.91, .84}}};
    const auto &base = prefs.base(prefs.cat);
    const auto it = roomFor.find(base);
    const auto framing = it == roomFor.end() ? RoomFor{1., (newIn050(base) || newIn051(base)) ? 1.09 : .88} : it->second;
    const Finish &worn = prefs.profile().finish;
    const bool wideTail = worn.tail == Finish::Plume || worn.tail == Finish::Brush;
    double fits = prefs.profile().fit ? .72 : framing.scale;
    if (wideTail) {
        fits = std::min(fits, .86);
        if (moon.right() > all.w)
            paws.x -= size * .064;
    }
    if (const auto *style = prefs.profile().movement || prefs.profile().fit ? nullptr : worn.silhouette())
        fits = std::min(fits, style->room());
    else if (worn.tall())
        fits = std::min(fits, .96);
    const double less = size * (1 - fits);
    size -= less;
    const double rightmost = all.w - 10 * grown - (framing.reach + (wideTail ? .041 : 0)) * size;
    paws = {std::min(paws.x + less * .145, rightmost), paws.y - less * .18};
    // A tall window has a separate name and action row above the centered stage.
    const double controls = stacked ? 384 : words;
    const double nameWidth = !window ? words - 54 : stacked ? words - controls - 16 : words;
    const Type big{type, 850, -.028 * type}, second{window ? 18 * grown : 15, 650};
    const double a = type * 1.16, b = window ? 24 * grown : 20, gap = 24 * grown;
    const double top_ = !window   ? 53 + (84 - a - b) * .5
                        : stacked ? 53 + (108 - a - b) * .5
                                  : std::max(head + 3., (all.h * .788 - a - b - gap - 44) / 2);
    const auto *file = prefs.file();
    const auto *style = prefs.profile().finish.design(prefs.profile().base);
    const wstring name = prefs.called();
    const wstring kind = prefs.profile().fit ? L"Moves like " + speciesInfo(prefs.movement()).withArticle()
                          : style ? style->title
                          : prefs.profile().isMade() ? wstring(L"Custom ") + appearanceNoun(base, speciesInfo(family).noun)
                          : file ? file->breed : L"";
    const wstring status = stage && stage->isPetted() && prefs.enabled
                               ? wstring(speciesInfo(prefs.movement()).affection)
                               : (kind.empty() ? L"" : kind + L"  ·  ") + petStatus();
    const double inset = window ? 6 : 3;
    ui.words(name, {left - 2, top_ + .018 * type, nameWidth, a}, ui.fitted(name, big, nameWidth, .12),
             ui.look.dark ? ui.look.strong() : ui.look.ink());
    ui.words(status, {left - 2 + inset, top_ + a, nameWidth - inset, b},
             ui.fitted(status, second, nameWidth - inset, .5), ui.look.ink());
    if (!stage)
        stage = std::make_unique<Performer>(studio);
    // He can be stroked, and with the keyboard there is a pat for him.
    ui.describe(id("pat"), Performer::body({size, paws}).shared(all), L"Pet " + name);
    if (ui.hit(id("pat"), {}) && prefs.enabled)
        stage->pat();
    if (ui.focus(id("pat")))
        ui.ring(moon.middle(), moon.w / 2 - 6, ui.look.ink(), 2.5);
    stage->show(ui, all, {size, paws, !prefs.enabled, false, true}, company(), voice);
    const wstring what = L"Customize " + name;
    const Box edit = window ? Box{stacked ? all.w - left - controls : left + 2,
                                  stacked ? 85. : top_ + a + b + gap, controls < 374 ? 104. : 137., 44}
                            : Box::around({all.w - 43, 96}, 42, 42);
    auto customize = window ? (prefs.enabled ? Press::strong(44) : Press::pale(44)) : Press::disc(42);
    if (ui.press(id("customize"), edit, customize, window ? L"Customize" : L"",
                 window && controls < 374 ? Icon::None : Icon::Sliders, what))
        house.customize(false);
    ui.describe(id("customize"), edit, what);
    if (window) {
        const double slot = controls < 374 ? 36 : 40, gutter = controls < 374 ? 6 : 7;
        const Box toggle{edit.right() + gutter, edit.y, controls < 374 ? 88. : 95., edit.h};
        pause(toggle, 44, true);
        const Box take{toggle.right() + gutter, toggle.middle().y - slot / 2, slot, slot};
        if (ui.press(id("import pet"), take, Press::disc(slot), L"", Icon::Import,
                     L"Import a Shadow pet, GLB or OBJ (Ctrl+O)") &&
            !importing)
            house.petFile(false);
        ui.describe(id("import pet"), take, importing ? L"Opening pet" : L"Import pet");
        petActions(take.moved(slot + gutter, 0), take.moved(2 * (slot + gutter), 0));
    } else {
        petActions({18, 166, 35, 35}, {all.w - 53, 166, 35, 35});
    }
    const bool centered = !window || stacked;
    const double room_ = !window   ? all.w - 36
                         : stacked ? std::min(740., words)
                                   : std::min(554 * grown, words + 8);
    const double width = std::min(window ? std::clamp(words, 300., 399.) : 344., room_);
    const double y = window ? all.h - (stacked && twoRows ? 76 : 62 * grown) : 474;
    const double buttonY = window ? y - (twoRows ? (stacked ? 96 : 82) : 72) * grown : 389;
    const double between = window       ? (count < 6     ? 9
                                           : all.w < 818 ? 4.
                                                         : 5.5) *
                                              grown
                           : count > 16 ? 3
                           : count > 12 ? 4
                                        : 7;
    kinds({centered ? (all.w - width) / 2 : left, buttonY - 20, width, 40});
    // The full 21-dog family fits the compact rail in two rows. Larger
    // collections still scroll, leaving the plus button fixed.
    const double smallest = !window && count == 21 ? 25.5 : window || twoRows ? 28. : 43.;
    faces({centered ? (all.w - room_) / 2 : left, y, room_, 0}, smallest,
          (twoRows ? (stacked  ? 51.
                      : window ? 39.
                               : 43.)
                   : 58.) *
              grown,
          between, twoRows);
}
/// His face, as he was painted or in his own colours.
const Art &Pages::face(const wstring &id) {
    const auto &own = prefs.profile(id).face;
    const auto *file = prefs.file(id);
    return portrait(id, !own.empty() ? Resource{own.data(), own.size()} : file ? file->face : Resource{});
}
const Art &Pages::portrait(const wstring &as, const Resource &picture) {
    auto &art = portraits[as];
    if (art)
        return art;
    int w = 0, h = 0;
    if (!picture)
        return art;
    if (auto px = decode(picture, w, h); !px.empty()) {
        // Only what lies inside of the round is kept.
        const double r = .5 / .84 * w, cy = h * (.5 - .08 / .84);
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                const double in = std::clamp(r - std::hypot(x + .5 - w / 2., y + .5 - cy) + .5, 0., 1.);
                for (int c = 0; c < 4; c++)
                    px[size_t(y * w + x) * 4 + c] = uint8_t(std::lround(px[size_t(y * w + x) * 4 + c] * in));
            }
        art = ui.art(px.data(), w, h, w * 4, w / 48., .5, .5);
    }
    return art;
}
/// Everyone of this kind, and behind them a way to make another one. With more of them than there
/// is room for, the row scrolls.
void Pages::faces(const Box &whole, double least, double most, double gap, bool twoRows) {
    const auto family = prefs.family();
    const auto pets = prefs.everyone(family);
    const int n = int(pets.size()), columns = twoRows ? (n + 1) / 2 : n, more = 1;
    if (n < 1)
        return;
    double side = (whole.w + gap) / (columns + more) - gap;
    const bool rolls = side < least - .001;
    // If they can't all be seen, the last one is cut in half, so that it is plain there are more.
    if (rolls)
        side = (whole.w + gap / 2) / (std::floor((whole.w + gap / 2) / (least + gap) - .5 - more) + .5 + more) - gap;
    side = std::min(side, most);
    const double length = columns * (side + gap) - gap, high = twoRows ? 2 * side + gap : side, extra = more * (side + gap);
    const Box row{(where == Where::Panel || (all.h >= 736 && all.h >= .94 * all.w)) && !rolls
                      ? whole.x + (whole.w - length - extra) / 2
                      : whole.x,
                  whole.y, rolls ? whole.w - extra : length, 0};
    constexpr double edge = 6; // for the ring of the chosen one
    double x = row.x;
    int chosen = -1;
    for (int i = 0; i < n; i++)
        if (pets[size_t(i)] == prefs.cat)
            chosen = i;
    const Box view{row.x - edge, row.y - high / 2 - edge, row.w + 2 * edge, high + 2 * edge};
    if (rolls) {
        if (!known && chosen >= 0) {
            const double at = edge + chosen % columns * (side + gap);
            ui.reveal(id("faces"), at, at + side, view.w, true);
        }
        known = true;
        x -= ui.scroll(id("faces"), view, length + 2 * edge, true);
        ui.clip(view);
    }
    vector<Box> boxes;
    vector<wstring> words;
    for (int i = 0; i < n; i++) {
        const double less = i >= columns ? (2 * columns - n) * (side + gap) / 2 : 0; // the second row stands in the middle, too
        boxes.push_back({x + less + i % columns * (side + gap), row.y - high / 2 + i / columns * (side + gap), side, side});
        words.push_back(prefs.label(pets[size_t(i)]));
    }
    const int next = ui.choice(id("cats"), boxes, chosen, [&](int i, const Box &b, bool on, double lit, bool focused) {
        const auto &pet = pets[size_t(i)];
        ui.describe(Ui::choiceKey(id("cats"), i), b, prefs.label(pet), Ui::Role::Option, on, id("cats"));
        const Spot m = b.middle();
        const auto page_ = prefs.profile(pet).pageDye();
        const auto *file = prefs.file(pet);
        const auto rgb = page_ ? Finish::rgb(*page_) : file->eye;
        ui.disc(m, side / 2, on ? ui.look.pale() : with(Look::readable({rgb[0], rgb[1], rgb[2]})));
        if (const auto &art = face(pet))
            ui.place(art, {m.x, m.y + side * .08}, side * .84 / art.w);
        else
            ui.icon(Icon::Paw, m, side * .5, with(Look::soot));
        if (on)
            ui.ring(m, side / 2, ui.look.strong(), 3.5);
        else
            ui.ring(m, side / 2, ui.look.ink(mix(ui.look.dark ? 0 : .10, .75, lit)), mix(1., 2.5, lit));
        if (focused)
            ui.focusRing(b, side / 2, .5);
    }, words, twoRows ? columns : 0);
    if (rolls)
        ui.unclip();
    if (more) {
        const Box b{row.right() + gap, row.y - side / 2, side, side};
        const Id one = id("create");
        ui.describe(one, b, L"Create " + speciesInfo(family).withArticle());
        const bool fired = ui.hit(one, b);
        const double lit = ui.lit(one, ui.over(b));
        ui.disc(b.middle(), side / 2, mix(ui.look.pale(), ui.look.paleLit(), lit));
        ui.dashes(b.middle(), side / 2, ui.look.ink(mix(.42, .75, lit)), 1.5, 4, 3);
        ui.icon(Icon::Plus, b.middle(), side * .42, ui.look.ink());
        if (ui.focus(one))
            ui.focusRing(b, side / 2, .5);
        ui.help(one, b, L"Create " + speciesInfo(family).withArticle());
        if (fired)
            house.customize(true);
    }
    if (next != chosen && next >= 0) {
        prefs.choose(pets[size_t(next)]);
        if (rolls) {
            const double at = edge + next % columns * (side + gap);
            ui.reveal(id("faces"), at, at + side, view.w, true);
        }
        changed();
    }
}

// ---- Play ------------------------------------------------------------------------------------------------------------
/// On anything that lies over the room neither he nor the dot would be seen, so there the pointer
/// has to do without him.
int Pages::pointerMode() const {
    const bool atHead = ui.in.inside && ui.in.at.y < head;
    return atHead || help || prefs.pointerTheme.enabled ? 0 : prefs.mode();
}
void Pages::tell(const wstring &s) {
    note("in the room: %s", narrow(s).c_str());
    said = s;
    saidAt = now;
}
void Pages::howTo() {
    const bool window = where == Where::Window, dog = prefs.isDog();
    const wstring who = prefs.called();
    struct Idea {
        Icon icon;
        const wchar_t *name;
        wstring words;
    };
    const Idea ideas[] = {
        {Icon::Hand, dog ? L"Play fetch" : L"Toss the yarn",
         dog ? L"Drag the ball and let go with a flick. Keep still while " + who + L" brings it back."
             : L"Grab the yarn, throw it and wait. A click beside the ball bats it away."},
        {Icon::Paw, L"Play together",
         wstring(L"Click for a paw. Wiggle gently for a ") + speciesInfo(prefs.movement()).greeting +
             L", shake faster for a tumble, or scroll to roll over."},
        {Icon::Sparkle, L"Toys and games",
         L"Wind the mouse or drag a toy. Use 1–3 for bells and stars, R to repeat a tune "
         L"and arrows to deliver mail. Esc leaves a game."}};
    ui.enabled = true;
    const Box area{14, head + 2, all.w - 28, all.h - head - 2 - (window ? 14 : foot + 6)};
    const Type title{16, 700}, small_{14, 500};
    const double wide = window ? 452 : 352, inner = wide - 40 - 36;
    double high = 10 + 2 * 18;
    for (const auto &i : ideas)
        high += 22 + 3 + ui.high(i.words, small_, inner);
    const Box in = ui.card(L"Playing with " + who, area, wide, high + 82, help);
    double y = in.y + 5;
    for (const auto &i : ideas) {
        ui.icon(i.icon, {in.x + 12, y + 11}, 21, ui.look.ink());
        ui.words(i.name, {in.x + 36, y, inner, 22}, title, ui.look.ink());
        const double h = ui.high(i.words, small_, inner);
        ui.paragraph(i.words, {in.x + 36, y + 25, inner, h}, small_, ui.look.ink(.84));
        y += 25 + h + 18;
    }
    ui.level = 0;
}

// ---- Settings ------------------------------------------------------------------------------------------------------------
void Pages::settings() {
    if (movePad)
        return moveSettings();
    if (soundsPage)
        return soundSettings();
    if (keyPage)
        return keySettings();
    if (rhythmOpen)
        return rhythmSettings();
    if (pad)
        return drawingTools();
    if (where == Where::Window && (editing || updatesOpen)) {
        const double margin = (all.w - (updatesOpen ? 642. : 516.)) * .5;
        if (margin >= 92)
            home.paint(ui, Home::Wall, all, prefs.playScene, {margin, 0});
    }
    if (updatesOpen)
        return updatePage();
    if (editing)
        return editDot();
    if (aiming)
        return sightPage < 0 ? gameModes() : editSight();
    if (edging)
        return editEdges();
    const Look outer = ui.look;
    ui.enabled = !programs && !effectsOpen;
    controlRoom();
    ui.look = outer;
    if (programs)
        programCard();
    if (effectsOpen) {
        ui.enabled = true;
        const Box area{12, head + 2, all.w - 24, all.h - head - (where == Where::Window ? 14 : foot + 8)};
        const auto b = ui.card(L"Effects volume", area, 396, 188, effectsOpen);
        const auto percentNow = percent(prefs.effectsVolume);
        ui.words(percentNow, {b.right()-52, b.y+2, 52, 30}, {15, 700}, ui.look.ink(), Side::Right);
        const Box slider{b.x, b.y+2, b.w-58, 30};
        const auto change = ui.slide(id("effects volume"), slider, prefs.effectsVolume, 0, 1, .01, 5);
        if (change.ended) changed();
        if (change.changed && prefs.sound) voice.level(prefs.effectsVolume);
        const Box toggle{b.x, b.y + 46, b.w, 40};
        ui.describe(id("effect audio"), toggle, L"Sounds in Play and on the desktop", Ui::Role::Check,
                    prefs.sound);
        if (ui.tile(id("effect audio"), toggle, L"Sounds in Play and on the desktop", prefs.sound,
                    L"Turn pet voices and sound effects on or off")) {
            if (!prefs.sound)
                voice.quiet();
            changed();
        }
        ui.level = 0;
    }
    ui.look = outer;
}
/// How he and the pointer go together.
void Pages::pointers(const Box &b) {
    static const wchar_t *const names_[] = {L"Pet cursor", L"Pinned", L"Beside arrow", L"Cursor only"};
    static const wstring what = L"With the pet cursor a small gold dot takes the place of the arrow and marks where you click, and your pet keeps close to it with a little give. "
                                L"Pinned keeps the pet at the dot. Beside arrow keeps the Windows arrow. "
                                L"Cursor only uses a themed pointer and hides the desktop pet.";
    ui.fill(b, ui.look.pale(), 18);
    vector<Box> boxes;
    const double w = (b.w - 8) / 4;
    for (int i = 0; i < 4; i++)
        boxes.push_back({b.x + 4 + i * w, b.y + 4, w, b.h - 8});
    const int now_ = prefs.pointerTheme.enabled ? 3 : prefs.cursorOnly ? prefs.pinned ? 1 : 0 : 2;
    const int next = ui.choice(id("pointer"), boxes, now_, [&](int i, const Box &at, bool chosen, double lit, bool focused) {
        Colour ground = chosen ? ui.look.strong() : ui.look.pale();
        ground.a *= float(chosen ? 1 : lit);
        ui.fill(at, ground, 13);
        ui.describe(Ui::choiceKey(id("pointer"), i), at, names_[i], Ui::Role::Option, chosen,
                    id("pointer"));
        const wstring label = i == 2 && at.w < 88 ? L"Beside" : names_[i];
        ui.words(label, at, ui.fitted(label, {14, chosen ? 800 : 650}, at.w - 7, .72),
                 chosen ? ui.look.onStrong() : ui.look.ink(), Side::Middle);
        if (focused)
            ui.focusRing(at, 15, 1.5);
    });
    ui.help(id("pointer"), b, what);
    if (next != now_) {
        prefs.cursorChoice(next == 3 ? 3 : next == 0 ? 2 : next == 1 ? 1 : 0);
        changed();
    }
}
void Pages::motion(double x, double &y, double w, double h, double gap) {
    Motion m = prefs.motion();
    const wstring who = prefs.called();
    bool any = ui.bar(id("size"), {x, y, w, h}, L"Pet size", petSize.label(prefs.size), prefs.size,
                      leastSize, mostSize, 2),
         other = false;
    y += h + gap;
    other |= ui.bar(id("speed"), {x, y, w, h}, L"Animation speed", rate(m.speed), m.speed, .5, 2, .05);
    y += h + gap;
    other |= ui.bar(id("sense"), {x, y, w, h}, L"Mouse sensitivity", percent(m.sensitivity), m.sensitivity, .45, 2.25, .05);
    y += h + gap;
    other |= ui.bar(id("sit"), {x, y, w, h}, L"Sit after", std::to_wstring(int(m.sit)) + L" sec", m.sit, 1, 60, 1, L"How long " + who + L" stands after the mouse stops.");
    y += h + gap;
    other |= ui.bar(id("sleep"), {x, y, w, h}, L"Sleep after", wait(m.sleep), m.sleep, Motion::soonest(m.sit), Motion::latest, 5,
                    L"Total time from the last mouse movement until sleep, including the time spent standing.");
    y += h + gap;
    if (other)
        prefs.motion(m);
    if (any || other)
        changed();
}
/// The programs he leaves the pointer to.
void Pages::programCard() {
    ui.enabled = true;
    static const wstring about = L"Your pet steps aside whenever one of these apps is in front. Exclusions take priority over every game setting.";
    const Box area{14, head + 2, all.w - 28, all.h - head - 2 - (where == Where::Window ? 14 : foot + 6)};
    const Type t{14, 500};
    const double wide = where == Where::Window ? 420 : 352, words = ui.high(about, t, wide - 40), high = words + 14 + 170 + 14 + 40;
    const Box in = ui.card(L"Make way in apps", area, wide, high + 82, programs);
    ui.paragraph(about, {in.x, in.y, in.w, words}, t, ui.look.ink(.85));
    const Box view{in.x, in.y + words + 14, in.w, 170};
    if (prefs.excluded.empty())
        ui.words(L"No apps added", view, {15, 600}, ui.look.ink(.75), Side::Middle);
    vector<std::pair<wstring, wstring>> rows(prefs.excluded.begin(), prefs.excluded.end());
    std::sort(rows.begin(), rows.end(), [](const auto &a, const auto &b) { return CompareStringOrdinal(a.second.c_str(), -1, b.second.c_str(), -1, TRUE) == CSTR_LESS_THAN; });
    ui.clip(view);
    double y = view.y - ui.scroll(id("programs list"), view, double(rows.size()) * 44 - 6);
    int n = 0;
    for (const auto &[exe, title] : rows) {
        const Box b{view.x, y, view.w, 38};
        y += 44;
        n++;
        if (b.bottom() < view.y || b.y > view.bottom())
            continue;
        ui.fill(b, ui.look.pale(), 13);
        ui.words(title, {b.x + 14, b.y, b.w - 60, 38}, ui.fitted(title, {15, 600}, b.w - 60, .7), ui.look.ink());
        if (ui.press(id("remove", n), {b.right() - 6 - 28, b.y + 5, 28, 28}, Press::bare(28, 12), L"", Icon::Minus, L"Remove")) {
            prefs.excluded.erase(exe);
            changed();
        }
    }
    ui.unclip();
    const Press add = Press::strong(40);
    if (ui.press(id("add"), {in.x, view.bottom() + 14, ui.widthOf(add, L"Add app…"), 40}, add, L"Add app…"))
        choosing = true;
    ui.level = 0;
}
} // namespace win
