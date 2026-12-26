// Offscreen input tests. Feed the app's own controls without a desktop window, SendInput,
// screenshots, or access to anyone's profile. The regular bitmap tests are in Features.
#include "Pages.hpp"
#include <cstdarg>
#include <stdexcept>

namespace win {
// An in-memory replacement for Base.cpp's optional file logger. Only observe this test thread.
bool taking_notes = true;
thread_local int reactionSeen = 0, strokes = 0, previewSeen = 0;
void note(const char *format, ...) {
    if (!std::strcmp(format, "pet reaction %d") || !std::strcmp(format, "costume preview %d")) {
        va_list args;
        va_start(args, format);
        auto &observed = format[0] == 'p' ? reactionSeen : previewSeen;
        observed = va_arg(args, int);
        va_end(args);
    } else if (std::strcmp(format, "he is stroked on his page") == 0)
        strokes++;
}
} // namespace win
using namespace win;

namespace {
int checks = 0;
void expect(bool ok, const char *name) {
    if (!ok)
        throw std::runtime_error(name);
    ++checks;
}

class Scene {
    Studio &studio;
    const Where where;
    const bool dark;
    std::shared_ptr<Studio::Canvas> canvas;
    double t = 100;
    std::vector<uint8_t> bytes;
    House house() {
        House h;
        h.customize = [&](bool fresh) { pages.customize(fresh); };
        return h;
    }

