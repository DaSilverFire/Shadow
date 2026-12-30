#include "Pages.hpp"
#include "SoundLibrary.hpp"
#include <cwctype>
#include <thread>

namespace win {
namespace {
using sounds::Cue;
using sounds::Row;
constexpr Icon groups[] = {Icon::Wave, Icon::Paw, Icon::Sparkle, Icon::Ball, Icon::Gamepad};
wstring percent(double value) { return std::to_wstring(std::lround(value * 100)) + L"%"; }
wstring category(int g, SCSpecies species) {
    static const wchar_t *const titles[] = {L"", L"Movement", L"Reactions", L"Toys & play", L"Game cues"};
    if (g) return titles[g];
    wstring name = speciesInfo(species).noun;
    name.front() = wchar_t(std::towupper(name.front()));
    return name + L" voice";
}
wstring folded(wstring s) {
    for (auto &c : s) c = wchar_t(std::towlower(c));
    return s;
}
wstring fit(Ui &ui, wstring text, Type type, double width) {
    if (ui.wide(text, type) <= width) return text;
    size_t lo = 0, hi = text.size();
    while (lo + 1 < hi) {
        const auto n = (lo + hi) / 2;
        if (ui.wide(text.substr(0, n) + L"…", type) <= width) lo = n;
        else hi = n;
    }
    if (lo && IS_HIGH_SURROGATE(text[lo - 1])) --lo;
    return text.substr(0, lo) + L"…";
}
struct ImportJob {
    std::atomic<bool> done{false};
    sounds::Samples samples;
    wstring title, problem, owner;
    Cue key;
    uint64_t revision = 0;
    double deadline = 0;
};
// A slow system codec must never prevent a user from importing PCM.
// At most one bounded worker of each kind may run at a time.
std::atomic<bool> decoding[2]{};
} // namespace

class SoundPage {
  public:
    sounds::Library &library;
    SCSpecies species;
    vector<Row> rows;
    wstring idPet, query, info;
    int choice = 0, drag = -1;
    bool local = false, browse = false, playing = false, wantFile = false;
    double began = 0, ends = 0;
    std::shared_ptr<ImportJob> job;
    std::shared_ptr<const Voice::Sound> clip;
    Cue cachedKey;
    std::string cachedFile;
    bool missing = false;
    std::array<float, 96> heights{};

    SoundPage(sounds::Library &lib, const Prefs &p)
        : library(lib), species(p.movement()), rows(sounds::choices(species)), idPet(p.cat) {}
    ~SoundPage() { stop(); }
    void stop() {
        if (playing) Voice::stopPreview();
        playing = false;
    }
    wstring owner() const { return local ? idPet : wstring{}; }
    Cue key() const { return rows[choice].key; }
    void select(int index) {
        stop();
        drag = -1;
        choice = index;
        browse = false;
        info.clear();
    }
    template <class Body> void attempt(Body body) {
        try {
            body();
            info.clear();
        } catch (const std::exception &) {
            info = L"Couldn’t save. Check free space or reopen Shadow.";
        }
    }
    void load(const wstring &path) {
        if (path.empty()) return;
        auto next = std::make_shared<ImportJob>();
        next->key = key();
        next->owner = owner();
        next->revision = library.revision();
        const auto dot = path.find_last_of(L'.');
        const auto ext = dot == wstring::npos ? wstring{} : folded(path.substr(dot));
        const int codec = ext == L".mp3" || ext == L".m4a" || ext == L".flac";
        next->deadline = win::now() + 20;
        if (decoding[codec].exchange(true)) {
            info = L"Finishing the last import. Try again in a moment.";
            return;
        }
        try {
            // Closing the page drops the job. Only the owning page can
            // commit the result, and only for the originally selected row.
            std::thread([work = next, path, codec] {
                try {
                    work->title = path.substr(path.find_last_of(L"\\/") + 1);
                    work->samples = sounds::importFile(path);
                } catch (const std::exception &e) {
                    work->problem = wide(e.what());
                }
                decoding[codec] = false;
                work->done = true;
            }).detach();
            job = next;
            info.clear();
        } catch (...) {
            decoding[codec] = false;
            info = L"Couldn’t start the audio import.";
        }
    }
    void poll(Ui &ui) {
        if (!job) return;
        if (!job->done) {
            if (win::now() >= job->deadline) {
                job.reset();
                info = L"That decoder took too long. Try a PCM WAV.";
                ui.again();
                return;
            }
            ui.again(.04);
            return;
        }
        auto result = std::exchange(job, {});
        if (!result->problem.empty()) info = result->problem;
        else if (result->key != key() || result->owner != owner() || result->revision != library.revision())
            info = L"Selection changed. Choose your file again.";
        else {
            attempt([&] { library.replace(owner(), key(), result->samples, result->title); });
            clip.reset();
        }
        ui.again();
    }
    void prepare(const Cat &cat, double speed, const sounds::Setting &setting) {
        if (clip && cachedKey == key() && cachedFile == setting.clip) return;
        cachedKey = key();
        cachedFile = setting.clip;
        missing = false;
        auto sound = std::make_shared<Voice::Sound>();
        if (!cachedFile.empty()) {
            const auto entry = library.playback(owner(), key(), true);
            if (entry.custom) sound->samples = *entry.custom;
            else missing = true;
        }
        if (sound->samples.empty()) {
            if (key().isVoice())
                *sound = Voice::sample(cat, key().call(), speed, Foley::bank());
            else
                sound->samples = Foley::sample(key().noise(), 0, Foley::bank());
        }
        heights.fill(0);
        const auto &pcm = sound->samples;
        for (size_t i = 0; i < pcm.size(); ++i) {
            auto &v = heights[i * heights.size() / pcm.size()];
            v = std::max(v, float(std::abs(int(pcm[i]))));
        }
        const auto peak = std::max(1.f, *std::max_element(heights.begin(), heights.end()));
        for (auto &v : heights) v = std::sqrt(v / peak);
        clip = std::move(sound);
    }
    void list(Ui &ui, Box area, bool compact) {
        const Box search{area.x, area.y, area.w, 35};
        const Id scroll = id("cue list"), field = id("find sound");
        ui.describe(field, search, L"Search sounds", Ui::Role::Edit);
        if (ui.field(field, search, query, L"Search sounds", {14, 650}, 60, true).changed)
            ui.jump(scroll, 0);
        const Box view{area.x, search.bottom() + 7, area.w, area.bottom() - search.bottom() - 7};
        struct Item { int index; double top; bool heading; };
        const wstring term = folded(query);
        vector<Item> filtered;
        int prev = -1, selected = -1;
        double height = 0;
        constexpr double rowH = 38, labelH = 26;
        const auto scope = owner();
        for (int i = 0; i < int(rows.size()); ++i) {
            const auto &r = rows[i];
            const auto group = category(r.group, species);
            if (!term.empty() && folded(group + L" " + r.title + L" " + library.resolved(scope, r.key).name).find(term) == wstring::npos)
                continue;
            if (i == choice) selected = int(filtered.size());
            if (r.group != prev) height += labelH;
            filtered.push_back({i, height, r.group != prev});
            height += rowH;
            prev = r.group;
        }
        if (filtered.empty()) {
            ui.words(L"No matching sounds", view, {15, 700}, ui.look.soft(), Side::Middle);
            return;
        }
        int step = 0;
        if (ui.take(VK_NEXT)) step = std::max(1, int(view.h / rowH) - 1);
        else if (ui.take(VK_PRIOR)) step = -std::max(1, int(view.h / rowH) - 1);
        else if (!ui.selected(id("sound master")) && !ui.selected(id("cue volume"))) {
            if (ui.take(VK_DOWN)) step = 1;
            if (ui.take(VK_UP)) step = -1;
        }
        if (step) {
            const auto &item = filtered[std::clamp(selected + step, 0, int(filtered.size()) - 1)];
            select(item.index);
            browse = compact;
            ui.focusKey(id("cue", key().id));
            ui.reveal(scroll, item.top - (item.heading ? labelH : 0), item.top + rowH, view.h);
        }
        const double offset = ui.scroll(scroll, view, height);
        const auto look = ui.look;
        ui.clip(view);
        for (const auto &item : filtered) {
            const auto &r = rows[item.index];
            const bool selectedRow = choice == item.index;
            const double y = view.y + item.top - offset;
            const Box b{view.x + 1, y + 1, view.w - 9, rowH - 2};
            const Id action = id("cue", r.key.id);
            if (item.heading && y > view.y && y - labelH < view.bottom()) {
                ui.icon(groups[r.group], {view.x + 14, y - labelH * .5}, 15, look.soft());
                ui.words(category(r.group, species), {view.x + 30, y - labelH, view.w - 39, labelH},
                         {12.5, 850}, look.soft());
            }
            if (b.bottom() <= view.y || b.y >= view.bottom()) continue;
            const auto v = library.resolved(scope, r.key);
            const auto level = std::to_wstring(v.percent) + L"%";
            const bool full = b.y >= view.y && b.bottom() <= view.bottom();
            if (full) ui.describe(action, b, wstring(r.title) + L", " + level, Ui::Role::Option, selectedRow);
            const bool hot = ui.over(b);
            if (selectedRow || hot) ui.fill(b, selectedRow ? look.strong() : look.paleLit(), 11);
            const auto ink = selectedRow ? look.onStrong() : look.ink();
            if (selectedRow || !v.clip.empty())
                ui.icon(selectedRow ? Icon::Check : Icon::Import, {b.x + 15, b.middle().y}, 15, ink);
            else if (library.has(scope, r.key)) ui.disc({b.x + 15, b.middle().y}, 3, ink);
            ui.words(r.title, {b.x + 29, b.y, b.w - 92, b.h}, {14.5, selectedRow ? 800 : 650}, ink);
            ui.words(level, {b.right() - 58, b.y, 47, b.h}, {13.5, 750}, ink, Side::Right);
            if (ui.focus(action)) ui.focusRing(b, 11, 0);
            if (ui.hit(action, b, full)) {
                select(item.index);
                ui.reveal(scroll, item.top, item.top + rowH, view.h);
                ui.again();
            }
        }
        ui.unclip();
        if (height > view.h) {
            const double h = std::max(23., view.h * view.h / height);
            ui.fill({view.right() - 4, view.y + offset / (height - view.h) * (view.h - h), 4, h}, look.ink(.33), 2);
        }
    }
};

void Pages::openSounds() {
    if (draft || browsing || booth) return;
    turn(Page::Settings);
    topic = 2;
    keyPage.reset();
    soundsPage = std::make_shared<SoundPage>(house.soundTestDirectory ? *house.soundTestDirectory : sounds::Library::here(), prefs);
    ui.forget();
    ui.again();
}
void Pages::stopSounds() { if (soundsPage) soundsPage->stop(); }
void Pages::chooseSound() {
    auto state = soundsPage;
    if (!state || !std::exchange(state->wantFile, false)) return;
    state->stop();
    try {
        const wstring path = house.soundFile();
        if (soundsPage == state && prefs.cat == state->idPet) state->load(path);
    } catch (...) { state->info = L"Couldn’t open that audio file."; }
    ui.again();
}

void Pages::soundSettings() {
    if (prefs.cat != soundsPage->idPet || prefs.movement() != soundsPage->species)
        openSounds();
    auto &state = *soundsPage;
    auto &library = state.library;
    state.poll(ui);
    const bool panel = where == Where::Panel;
    const auto outer = ui.look;
    const double width = std::min(942., all.w - (panel ? 36 : 56));
    const Box bar{(all.w - width) / 2, head + (panel ? 5. : 9.), width, 36};
    const auto finish = id("sound done");
    const Box done{bar.right() - 76, bar.y, 76, bar.h};
    ui.words(L"Sound library", {bar.x, bar.y, bar.w - 85, bar.h}, {panel ? 21. : 25., 850}, outer.ink());
    ui.describe(finish, done, L"Done");
    const bool leave = ui.press(finish, done, Press::strong(36), L"Done");
    if (leave || ui.take(VK_ESCAPE)) {
        if (!leave && state.job) state.job.reset();
        else if (!leave && state.browse) state.browse = false;
        else {
            soundsPage.reset();
            ui.forget();
            ui.focusKey(id("sound library"));
        }
        ui.again();
        return;
    }
    const double y = bar.bottom() + (panel ? 7. : 10.);
    const Box scopes{bar.x, y, panel ? width : std::min(318., width * .42), 38};
    ui.enabled = !state.job;
    ui.fill(scopes, outer.card(), 15);
    const auto target = ui.segments(id("sound scope"), scopes, {L"All pets", L"Just this pet"}, state.local);
    if (target != int(state.local)) {
        state.select(state.choice);
        state.local = target == 1;
        state.clip.reset();
        ui.again();
    }
    const Box audio{panel ? bar.x : scopes.right() + 14, panel ? scopes.bottom() + 6 : y,
                    panel ? width : bar.right() - scopes.right() - 14, 38};
    ui.fill(audio, outer.card(), 15);
    ui.look = outer.onCard();
    const Box on{audio.x + 3, audio.y + 3, panel ? 128. : 154., 32};
    ui.enabled = true;
    ui.describe(id("library mute"), on, L"Enable sounds", Ui::Role::Check, prefs.sound);
    if (ui.press(id("library mute"), on, {prefs.sound ? Press::Strong : Press::Pale, 32, 8, 14, 750},
                 prefs.sound ? L"Sounds on" : L"Enable sounds", prefs.sound ? Icon::Sound : Icon::Mute)) {
        prefs.sound = !prefs.sound;
        if (!prefs.sound) {
            voice.quiet();
            state.stop();
        }
        changed();
    }
    const Box master{on.right() + 9, audio.y, audio.right() - on.right() - 65, 38};
    const auto masterLabel = percent(prefs.effectsVolume);
    ui.describe(id("sound master"), master, L"Master volume " + masterLabel, Ui::Role::Slider);
    const auto edited = ui.slide(id("sound master"), master, prefs.effectsVolume, 0, 1, .01, 5);
    if (edited.changed && prefs.sound) voice.level(prefs.effectsVolume);
    if (edited.ended) changed();
    ui.words(percent(prefs.effectsVolume), {audio.right() - 53, audio.y, 44, 38},
             {13.5, 800}, ui.look.ink(), Side::Right);

    const double topY = audio.bottom() + (panel ? 8 : 13);
    const Box body{bar.x, topY, width, all.h - topY - (panel ? foot + 10 : 21)};
    const double leftWidth = panel ? width : std::clamp(width * .38, 266., 336.);
    ui.enabled = !state.job;
    if (!panel || state.browse) {
        const Box left{body.x, body.y, leftWidth, body.h};
        ui.fill(left, outer.card(), 21);
        state.list(ui, left.in(12), panel);
        if (panel) {
            ui.look = outer;
            ui.enabled = true;
            return;
        }
    }
    const Box card = panel ? body : Box{body.x + leftWidth + 14, body.y, body.w - leftWidth - 14, body.h};
    ui.fill(card, outer.card(), 22);
    const auto b = card.in(panel ? 13. : 18., panel ? 12. : 15.);
    const auto scope = state.owner();
    const auto cue = state.key();
    const auto &row = state.rows[state.choice];
    const auto v = library.resolved(scope, cue);
    const bool own = library.has(scope, cue);
    const auto label = state.local ? prefs.called() + (own ? L" only" : L" · Uses All pets") : L"All pets";
    const auto heading = category(row.group, state.species) + L"  ·  " + label;
    ui.words(fit(ui, heading, {13, 750}, b.w), {b.x, b.y, b.w, 19}, {13, 750}, ui.look.soft());

    const Box title{b.x, b.y + 22, b.w, 36};
    if (panel) {
        const Box pick{b.right() - 117, title.y, 117, 34};
        ui.describe(id("browse sounds"), pick, L"All sounds");
        if (ui.press(id("browse sounds"), pick, Press::pill(8, 14), L"All sounds", Icon::Grid)) {
            state.stop();
            state.browse = true;
            ui.again();
        }
    }
    ui.words(row.title, {title.x, title.y, title.w - (panel ? 123 : 0), title.h},
             {panel ? 21. : 24., 850}, ui.look.ink());
    auto who = cat();
    if (who && who->movement() == state.species) state.prepare(*who, prefs.motion().speed, v);
    const double cardBottom = b.bottom();
    const Box controls{b.x, cardBottom - 39, b.w, 39};
    const Box level{b.x, controls.y - 48, b.w, 38};
    const Box status{b.x, level.y - 37, b.w, 36};
    const Box wave{b.x, title.bottom() + 6, b.w, status.y - title.bottom() - 11};
    ui.fill(wave, ui.look.pale(), 14);

    const auto active = state.playing && prefs.sound && state.ends > now && Voice::previewing();
    if (state.playing && !active) state.stop();
    const Box play{wave.x + 9, wave.middle().y - 18, 36, 36};
    const double levelNow = state.drag == -1 ? v.percent : state.drag;
    const double gain = prefs.effectsVolume * levelNow / 100;
    const bool playable = state.clip && !state.clip->samples.empty() && prefs.sound && gain > 0 && !state.job;
    const double duration = state.clip && state.clip->rate > 0
        ? double(state.clip->samples.size()) / (state.clip->rate * state.clip->channels) : 0;
    ui.enabled = playable;
    ui.describe(id("sound play"), play, (active ? L"Stop " : L"Preview ") + wstring(row.title));
    if (ui.press(id("sound play"), play, {Press::Strong, 36, 0, 15, 700, true}, L"",
                 active ? Icon::Pause : Icon::Play, active ? L"Stop" : L"Preview sound")) {
        if (active) state.stop();
        else {
            state.playing = Voice::preview(state.clip, gain);
            state.began = now;
            state.ends = now + std::min(30., duration + .2);
            state.info = state.playing ? L"" : L"Audio output is unavailable.";
        }
        ui.again();
    }
    if (state.playing) ui.again(.03);
    const double position = !state.playing || duration <= 0 ? 0 : std::clamp((now - state.began) / duration, 0., 1.);
    const double gap = (wave.w - 114) / state.heights.size();
    const int count = gap < 2.8 ? 48 : 96;
    const double stride = (wave.w - 114) / count;
    for (int i = 0; i < count; ++i) {
        const double h = 2 + (wave.h - 20) * state.heights[size_t(i * 96 / count)];
        ui.fill({wave.x + 54 + stride * i, wave.middle().y - h * .5, std::max(1.5, stride * .6), h},
                ui.look.strong(i < position * count ? 1 : .53), 2);
    }
    wchar_t seconds[24]{};
    std::swprintf(seconds, 24, L"%.2f s", duration);
    ui.words(seconds, {wave.right() - 58, wave.y, 51, wave.h}, {12, 700}, ui.look.soft(), Side::Middle);
    ui.enabled = !state.job && library.readable();
    const bool custom = !v.clip.empty();
    const auto detail = !library.readable() ? L"Library unreadable. Your files are unchanged."
                      : state.job ? L"Preparing a private copy…"
                      : !state.info.empty() ? state.info
                      : state.missing ? L"File unavailable. Using the built-in sound."
                      : custom ? v.name : wstring(L"Built-in sound");
    ui.words(fit(ui, detail, {13.5, 650}, status.w), status, {13.5, 650}, ui.look.soft(), Side::Middle);
    ui.help(id("sound source"), status, detail + (custom ? L"" : L" · Choose up to 30 seconds and 64 MiB"));
    ui.words(L"Volume", {b.x, level.y, 69, 38}, {14, 800}, ui.look.ink());
    const Box slider{b.x + 68, level.y, b.w - 120, 38};
    double currentLevel = levelNow;
    ui.describe(id("cue volume"), slider, wstring(row.title) + L" volume " + percent(levelNow / 100), Ui::Role::Slider);
    const auto slide = ui.slide(id("cue volume"), slider, currentLevel, 0, 100, 1, 5);
    if (slide.changed) state.drag = int(currentLevel);
    if (state.playing) Voice::previewLevel(prefs.effectsVolume * currentLevel / 100);
    if (state.drag != -1 && (slide.ended || !ui.isDown(id("cue volume")))) {
        const int value = std::exchange(state.drag, -1);
        state.attempt([&] { library.volume(scope, cue, value); });
        ui.again();
    }
    ui.words(percent(currentLevel / 100), {b.right() - 51, level.y, 51, 38}, {14, 800}, ui.look.ink(), Side::Right);
    const double unit = (controls.w - 14) / 3;
    const Box replace{controls.x, controls.y, unit + 9, 39};
    const Box original{replace.right() + 7, controls.y, unit + 8, 39};
    const Box reset{original.right() + 7, controls.y, unit - 17, 39};
    ui.enabled = library.readable();
    ui.describe(id("replace sound"), replace, state.job ? L"Cancel" : L"Replace sound");
    if (ui.press(id("replace sound"), replace, {Press::Strong, 39, 10, 14.5}, state.job ? L"Cancel" : L"Replace…",
                 panel ? Icon::None : Icon::Import, L"Choose a local sound up to 30 seconds and 64 MiB")) {
        if (state.job) state.job.reset();
        else state.wantFile = true;
        ui.again();
    }
    ui.enabled = !state.job && library.readable() && custom;
    ui.describe(id("original sound"), original, L"Use original sound and keep volume");
    if (ui.press(id("original sound"), original, {Press::Pale, 39, 8, 14.5}, L"Use original", Icon::None,
                 L"Keep the current volume and use Shadow’s built-in sound")) {
        state.stop();
        state.attempt([&] { library.original(scope, cue); });
        ui.again();
    }
    ui.enabled = !state.job && library.readable() && own;
    const auto resetHint = state.local ? L"Inherit this sound and level from All pets" : L"Reset to the built-in sound at 100%";
    ui.describe(id("reset sound"), reset, resetHint);
    if (ui.press(id("reset sound"), reset, {Press::Pale, 39, 8, 14.5}, L"Reset", Icon::None, resetHint)) {
        state.stop();
        state.attempt([&] { library.reset(scope, cue); });
        ui.again();
    }
    ui.enabled = true;
    ui.look = outer;
}
} // namespace win