  public:
    Prefs prefs;
    Pages pages;
    Scene(Studio &s, bool dog, Where place = Where::Window, bool night = false)
        : studio(s), where(place), dark(night),
          canvas(s.canvas(place == Where::Window ? Size{862, 541} : Size{int(Pages::panelWide), int(Pages::height(Page::Cats))})),
          pages(s, prefs, house()) {
        if (!canvas)
            throw std::runtime_error("test canvas");
        prefs.choose(dog ? L"Biscuit" : L"Shadow");
        bytes.resize(size_t(canvas->size.wide) * canvas->size.high * 4);
        pages.ui.reduced = false;
    }
    void frame(double dt = 1. / 60) {
        pages.draw(*canvas, 1, t, where, dark);
        t += dt;
        if (!pages.isFine())
            throw std::runtime_error("drawing a page");
        // Bound the outstanding GPU work when the toolkit runs without a display clock.
        if (!studio.read(*canvas, canvas->size, bytes.data(), size_t(canvas->size.wide) * 4))
            throw std::runtime_error("reading an offscreen page");
    }
    void settle() {
        for (int i = 0; i < 37; ++i)
            frame();
    }
    void event(Event::Kind kind, Spot at, int count = 1) {
        Event e;
        e.kind = kind;
        e.at = at;
        e.button = SCPrimary;
        e.clicks = count;
        if (kind == Event::Move)
            pages.ui.anywhere = at;
        pages.ui.feed(e);
        frame();
    }
    void click(Spot at, int count = 1) {
        event(Event::Move, at);
        event(Event::Down, at, count);
        event(Event::Up, at, count);
        frame();
    }
    void key(UINT k) {
        Event e;
        e.kind = Event::Key;
        e.key = k;
        pages.ui.feed(e);
        frame();
        frame();
    }
};

void nose(Studio &studio, bool dog) {
    const Spot nose = dog ? Spot{530, 328} : Spot{526, 320};
    for (int action = 0; action < 3; action++) {
        Scene s(studio, dog);
        s.settle();
        reactionSeen = strokes = 0;
        s.event(Event::Move, nose);
        s.event(Event::Down, nose);
        if (action == 1)
            for (int i = 0; i < 20; ++i)
                s.frame();
        if (action == 2)
            s.event(Event::Move, {nose.x + 16, nose.y - 10});
        s.event(Event::Up, nose);
        for (int i = 0; i < 6; ++i)
            s.frame();
        std::printf("  nose %d reaction %d strokes %d\n", action, reactionSeen, strokes);
        if (action == 0)
            expect(reactionSeen == SCFlourishSneeze && !strokes, "a brief nose tap sneezes");
        else
            expect(!reactionSeen && strokes > 0, action == 1 ? "a hold pets the face" : "dragging pets the face");
    }
}

void greetingsOn(Studio &studio, bool dog, Where place) {
    Scene s(studio, dog, place, dog);
    s.settle();
    const Spot pet = place == Where::Window ? Spot{626, 247} : Spot{201, 249};
    for (size_t i = 1; i < std::size(welcome); i++) {
        const auto choice = welcome[i];
        if (place == Where::Window) {
            s.click({252, 297});
            expect(s.pages.isCustomizing(), "Customize opens");
            s.click({595, 160});
            s.click({497. + 128 * (i % 3), 375. + 34 * (i / 3)});
            s.click({777, 345}); // Try it
            expect(s.prefs.profile().favorite != choice, "preview leaves the saved pet unchanged");
            s.click({665, 30});
            expect(!s.pages.isCustomizing() && s.prefs.profile().favorite == choice, "selected greeting saved by Done");
        } else {
            auto p = s.prefs.profile();
            p.favorite = choice;
            s.prefs.keep(s.prefs.cat, p);
        }
        reactionSeen = 0;
        s.click(pet, 2);
        expect(reactionSeen == reaction(choice, 0), "the double click requests the saved reaction");
    }
    s.pages.ui.reduced = true;
    reactionSeen = 0;
    s.click(pet, 2);
    expect(reactionSeen == 0, "reduced motion suppresses double-click tricks");
}

// Simulate the real controls in their normal window and tray layouts. The
// costume lives in the draft until Done, independently of the saved greeting.
void wearAndRemove(Studio &studio, bool dog) {
    Scene s(studio, dog, Where::Window, !dog);
    const auto id = s.prefs.cat;
    Profile original;
    original.finish.hat = Hat::crown;
    original.finish.wear = Wear::bandana;
    original.finish.coat = 0x202a51;
    original.finish.eyes = 0xa4d5fe;
    original.favorite = Greeting::Hop;
    s.prefs.keep(id, original);
    s.settle();
    auto open = [&](double tab) {
        s.pages.customize();
        s.frame();
        s.click({tab, 160});
    };
    const auto save = [&] {
        s.click({665, 30});
        expect(!s.pages.isCustomizing(), "Done closes the draft");
    };
    const auto gesture = [&](int kind) {
        reactionSeen = 0;
        s.click({626, 247}, 2);
        expect(reactionSeen == kind, "window double-click follows Details");
    };
    open(720);
    s.click({530, 254});
    s.key(VK_ESCAPE);
    expect(s.prefs.profile() == original && !s.pages.isCustomizing(), "Escape discards a costume");
    for (int i = 0; i < 4; ++i) {
        const auto &style = costumes[(dog ? 4 : 0) + i];
        const auto before = s.prefs.profile();
        open(720);
        previewSeen = 0;
        s.click({530. + (i % 2) * 193, 254. + (i / 2) * 130});
        expect(previewSeen == style.kind, "a card previews the right costume");
        previewSeen = 0;
        s.click({776, 476});
        expect(previewSeen == style.kind, "Replay repeats the current preview");
        if (!i)
            s.click({468, 475});
        expect(s.prefs.profile() == before, "trying a costume leaves the original alone");
        save();
        const auto &profile = s.prefs.profile();
        expect(profile.finish.meme == style.kind && profile.finish.ownMemeCoat && !profile.finish.regularReaction,
               "save the selected look and personal colours");
        expect(profile.favorite == original.favorite && profile.finish.hat == original.finish.hat &&
               profile.finish.coat == original.finish.coat && !profile.face.empty(), "saved outfit, greeting and thumbnail");
        gesture(style.kind);
        Scene panel(studio, dog, Where::Panel, dog);
        panel.prefs.keep(id, profile);
        panel.settle();
        reactionSeen = 0;
        panel.click({201, 249}, 2);
        expect(reactionSeen == style.kind, "tray panel uses the same double-click");
    }
    open(595);
    s.click({461, 373});
    save();
    expect(s.prefs.profile().finish.regularReaction, "Details restores the normal greeting");
    gesture(SCFlourishHop);
    const auto saved = s.prefs.profile();
    open(720);
    s.click({677, 475});
    s.key(VK_ESCAPE);
    expect(s.prefs.profile() == saved && saved.face == s.prefs.profile().face, "cancel Take off");
    open(720);
    s.click({677, 475});
    save();
    expect(s.prefs.profile() == original, "Take off restores the underlying outfit and greeting");
    gesture(SCFlourishHop);

    s.pages.ui.reduced = true;
    open(720);
    previewSeen = 0;
    s.click({530, 254});
    s.click({776, 476});
    expect(!previewSeen, "reduced motion suppresses costume previews");
    save();
    gesture(0);
    s.pages.ui.reduced = false;
    s.pages.customize();
    s.frame();
    s.click({645, 226}); // A different coat
    save();
    expect(s.prefs.profile().finish.ownMemeCoat && s.prefs.profile().finish.coat == 0x8c533e, "editing a covered colour reveals it");
    open(656);
    s.click({542, 213}); // Neck
    s.click({550, 261}); // Collar, the second of five neckwear buttons
    save();
    expect(!s.prefs.profile().finish.meme && s.prefs.profile().finish.wear == Wear::collar,
           "editing a covered outfit reveals it");
}

void createInCostume(Studio &studio, bool dog) {
    Scene s(studio, dog);
    s.pages.customize(true);
    s.frame();
    s.click({481, 232});
    s.click({732, 160});
    previewSeen = 0;
    s.click({530, 254});
    expect(previewSeen == (dog ? SCFlourishGeeble : SCFlourishGnarp), "pointer selects the first costume");
    s.key(VK_RIGHT);
    expect(previewSeen == (dog ? SCFlourishWow : SCFlourishKeys), "arrow after click selects the next costume");
    s.key(VK_DOWN);
    expect(previewSeen == (dog ? SCFlourishSnoop : SCFlourishToast), "down moves a row");
    s.key(VK_UP);
    expect(previewSeen == (dog ? SCFlourishWow : SCFlourishKeys), "up moves back a row");
    s.click({665, 30});
    const auto &p = s.prefs.profile();
    expect(p.isMade() && p.finish.lookKey == (dog ? L"shiba" : L"snowshoe"), "creator retains the new base");
    expect(p.finish.meme == (dog ? SCFlourishWow : SCFlourishKeys) && !p.finish.ownMemeCoat &&
           !p.face.empty(), "create and keyboard-select a costume");
    s.pages.customize();
    s.frame();
    s.click({732, 160});
    s.click({677, 475});
    s.click({665, 30});
    expect(!s.prefs.profile().finish.meme && s.prefs.profile().finish.lookKey == (dog ? L"shiba" : L"snowshoe"),
           "removing a saved costume retains the creator design");
}

void make(Studio &studio, bool dog) {
    Scene s(studio, dog, Where::Window, !dog);
    s.frame();
    const auto original = s.prefs.cat;
    const auto originalCount = s.prefs.everyone(dog).size();
    const Spot add{dog ? 432. : 446., 476};
    s.click(add);
    expect(s.pages.isCustomizing(), "the plus opens the creator");
    s.click({481, 232});
    s.click({555, 30});
    expect(!s.pages.isCustomizing() && s.prefs.cat == original && s.prefs.pets.empty(), "cancel a new pet");
    vector<wstring> made;
    for (int copy = 0; copy < 2; copy++) {
        s.pages.customize(true);
        s.frame();
        s.click({481, 232});
        s.key(VK_RIGHT);
        s.key(VK_LEFT);
        s.click({665, 30});
        const auto &p = s.prefs.profile();
        expect(p.isMade() && p.finish.lookKey == (dog ? L"shiba" : L"snowshoe"), "select a style with pointer and keyboard");
        expect(p.base == (dog ? L"Koda" : L"Latte") && !p.face.empty(), "the correct base and custom face were saved");
        expect(s.prefs.everyone(dog).size() == originalCount + copy + 1, "only Create adds to the rail");
        made.push_back(s.prefs.cat);
    }
    expect(made[0] != made[1] && s.prefs.called(made[0]) != s.prefs.called(made[1]), "duplicates have separate IDs and default names");
    const auto before = s.prefs.profile();
    s.pages.customize();
    s.frame();
    s.click({470, 160}); // Looks
    s.click({576, 236});
    s.key(VK_ESCAPE);
    expect(!s.pages.isCustomizing() && s.prefs.profile() == before && s.prefs.profile().face == before.face, "cancel preserves saved design and face");
    s.pages.customize();
    s.frame();
    s.click({425, 30});
    s.click({557, 330});
    expect(!s.pages.isCustomizing() && s.prefs.cat == before.base && !s.prefs.pets.count(made[1]), "remove just one duplicate");
    expect(s.prefs.pets.count(made[0]) && !s.prefs.pets.count(original), "other design and original unaffected");
}
} // namespace

int wmain() {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    try {
        auto studio = Studio::open();
        expect(bool(studio), "graphics device");
        expect(CatFile::all().size() == 17 && CatFile::named(L"Looks") && CatFile::named(L"Looks")->name != L"Looks", "16 styles do not add premade pets");
        const auto atlas = Resource::find(L"LOOKS", L"FACE");
        int width = 0, height = 0;
        expect(atlas && !decode(atlas, width, height).empty() && width == 576 && height == 576, "all 16 thumbnails embedded");
        for (bool dog : {false, true}) {
            std::printf("Testing %s\n", dog ? "dogs" : "cats");
            std::printf("Costumes\n");
            std::fflush(stdout);
            createInCostume(*studio, dog);
            wearAndRemove(*studio, dog);
            std::puts("Gestures and original designs");
            nose(*studio, dog);
            make(*studio, dog);
            for (Where w : {Where::Window, Where::Panel})
                greetingsOn(*studio, dog, w);
        }
        std::printf("PASS %d creator, gesture and cancellation checks\n", checks);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED after %d checks: %s\n", checks, e.what());
        return 1;
    }
    return 0;
}
