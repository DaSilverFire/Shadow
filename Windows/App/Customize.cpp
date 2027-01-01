// Where a pet gets a name, another look, something to wear and a personality, and where new cats are
// made. One draft for one pet: neither the one on the desktop nor what is kept about him changes
// before Done. The counterpart of PetStudio.swift, WardrobeShelf.swift, StudioPreview.swift and
// PetColors.swift. And at the end where the dot gets its colours, as in DotEditor.swift.
#include "Pages.hpp"
#include "NewPets.hpp"
#include "NewYearLooks.hpp"
#include "PetFraming.hpp"
#include "PoseEditor.hpp"
#include "PetFiles.hpp"
#include "Pointer.hpp"
#include "CreatorGrid.hpp"
#include "CreatorRoom.hpp"
#include "MakerList.hpp"

namespace win {
namespace {
struct Swatch {
    const wchar_t *name;
    uint32_t dye;
};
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
    static constexpr int regionRow = 32;
    double offer = 0;
    Id lastColorFocus = 0, lastBodyFocus = 0;
    std::optional<wstring> beforeRename;
    wstring who;        // whom one was looking at when it began
    bool fresh = false, duplicate = false; // a new pet of the selected species
    wstring base;       // whose body he has
    bool readFaces = false;
    std::map<wstring, Art> designs;
    Profile profile;
    MeshRef mesh;
    std::unique_ptr<PoseEditor> poses;
    std::unique_ptr<CreatorRoom> workshop;
    std::shared_ptr<CreatorStore> recovery;
    void discardBackup() {
        if (recovery) {
            try { recovery->discard(); } catch (const std::exception &) { note("Could not clear the private Creator draft"); }
            recovery.reset();
        }
    }
    bool choosingMovement = false, guide = false, copied = false;
    int audition = SCWalk;
    CatRef dressed;
    Sheet sheet = Sheet::Colours;
    Rack rack = Rack::Sets;
    int setPage = -1, browsing = 0;
    CreatorGrid looks, accessories;
    const CatFile *wanted = nullptr;
    const PetDesign *wantedCoat = nullptr;
    bool fetching = false;
    void applyLook(const CatFile &file, const PetDesign *design) {
        base = file.name;
        profile.finish.selectLook(design);
        yaw = -.34;
        paws = false;
        reaction = 0;
    }
    std::optional<Finish> before; // what he wore before a whole set was put on him
    double yaw = facing, yawFrom = 0, xFrom = 0, phase = Framing::first(SCIdle), last = 0;
    bool turning = false, paused = false, paws = false, leaving = false;
    int clip = SCIdle, reaction = 0, take = 0;
    double progress = 1;
    Hearing beats;
    bool heard = false;
    void silence() {
        if (std::exchange(heard, false))
            Foley::quiet(true);
    }
    void replay() {
        silence();
        beats = {};
        progress = 0;
    }
    ~Draft() { silence(); }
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
    } samples[int(Rack::Pieces) + 1], winter, newYear, gala, motions, shapes[5], builds;
    // Cache a cropped still of each performance for the current pet and outfit.
    struct {
        vector<Art> pictures;
        Finish on;
        uint64_t body = 0;
    } costumes, pieces;
};
double Pages::pawPreview() const { return draft ? draft->offer : 0.; }
namespace {
/// How he stands while one looks for something of this kind.
double facingFor(Pages::Rack r) {
    switch (r) {
    case Pages::Rack::Sets: return -.62;
    case Pages::Rack::Clothes: return -.82;
    case Pages::Rack::Glasses: return -.10;
    case Pages::Rack::Back: return -2.10;
    case Pages::Rack::Pieces: return -.38;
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
    case Pages::Rack::Sets:
    case Pages::Rack::Pieces:
    case Pages::Rack::Neck: return;
    }
}
} // namespace
Pages::Pages(Studio &s, Prefs &p, House h) : ui(s), studio(s), prefs(p), house(std::move(h)) {}
Pages::~Pages() = default;
void Pages::putAside() {
    if (draft && draft->fetching)
        house.downloads->cancel();
    if (draft && draft->workshop) {
        ui.keepPath = false;
        studio.releaseContact();
    }
    draft.reset();
    mixing.row = -1;
}

void Pages::customize(bool fresh, bool copy) {
    const auto *file = prefs.file();
    const auto who = file ? file->open() : nullptr;
    if (!who)
        return;
    if (page != Page::Cats)
        turn(Page::Cats);
    tidy();
    draft = std::make_unique<Draft>();
    Draft &d = *draft;
    d.who = prefs.cat, d.fresh = fresh, d.base = file->name;
    if (copy) {
        d.fresh = true;
        d.profile = prefs.profile();
        d.profile.base = file->name;
        d.profile.made = 0;
        d.profile.nickname = prefs.newName();
        d.duplicate = true;
    } else if (fresh)
        d.profile.nickname = prefs.newName(), d.sheet = Sheet::Looks;
    else
        d.profile = prefs.profile();
    if (!d.profile.finish.meme && d.profile.finish.hasSet())
        d.rack = Rack::Pieces;
    try {
        if (d.profile.fit)
            d.mesh = current && current->modelId == d.who && current->imported ? current->imported->source : exchange::stored(d.who, prefs.modelDirectory);
        d.dressed = customized(who, d.profile, d.mesh);
        if (d.mesh)
            d.sheet = Sheet::Model;
    } catch (const std::exception &e) {
        draft.reset();
        house.issue(wide(e.what()));
        return;
    }
    d.paused = ui.reduced;
    Studio::foresee();
    ui.again();
}
void Pages::imported(PetDraft incoming) {
    if (!incoming.pet || draft)
        return;
    page = Page::Cats;
    tidy();
    draft = std::make_unique<Draft>();
    auto &d = *draft;
    d.fresh = true;
    d.who = prefs.cat;
    d.profile = std::move(incoming.profile);
    d.base = d.profile.base;
    d.mesh = std::move(incoming.mesh);
    d.dressed = std::move(incoming.pet);
    const auto &art = d.profile.finish.creator;
    const auto &detail = art->detail;
    d.sheet = d.mesh ? Sheet::Model
              : !art->expressions.empty() || detail.ears() || detail.furStyle() || detail.faceStyle()
                  ? Sheet::Features
              : !detail.empty() ? Sheet::Outfit
              : art ? Sheet::Colours : Sheet::Personality;
    d.paused = ui.reduced;
    d.yaw = -.84;
    ui.again();
}

PetDraft Pages::portable() const {
    PetDraft result;
    auto &p = result.profile;
    if (draft) {
        p = draft->profile;
        if (draft->poses) p.animations = draft->poses->actions();
        if (draft->workshop) p.finish = draft->workshop->finish();
        p.base = draft->base;
        result.mesh = draft->mesh;
    } else {
        p = prefs.profile();
        p.base = prefs.base(prefs.cat);
        if (p.fit)
            result.mesh = exchange::stored(prefs.cat, prefs.modelDirectory);
    }
    p = p.clean({});
    if (p.nickname.empty())
        p.nickname = p.base;
    return result;
}
bool Pages::applyFit(const Profile &next) {
    auto &d = *draft;
    try {
        d.dressed = customized(d.dressed, next, d.mesh);
        d.profile = next;
        d.reaction = 0;
        d.paused = ui.reduced;
        d.paws = false;
        d.offer = 0;
        ui.again();
        return true;
    } catch (const std::exception &e) {
        house.issue(wide(e.what()));
        return false;
    }
}

void Pages::sketch(Sheet s, const Profile &p, Rack rack, bool fresh) {
    if (!draft)
        customize(fresh);
    if (draft)
        draft->sheet = s, draft->rack = rack, draft->profile = p;
}
bool Pages::isFor(const wstring &pet) const { return draft && draft->who == pet; }
std::array<float, 3> Pages::groundOf(const Cat &c) const {
    const auto *design = draft ? draft->profile.finish.design(draft->base) : nullptr;
    const auto chosen = draft ? draft->profile.page : prefs.profile().pageDye();
    if (!chosen && design)
        return Finish::rgb(design->info.accent);
    return chosen ? Finish::rgb(*chosen) : draft ? draft->dressed->eye : c.eye;
}

void Pages::done() {
    Draft &d = *draft;
    const wstring as = d.fresh ? Prefs::newId() : d.who;
    const Profile was = prefs.profile(as);
    if (d.fresh || was.isMade())
        d.profile.base = d.base;
    Profile p = d.profile.clean(as);
    const auto *file = CatFile::named(d.base);
    CatRef he = d.dressed->name == d.base || !file ? d.dressed : file->open();
    try {
        he = customized(he ? he : d.dressed, p, d.mesh);
    } catch (const std::exception &e) {
        house.issue(wide(e.what()));
        return;
    }
    if (d.fresh || was.isMade()) {
        uint64_t last = 0;
        for (const auto &id : prefs.made())
            last = std::max(last, prefs.profile(id).made);
        p.base = he->name;
        p.made = was.isMade() ? was.made : std::max(uint64_t(std::time(nullptr)), last + 1); // they stand in this order
        if (p.nickname.empty())
            p.nickname = d.fresh ? prefs.newName() : prefs.called(d.who);
    }
    if (p.finish.plain() && !d.mesh)
        p.face.clear();
    else if (p.finish != was.finish || p.base != was.base || p.movement != was.movement || p.fit != was.fit || p.face.empty()) {
        ui.lift();
        p.face = studio.face(*he, file ? file->brow : .64);
        ui.lower();
    }
    if (d.mesh) {
        try {
            if (d.fresh)
                exchange::store(as, d.mesh, prefs.modelDirectory);
            auto tagged = std::make_shared<Cat>(*he);
            tagged->modelId = as;
            he = tagged;
        } catch (const std::exception &e) {
            house.issue(wide(e.what()));
            return;
        }
    }
    prefs.keep(as, p);
    if (d.fresh)
        prefs.choose(as);
    // We already have the fitted model. Keep it alive and show the saved
    // draft immediately. The walk-out is for switching pets on the rail.
    if (d.fresh || !current || current->body != he->body)
        stage.reset();
    current = he;
    known = false;
    portraits.erase(as);
    portraits.erase(L"album/" + as);
    d.discardBackup();
    draft.reset();
    ui.forget();
    changed();
}

bool Pages::animating() const { return draft && bool(draft->poses); }
void Pages::animatePet() {
    if (!draft || animating()) return;
    auto &d = *draft;
    try {
        d.silence();
        d.poses = std::make_unique<PoseEditor>(d.dressed, d.profile, d.mesh, d.yaw, prefs.playScene);
        ui.forget();
        ui.again();
    } catch (const std::exception &e) { house.issue(wide(e.what())); }
}
void Pages::importClips(const wstring &path) {
    if (animating()) draft->poses->importFile(path);
}
void Pages::tailor() {
    Draft &d = *draft;
    auto &queue = *house.downloads;
    if (queue.busy()) {
        const auto installed = queue.poll();
        if (d.fetching && !queue.busy()) {
            d.fetching = false;
            if (d.wanted && installed == d.wanted->name && d.wanted->available())
                d.applyLook(*d.wanted, d.wantedCoat);
            if (queue.issue.empty())
                d.wanted = nullptr;
        }
        ui.again(.05);
    }
    if (d.workshop) {
        const auto choice = d.workshop->draw(ui, house, all, top, prefs.size);
        if (choice == CreatorRoom::Editing) return;
        if (choice == CreatorRoom::Apply || choice == CreatorRoom::SaveCopy) {
            d.profile.finish = d.workshop->finish();
            d.recovery = d.workshop->backup();
            d.sheet = d.workshop->tab() == CreatorRoom::Paint ? Sheet::Colours :
                      d.workshop->tab() == CreatorRoom::Face ? Sheet::Features : Sheet::Outfit;
            d.dressed = customized(d.dressed, d.profile, {});
            d.paused = ui.reduced;
            d.paws = false;
            d.offer = 0;
            d.clip = SCIdle;
            d.reaction = 0;
            d.yaw = -.22;
            d.phase = Framing::first(SCIdle);
            if (choice == CreatorRoom::SaveCopy) {
                d.fresh = d.duplicate = true;
                d.profile.made = 0;
                d.profile.nickname = d.workshop->copyName();
                d.profile.base = d.base;
            }
        }
        d.workshop.reset();
        ui.forget();
        ui.again();
        if (choice == CreatorRoom::SaveCopy) done();
        return;
    }
    if (d.poses) {
        const auto outcome = d.poses->draw(ui, studio, house, all, top);
        if (outcome == PoseEditor::Editing) return;
        if (outcome == PoseEditor::Apply) {
            d.profile.animations = d.poses->actions();
            d.dressed = d.poses->pet();
            d.audition = d.poses->slot();
            d.sheet = Sheet::Personality;
            d.phase = .42;
            d.clip = d.audition;
            d.reaction = 0;
            d.paused = ui.reduced;
            d.paws = false;
        }
        d.poses.reset();
        ui.forget();
        ui.again();
        return;
    }
    const Look outer = ui.look;
    if (d.dressed->name != d.base) {
        // Until the other one is there he stays as he is.
        const auto *file = CatFile::named(d.base);
        if (const auto next = file ? file->fetch() : nullptr)
            d.dressed = next, d.yaw = -.47;
        else if (file && file->opens())
            ui.again(.01);
        else {
            d.base = d.dressed->name;
            d.profile.finish.selectLook(nullptr);
        }
    }
    try {
        d.dressed = customized(d.dressed, d.profile, d.mesh);
    } catch (const std::exception &e) {
        house.issue(wide(e.what()));
        d.base = d.dressed->name;
        d.profile.movement.reset();
    }
    const Finish before = d.profile.finish;
    const bool made_ = !d.fresh && prefs.profile(d.who).isMade();
    const bool compact = all.w < 815;
    const double w = std::min(all.w - (compact ? 26 : 36), 1120.), h = std::min(all.h - 76, 600.);
    const double form = std::max(compact ? 478. : 502., std::min(624., w * .63)),
                 gap = compact ? 12 : 18;
    const double left = (all.w - w) * .5, top_ = 58 + (all.h - h - 76) * .5;
    const Box card{left + w - form, top_, form, h};
    const double rail = compact ? 111 : 123, padding = compact ? 11 : 14;
    Box inner{card.x + rail + padding, card.y + 15, form - rail - padding * 2, h - 30};
    ui.enabled = mixing.row < 0 && !d.leaving && !d.guide && !d.wanted;
    // The right end of the title bar always belongs to Windows.
    const wstring title = d.duplicate ? L"New copy" : d.fresh ? (d.mesh ? L"Import a pet" : L"Create " + speciesInfo(d.dressed->family).withArticle()) : L"Customize";
    double x = all.w - 3 * buttonWide - 12;
    top.clear();
    const auto action = [&](const char *key, Press style, const wchar_t *text, Icon icon,
                            const wchar_t *hint) {
        const double wide = ui.widthOf(style, text, icon);
        const Box b{x - wide, 10, wide, 36};
        top.push_back(b);
        x = b.x - (compact ? 5 : 7);
        ui.describe(id(key), b, *text ? text : hint);
        return ui.press(id(key), b, style, text, icon, hint);
    };
    bool save = action("done tailoring", {Press::Strong, 36, compact ? 14. : 19., 15, 800},
                       d.fresh ? L"Create" : L"Done", Icon::None, L"Save this pet");
    bool leave_ = action("cancel", {Press::Pale, 36, compact ? 13. : 17., 15, 750}, L"Cancel",
                         Icon::None, L"Discard your changes");
    ui.fill({x - 3, 17, 1, 22}, ui.look.groove());
    x -= 11;
    const Press tool = Press::bare(36, 15);
    if (action("pet guide", tool, L"", Icon::Question,
               L"Make a model or copy instructions for an AI assistant")) {
        d.guide = true;
        d.copied = false;
    }
    if (made_ && action("remove", tool, L"", Icon::Bin, L"Remove this custom pet"))
        d.leaving = true;
    if (!d.fresh && action("duplicate draft", tool, L"", Icon::Copy, L"Make a copy")) {
        d.fresh = d.duplicate = true;
        d.profile.base = d.base;
        d.profile.nickname = prefs.newName();
        d.profile.made = 0;
        d.beforeRename.reset();
        ui.again();
    }
    const Press link = {Press::Bare, 36, 8, 14.5, 750};
    if (action("export pet", compact ? tool : link, compact ? L"" : L"Export", Icon::Export,
               L"Export pet (Ctrl+S)"))
        house.petFile(true);
    if (action("animate pet", link, L"Animate", Icon::Film,
               L"Edit poses, add keyframes or import clips"))
        animatePet();
    ui.words(title, {left + 3, 9, x - left - 8, 38}, ui.fitted(title, {19, 850}, x - left - 8, .68),
             ui.look.ink());
    const bool canChoose = d.fresh || made_;
    ui.fill(card, ui.look.card(), 26);
    ui.look = ui.look.onCard();
    ui.fill({card.x, card.y, rail, card.h}, ui.look.ink(ui.look.dark ? .024 : .035), 26);
    ui.fill({card.x + rail - 26, card.y, 26, card.h}, ui.look.card());
    ui.fill({card.x + rail - 26, card.y, 26, card.h}, ui.look.ink(ui.look.dark ? .024 : .035));
    ui.fill({card.x + rail, card.y, 1, card.h}, ui.look.ink(.1));
    const Box reset{card.x + 9, card.bottom() - 47, rail - 18, 32};
    ui.describe(id("start over"), reset, L"Reset");
    if (ui.press(id("start over"), reset, {Press::Bare, 32, 6, 13, 700}, L"Reset", Icon::Undo,
                 L"Restore the original name, appearance and shared motion")) {
        d.beforeRename.reset();
        const auto was = d.profile;
        d.profile = {};
        d.choosingMovement = false;
        d.audition = SCWalk;
        if (d.mesh) {
            d.profile.base = d.base;
            d.profile.fit = ModelFit{d.mesh->named ? SCBindNamed : SCBindAuto};
            d.profile.nickname = was.nickname;
        }
        d.before.reset();
        d.setPage = -1;
        d.looks = {};
        d.accessories = {};
        d.browsing = 0;
        if (!d.mesh && (d.fresh || made_))
            d.profile.nickname = d.fresh ? prefs.newName() : prefs.called(d.who);
        d.yaw = facing;
        d.reaction = 0;
        d.paws = false;
        d.offer = 0;
        ui.reveal(id("maker colors"), 0, 0, inner.h);
        ui.reveal(id("maker body"), 0, 0, inner.h);
        ui.again();
    }
    struct Section {
        Sheet key;
        const wchar_t *name;
        Icon icon;
    };
    vector<Section> sections;
    if (d.mesh)
        sections.push_back({Sheet::Model, L"Model", Icon::Grid});
    else {
        if (canChoose)
            sections.push_back({Sheet::Looks, L"Looks", Icon::Paw});
        sections.push_back({Sheet::Features, L"Shape", Icon::Copy});
        sections.push_back({Sheet::Colours, L"Colors", Icon::Palette});
        sections.push_back({Sheet::Details, L"Details", Icon::Sparkle});
        sections.push_back({Sheet::Outfit, L"Outfit", Icon::Shirt});
        if (d.dressed->costumesAllowed())
            sections.push_back({Sheet::Memes, L"Sets", Icon::Layers});
    }
    sections.push_back({Sheet::Personality, L"Motion", Icon::Motion});
    const Sheet was = d.sheet;
    vector<Box> boxes;
    int currentSection = -1;
    double y = card.y + 15;
    for (const auto &part : sections) {
        if (part.key == Sheet::Personality || part.key == Sheet::Outfit) {
            ui.fill({card.x + 18, y + 7, rail - 36, 1}, ui.look.ink(.16));
            y += 15;
        }
        if (part.key == d.sheet && !d.choosingMovement)
            currentSection = int(boxes.size());
        const double pad = compact ? 8 : 10;
        boxes.push_back({card.x + pad, y, rail - 2 * pad, compact ? 34. : 38.});
        y += boxes.back().h + 4;
    }
    const int section = ui.choice(
        id("sheets"), boxes, currentSection,
        [&](int i, const Box &b, bool on, double lit, bool focused) {
            const auto &part = sections[i];
            const Colour fg = on ? ui.look.onStrong() : ui.look.ink();
            ui.fill(b, on ? ui.look.strong() : ui.look.ink(.11 * lit), 11);
            ui.icon(part.icon, {b.x + 17, b.middle().y}, 17.5, fg);
            ui.words(part.name, {b.x + 32, b.y, b.w - 35, b.h}, {compact ? 13. : 14., 750}, fg);
            if (focused)
                ui.focusRing(b, 11, 0);
            ui.describe(Ui::choiceKey(id("sheets"), i), b, part.name, Ui::Role::Tab, on, id("sheets"));
        },
        {}, 1);
    if (section >= 0) {
        d.sheet = sections[section].key;
        d.choosingMovement = false;
    } else if (!d.choosingMovement)
        d.sheet = sections.front().key;
    if (d.sheet != was) {
        if (d.sheet == Sheet::Looks)
            d.looks.reveal = true;
        if (d.sheet == Sheet::Outfit)
            d.accessories.reveal = true;
        d.reaction = 0;
        d.paws = false;
        d.yaw = d.sheet == Sheet::Personality ? -1.16
                : d.sheet == Sheet::Outfit    ? facingFor(d.rack)
                : d.sheet == Sheet::Features  ? -.88
                                              : -.38;
        ui.again();
    }
    if (!d.mesh && !d.choosingMovement &&
        (d.sheet == Sheet::Features || d.sheet == Sheet::Colours || d.sheet == Sheet::Outfit)) {
        const bool color = d.sheet == Sheet::Colours, face = d.sheet == Sheet::Features;
        const auto tab = color ? CreatorRoom::Paint : face ? CreatorRoom::Face : CreatorRoom::Wearables;
        const wchar_t *title = color ? L"Paint markings" : face ? L"Face studio" : L"Make an accessory";
        const wchar_t *detail = color ? L"Brushes, stamps and layers" : face ? L"Sculpt, 3D parts and frames" : L"Fit and layer parts";
        const auto key = id("open creator", tab);
        // At minimum height the full-width action would cover the captions
        // in the third row of Pieces. Use the open space above Reset there.
        const bool beside = tab == CreatorRoom::Wearables && inner.h < 436;
        const double gapAboveReset = reset.y - boxes.back().bottom();
        const double buttonHeight = std::min(46., gapAboveReset - 8);
        const Box entry = beside ? Box{reset.x, boxes.back().bottom() + (gapAboveReset - buttonHeight) / 2.,
                                       reset.w, buttonHeight}
                                 : Box{inner.x, inner.y, inner.w, 39};
        ui.describe(key, entry, title);
        if (ui.press(key, entry, {Press::Pale, entry.h, 8, 14, 720, false, false, 12},
                     [&](const Box &b, Colour fg) {
                         if (beside) {
                             ui.icon(Icon::Plus, {b.x + 14, b.middle().y}, 14, fg);
                             const Box line{b.x + 25, b.middle().y - 15, b.w - 28, 15};
                             ui.words(L"Make an", line, {12.5, 740}, fg);
                             ui.words(L"accessory", line.moved(0, 15), {12.5, 740}, fg);
                             return;
                         }
                         ui.icon(color ? Icon::Pencil : face ? Icon::Paw : Icon::Shirt, {b.x + 21, b.middle().y}, 18, fg);
                         const double width = ui.wide(title, {14.5, 820});
                         ui.words(title, {b.x + 39, b.y, width, b.h}, {14.5, 820}, fg);
                         const Box text{b.x + 51 + width, b.y, b.w - width - 84, b.h};
                         ui.words(detail, text, ui.fitted(detail, {12.5, 560}, text.w, .8), ui.look.soft());
                         ui.icon(Icon::Next, {b.right() - 15, b.middle().y}, 13, fg);
                     }) && d.dressed->name == d.base) {
            try {
                d.silence();
                const auto keyName = d.fresh ? L"new-" + d.profile.nickname : d.who;
                d.workshop = std::make_unique<CreatorRoom>(d.dressed, d.profile, keyName, prefs.modelDirectory, tab,
                                  d.fresh && !d.profile.nickname.empty() ? d.profile.nickname : prefs.newName(), &prefs.swatches);
                ui.forget();
                ui.again();
                ui.look = outer;
                return;
            } catch (const std::exception &e) { house.issue(wide(e.what())); }
        }
        if (!beside) {
            inner.y += 48;
            inner.h -= 48;
        }
    }
    if (d.choosingMovement)
        movement(inner);
    else
        switch (d.sheet) {
        case Sheet::Model:
            fitModel(inner);
            break;
        case Sheet::Looks:
            looks(inner);
            break;
        case Sheet::Features:
            features(inner);
            break;
        case Sheet::Colours:
            colours(inner);
            break;
        case Sheet::Details:
            details(inner);
            break;
        case Sheet::Outfit:
            outfit(inner);
            break;
        case Sheet::Memes:
            sets(inner);
            break;
        case Sheet::Personality:
            personality(inner);
            break;
        }
    ui.look = outer;
    preview({left, top_, w - form - gap, h});
    if (d.wanted) {
        confirmLook();
        return;
    }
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
            case 14:
                f.glintColor = dye;
                if (!f.glint) f.glint = Finish::Shine;
                break;
            case 15:
                f.tipColor = dye;
                if (!f.tip) f.tip = Finish::Tip;
                break;
            case 16: f.groom.pigment = dye; break;
            default:
                if (row >= Draft::regionRow && row < Draft::regionRow + FurColors::Count)
                    f.regions[row - Draft::regionRow] = dye;
                else
                    f.fabric = dye;
            }
        }
    } else if (d.guide) {
        ui.enabled = true;
        const Box in = ui.card(L"Make a pet", all, 480, 398, d.guide, true);
        const wchar_t *titles[] = {L"Start with a pet", L"Bring your own model or moves", L"Share your design"};
        const wchar_t *lines[] = {
            L"Choose + or Make a copy in Pets. Use Moves like to try a different walk, voice, greeting and treat.",
            L"Drop a standing GLB or OBJ into Shadow. Use Animate to edit poses or add clips from a GLB or another pet.",
            L"Export a .shadowpet file with the look, actions and imported model. Your recipient can get any missing body in Pet library."};
        for (int i = 0; i < 3; ++i) {
            const double line = in.y + 86 * i;
            ui.words(titles[i], {in.x, line, in.w, 23}, {16, 800}, ui.look.ink());
            ui.paragraph(lines[i], {in.x, line + 25, in.w, 60}, {14, 500}, ui.look.ink(.86));
        }
        if (ui.press(id("copy guide"), {in.x, in.bottom() - 38, in.w, 38}, Press::pale(38),
                     d.copied ? L"Instructions copied" : L"Copy instructions for an AI assistant")) {
            d.copied = Ui::copyText(wide(exchange::guide().c_str()));
            if (!d.copied)
                house.issue(L"Windows couldn’t copy the guide. Try again in a moment.");
        }
        ui.level = 0;
        ui.look = outer;
        return;
    } else if (d.leaving)
        return farewell();
    else if (ui.take(VK_ESCAPE)) {
        if (d.choosingMovement) {
            d.choosingMovement = false;
            ui.again();
        } else
            leave_ = true;
    }
    else if (ui.take(VK_RETURN))
        save = true;
    auto &f = d.profile.finish;
    if (f.hasSet() && f != before) {
        if (was == Sheet::Colours && (f.coat != before.coat || f.eyes != before.eyes ||
                                      f.otherEye != before.otherEye || f.regions != before.regions))
            f.ownMemeCoat = true;
    }
    if (save)
        done();
    else if (leave_) {
        d.discardBackup();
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
    const wstring name = prefs.called(d.who), says = L"The original pet and your other designs will stay in Pets.";
    const Type small_{15, 500};
    const double wide = 420, high = ui.high(says, small_, wide - 40);
    const Box in = ui.card(L"Remove " + name + L" from Pets?", all, wide, 64 + high + 20 + 40 + 18, open, false);
    ui.paragraph(says, {in.x, in.y, in.w, high}, small_, ui.look.ink(.84));
    const Press pale = Press::pale(40), strong = Press::strong(40);
    const wstring remove = wstring(L"Remove ") + appearanceNoun(d.dressed->name, speciesInfo(d.dressed->family).noun);
    const double w = ui.widthOf(strong, remove), c = ui.widthOf(pale, L"Cancel"), y = in.bottom() - 40;
    const Box stay{in.right() - w - 8 - c, y, c, 40};
    ui.describe(id("stay"), stay, L"Cancel");
    if (ui.press(id("stay"), stay, pale, L"Cancel"))
        open = false;
    const Box go{in.right() - w, y, w, 40};
    ui.describe(id("go"), go, L"Remove " + name + L" from Pets");
    const bool gone = ui.press(id("go"), go, strong, [&](const Box &, Colour) {
        const double lit = ui.lit(id("go", 1), ui.over(go));
        ui.fill(go, {float(mix(.77, .85, lit)), float(mix(.17, .24, lit)), float(mix(.11, .18, lit)), 1}, 20);
        ui.words(remove, go, {strong.size, strong.weight}, {1, 1, 1, 1}, Side::Middle);
    });
    ui.look = outer;
    ui.level = 0;
    d.leaving = open;
    if (!gone)
        return;
    portraits.erase(d.who);
    portraits.erase(L"album/" + d.who);
    if (prefs.profile(d.who).fit)
        exchange::forget(d.who, prefs.modelDirectory);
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
    const bool canChoose = d.fresh || prefs.profile(d.who).isMade();
    const double extra = canChoose ? 140 : 106, side = std::min(b.w, b.h - extra);
    const double y = b.middle().y - (side + extra) * .5;
    const Box heading{b.x, y, b.w, 38}, plate{b.middle().x - side / 2, y + 47, side, side};
    const Spot m = plate.middle();
    const auto rename = id("rename pet");
    if (d.beforeRename) {
        const auto key = id("nickname");
        ui.describe(key, heading, L"Pet name", Ui::Role::Edit);
        const bool cancel = ui.selected(key) && ui.take(VK_ESCAPE);
        const auto typedName =
            ui.field(key, heading, d.profile.nickname, d.base, {21, 750}, Profile::longest);
        if (cancel || typedName.done || !ui.selected(key)) {
            if (cancel)
                d.profile.nickname = *d.beforeRename;
            d.beforeRename.reset();
            if (cancel || typedName.done)
                ui.focusKey(rename, false);
            ui.again();
        }
    } else {
        ui.describe(rename, heading, L"Rename " + name);
        if (ui.press(rename, heading, {Press::Bare, 38, 10, 16, 700, false, false, 10},
                     [&](const Box &at, Colour) {
                         const auto type = ui.fitted(name, {28, 850, -.7}, at.w - 38, .3);
                         const double wide = ui.wide(name, type);
                         const Box title{at.middle().x - (wide + 22) * .5, at.y, wide, at.h};
                         ui.words(name, title, type, ui.look.dark ? ui.look.strong() : ui.look.ink());
                         ui.icon(Icon::Pencil, {title.right() + 14, at.middle().y}, 15, ui.look.soft());
                     })) {
            d.beforeRename = d.profile.nickname;
            ui.focusKey(id("nickname"));
        }
        ui.help(rename, heading, L"Edit pet name");
    }
    home.paint(ui, Home::Fitting, plate, prefs.playScene, {side / 2, side * .85}, side / 468,
               side * .18);
    if (canChoose) {
        const Box moves{b.x, plate.bottom() + 54, b.w, 32};
        auto kind = wstring(speciesInfo(d.dressed->movement()).noun);
        kind.front() = wchar_t(std::towupper(kind.front()));
        const auto text = L"Moves like " + kind;
        ui.describe(id("movement menu"), moves, text, Ui::Role::Check, d.choosingMovement);
        if (ui.press(id("movement menu"), moves,
                     {Press::Bare, 32, 0, 14, 700, false, d.choosingMovement, 11},
                     [&](const Box &at, Colour c) {
                         const double w = ui.wide(text, {14, 750});
                         ui.words(text, at.moved(-8, 0), {14, 750}, c, Side::Middle);
                         ui.icon(d.choosingMovement ? Icon::Up : Icon::Down,
                                 {at.middle().x + w * .5 + 3, at.middle().y}, 12, c);
                     })) {
            d.choosingMovement = !d.choosingMovement;
            d.reaction = 0;
            ui.again();
        }
        ui.help(id("movement menu"), moves, L"Choose a walk, voice, greeting and treat");
    }
    const bool audition = d.sheet == Sheet::Model || d.sheet == Sheet::Personality || d.choosingMovement;
    const int clip = audition ? d.audition : d.sheet == Sheet::Outfit        ? d.rack == Rack::Sets || d.rack == Rack::Clothes || d.rack == Rack::Back ? SCIdle : SCSit
                     : d.sheet == Sheet::Looks       ? SCSit
                                                     : SCIdle;
    if (clip != d.clip)
        d.clip = clip, d.phase = Framing::first(clip);
    // By the hand, and by the keyboard once it is on it.
    const Id one = id("turntable");
    const bool there = ui.over(plate);
    if (there && (ui.in.pressed & SCPrimary) && !ui.caught())
        d.turning = true, d.yawFrom = d.yaw, d.xFrom = ui.in.at.x;
    if (d.turning) {
        d.yaw = d.yawFrom + 2 * pi * (ui.in.at.x - d.xFrom) / side;
        d.turning = (ui.in.held & SCPrimary) != 0;
        ui.again();
    }
    if (!d.turning)
        ui.help(one, plate, L"Drag to turn " + name);
    const bool pads = d.paws && !d.mesh && d.sheet == Sheet::Colours && !audition;
    if (clip != SCIdle || d.sheet != Sheet::Colours || audition)
        d.offer = 0;
    const bool plays = !d.paused && !pads;
    const bool audible = plays && prefs.sound && !ui.reduced && d.reaction && clip == SCIdle;
    if (!audible)
        d.silence();
    const double dt = std::clamp(now - d.last, 0., .08);
    d.last = now;
    if (pads || d.offer > 0) {
        if (ui.reduced || d.paused || !prefs.enabled)
            d.offer = pads ? 1. : 0.;
        else
            d.offer = std::clamp(d.offer + dt * (pads ? 1. / .56 : -1. / .36), 0., 1.);
        d.phase = .062;
        if (!pads || d.offer < 1.)
            ui.again(1. / 60);
    } else if (plays) {
        d.phase = std::fmod(d.phase + dt * d.profile.motion.value_or(prefs.shared).speed / sc_clip(clip).seconds, 1.);
        ui.again(clip == SCWalk ? 0 : 1 / 30.);
    }
    d.framing.look(*d.dressed, clip, d.yaw, clip == SCIdle ? d.reaction : SCFlourishNone);
    SCPortrait p{};
    if (pads || d.offer > 0)
        sc_model_beans(d.dressed->motion(), d.offer, d.yaw, d.framing.scale * side * k, &p);
    else
        sc_model_portrait(d.dressed->motion(), clip, d.phase, d.yaw, d.framing.scale * side * k, &p);
    if (d.reaction && d.progress < 1 && clip == SCIdle && !pads && d.offer <= 0) {
        if (plays) {
            d.progress = std::min(1., d.progress + dt * d.profile.motion.value_or(prefs.shared).speed / std::max(.01, sc_flourish_seconds(d.reaction)));
            const auto cue = d.beats.accent(d.reaction, d.progress);
            if (audible && cue != Noise::None) {
                d.heard |= Foley::play(cue, prefs.effectsVolume, true, 1., d.fresh ? L"" : d.who);
            }
        }
        sc_model_flourish(d.dressed->motion(), d.reaction, d.progress, -1, d.phase, d.yaw, d.framing.scale * side * k, &p);
    }
    const RECT within{LONG(plate.x * k), LONG(plate.y * k), LONG(plate.right() * k), LONG(plate.bottom() * k)};
    ui.lift();
    studio.draw(*d.dressed, p, *ui.page, (plate.x + d.framing.middle.x * side) * k, (plate.y + d.framing.middle.y * side) * k, !d.dressed->paleLine, true, &within);
    ui.lower();
    const Press disc = [] { Press s = Press::disc(40); s.size = 15; return s; }();
    const double row = plate.bottom() + 9,
                 x = m.x - 20 - (audition ? std::min(57., (b.w - 144) * .5) : 0);
    ui.describe(id("turn left"), {x - 52, row, 40, 40}, L"Turn left");
    ui.describe(id("turn right"), {x + 52, row, 40, 40}, L"Turn right");
    ui.describe(id("still"), {x, row, 40, 40}, plays ? L"Pause preview" : L"Play preview");
    if (ui.press(id("turn left"), {x - 52, row, 40, 40}, disc, L"", Icon::Undo, L"Turn left"))
        d.yaw -= pi / 6;
    if (ui.press(id("still"), {x, row, 40, 40}, disc, L"", plays ? Icon::Pause : Icon::Play, plays ? L"Pause preview" : L"Play preview"))
        d.paws ? d.paws = false : d.paused = !d.paused;
    if (ui.press(id("turn right"), {x + 52, row, 40, 40}, disc, L"", Icon::Redo, L"Turn right"))
        d.yaw += pi / 6;
    if (audition) {
        vector<wstring> titles;
        int selected = 0;
        for (int sample = 0; sample < SCClipCount; ++sample) {
            if (d.audition == sample)
                selected = int(titles.size());
            titles.emplace_back(wide(sc_model_clip(d.dressed->motion(), sample).title));
        }
        const Box action{x + 101, row + 3, std::min(105., b.right() - x - 101), 34};
        ui.describe(id("audition"), action, L"Preview action");
        if (ui.press(id("audition"), action, Press::pill(), [&](const Box &q, Colour c) {
                const auto &word = titles[size_t(selected)];
                ui.words(word, {q.x + 7, q.y, q.w - 25, q.h}, ui.fitted(word, {13, 700}, q.w - 25, .65), c, Side::Middle);
                ui.icon(Icon::Down, {q.right() - 14, q.middle().y}, 10, c);
            })) {
            const int next = house.audition(titles);
            if (next >= 0 && next < SCClipCount) {
                d.audition = next;
                d.paused = d.paws = false;
                d.phase = 0;
                d.reaction = 0;
                ui.again();
            }
        }
    }
}

bool Pages::blend() {
    ui.enabled = true;
    bool open = true;
    const Tone before = mixing.tone;
    const auto key = id("palette", mixing.row);
    const bool picked = draft || editing
        ? picker.draw(ui, key, mixing.well, mixing.tone, open, prefs.swatches, house.changed, editing)
        : ui.palette(key, mixing.well, mixing.tone, open);
    const bool other = picked && !(before == mixing.tone);
    if (!open)
        mixing.row = -1;
    ui.enabled = true;
    return other;
}
/// One thing that can be dyed: the way it came, seven colours that go well with it, and any other.
bool Pages::dyes(int row, const Box &b, const wchar_t *name, int family, Finish::Dye &dye, uint32_t original) {
    const auto &those = swatches[family];
    const bool own = family != Fabric; // there is nothing it had before
    constexpr double gap = 4, well = 32;
    const double side = std::clamp((b.w - (draft && draft->sheet == Sheet::Colours ? 157 : 128)) / 8., 20., 26.);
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
        ui.describe(Ui::choiceKey(id("dye", row), i), at, help_[i], Ui::Role::Option, on,
                    id("dye", row));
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
    ui.describe(one, w, L"Mix a custom color for " + small);
    ui.help(one, w, L"Any color for the " + small);
    if (fired) {
        mixing = {row, c, w};
        picked = true;
    }
    if (picked)
        ui.again();
    return picked;
}
void Pages::previewMeme(const Costume *style) {
    auto &d = *draft;
    d.yaw = style ? style->heading : -.38;
    d.reaction = style && !ui.reduced ? style->kind : 0;
    if (d.reaction)
        note("costume preview %d", d.reaction);
    d.dressed = dressed(d.dressed, d.profile.finish);
    d.replay();
    d.paws = false;
    if (d.reaction)
        d.paused = false;
    ui.again();
}

namespace {
// Only the cards use tight ink bounds. The turntable uses one steady camera.
Art croppedCard(Ui &ui, const vector<uint8_t> &image, int width, bool padded) {
    int x0 = width, y0 = width, x1 = -1, y1 = -1;
    for (int y = 0; y < width; ++y)
        for (int x = 0; x < width; ++x)
            if (image[(y * width + x) * 4 + 3] > 16) {
                x0 = std::min(x0, x); x1 = std::max(x1, x);
                y0 = std::min(y0, y); y1 = std::max(y1, y);
            }
    if (x1 < x0 || y1 < y0 || (padded && (x0 < 9 || y0 < 9 || x1 >= width - 9 || y1 >= width - 9)))
        return {};
    x0 = std::max(0, x0 - 7); y0 = std::max(0, y0 - 7);
    x1 = std::min(width, x1 + 8); y1 = std::min(width, y1 + 8);
    return ui.art(image.data() + (y0 * width + x0) * 4, x1 - x0, y1 - y0, width * 4, 2, .5, .5);
}
} // namespace

void Pages::sets(const Box &area) {
    auto &d = *draft;
    auto &f = d.profile.finish;
    if (!d.dressed->costumesAllowed())
        return;
    vector<const Costume *> choices;
    for (const auto &style : costumes)
        if (style.family == d.dressed->family)
            choices.push_back(&style);
    if (choices.empty())
        return;
    wholeSets({area.x, area.y, area.w, area.h - 41}, choices);
    const Box row{area.x, area.bottom() - 33, area.w, 32};
    if (!f.hasSet()) {
        ui.words(L"Choose a set to try its reaction.", row, {14, 600}, ui.look.soft(), Side::Middle);
        return;
    }
    const auto *active = costume(f.setAction(), d.dressed->family);
    const Box replay{row.right() - 96, row.y, 96, 32};
    const Box remove{(active ? replay.x - 7 : row.right()) - 100, row.y, 100, 32};
    if (active) {
        const bool enabled = ui.enabled;
        ui.enabled = enabled && !ui.reduced;
        ui.describe(id("replay costume"), replay, wstring(L"Replay ") + active->action);
        if (ui.press(id("replay costume"), replay, Press::strong(32), L"Replay"))
            previewMeme(active);
        ui.enabled = enabled;
        ui.toggle(id("my colors"), {row.x, row.y + 16}, L"My colors", {13.5, 700}, f.ownMemeCoat);
        ui.describe(id("my colors"), {row.x, row.y, 107, 32}, L"My colors", Ui::Role::Check, f.ownMemeCoat);
    } else {
        ui.words(L"Mixed outfit · regular greeting", {row.x, row.y, row.w - 105, 32}, {13, 650}, ui.look.soft());
    }
    ui.describe(id("remove costume"), remove, L"Take off set and restore the regular outfit");
    if (ui.press(id("remove costume"), remove, Press::pale(32), L"Take off")) {
        f.wearMeme(nullptr);
        previewMeme(nullptr);
    }
}

void Pages::setPieces(const Box &area) {
    auto &d = *draft;
    auto &f = d.profile.finish;
    const auto items = f.wearing();
    struct Piece {
        const Costume *style;
        int slot;
    };
    vector<Piece> pieces;
    vector<CreatorGrid::Entry> entries;
    for (const auto &style : costumes) {
        if (style.family != d.dressed->family)
            continue;
        const auto required = selection(sc_set_all(style.kind));
        const auto progress = std::to_wstring(std::count(items.begin(), items.end(), style.kind)) +
                              L"/" +
                              std::to_wstring(std::count(required.begin(), required.end(), style.kind));
        for (int slot = SCSetHead; slot <= SCSetNeck; ++slot) {
            const char *name = sc_set_piece_name(style.kind, slot);
            if (!name)
                continue;
            const wstring search =
                wstring(pieceSlots[slot].title) + L" " + style.title + L" " + style.action;
            pieces.push_back({&style, slot});
            entries.push_back({id("set piece", style.kind * 8 + slot), wide(name),
                               wstring(style.title) + L" · " + progress, search,
                               items[slot] == style.kind});
        }
    }
    if (entries.empty())
        return;
    // Cache by body and plain outfit, independent of search and checked
    // state. Only render thumbnails that have actually entered the viewport.
    const Finish clean = f.in({});
    auto &cache = d.pieces;
    if (cache.body != d.dressed->body || cache.on != clean || cache.pictures.size() != entries.size()) {
        cache.pictures.assign(entries.size(), {});
        cache.on = clean;
        cache.body = d.dressed->body;
    }
    const Box grid{area.x, area.y, area.w, area.h - 36};
    const int change = d.accessories.draw(ui, grid, true, entries, [&](int i, Spot at, double size) {
        auto &picture = cache.pictures[i];
        const auto [style, slot] = pieces[i];
        if (!picture) {
            ui.lift();
            constexpr int pixels = 384;
            vector<uint8_t> data(pixels * pixels * 4);
            Finish one = clean;
            one.equip(slot, style);
            one.ownMemeCoat = true;
            const auto actor = dressed(d.dressed, one);
            if (slot <= SCSetBack) {
                auto page = studio.canvas({pixels, pixels});
                for (double zoom : {1.5, 1.05, .70}) {
                    if (page && studio.piece(*actor, slot, *page, zoom) &&
                        studio.read(*page, page->size, data.data(), pixels * 4)) {
                        picture = croppedCard(ui, data, pixels, true);
                        if (picture)
                            break;
                    }
                }
            }
            if (!picture) {
                const auto body = sample(*actor, slot == SCSetNeck ? SCSit : SCIdle, pieceSlots[slot].yaw, pixels);
                if (body && studio.read(*body, body->size, data.data(), pixels * 4))
                    picture = croppedCard(ui, data, pixels, false);
            }
            ui.lower();
        }
        if (picture)
            ui.place(picture, at,
                     std::min((size + (grid.h < 237 ? 2 : 18)) / picture.w, size / picture.h));
    });
    if (change >= 0) {
        const auto [style, slot] = pieces[change];
        d.browsing = style->kind;
        f.equip(slot, items[slot] == style->kind ? nullptr : style);
        previewMeme(f.setAction() == style->kind ? style : nullptr);
        if (!d.reaction)
            d.yaw = pieceSlots[slot].yaw;
    }
    const auto wearing = f.wearing();
    const auto n = std::count_if(wearing.begin(), wearing.end(), [](int v) { return v != 0; });
    const Box row{area.x, area.bottom() - 30, area.w, 30};
    if (!n) {
        ui.words(L"Match a complete set to unlock its reaction.", row, {13, 600}, ui.look.soft(),
                 Side::Middle);
        return;
    }
    if (std::find(wearing.begin(), wearing.end(), d.browsing) == wearing.end() || !d.browsing)
        d.browsing = *std::find_if(wearing.begin(), wearing.end(), [](int v) { return v != 0; });
    const auto *shown = costume(d.browsing, d.dressed->family);
    const auto *active = costume(f.setAction(), d.dressed->family);
    const bool mixed = shown && std::count(wearing.begin(), wearing.end(), d.browsing) < n;
    const Box clear{row.right() - 78, row.y, 78, 30}, remove{clear.x - 103, row.y, 97, 30};
    const double width = (mixed ? remove.x : clear.x) - row.x - 5;
    const wstring label = active ? active->action : mixed ? L"Mixed outfit" : L"Match all pieces";
    ui.words(label, {row.x, row.y, width, 30}, ui.fitted(label, {13, 700}, width, .8), ui.look.soft());
    if (mixed) {
        const wstring action = wstring(L"Remove only ") + shown->title + L" pieces";
        ui.describe(id("remove set pieces"), remove, action);
        if (ui.press(id("remove set pieces"), remove, Press::pill(6, 13), L"Remove set", Icon::None,
                     action)) {
            for (int slot = SCSetHead; slot <= SCSetNeck; ++slot)
                if (wearing[slot] == shown->kind)
                    f.equip(slot, nullptr);
            previewMeme(nullptr);
        }
    }
    ui.describe(id("clear pieces"), clear, L"Remove all set pieces");
    if (ui.press(id("clear pieces"), clear, Press::pill(6, 13), L"Clear all")) {
        f.wearMeme(nullptr);
        previewMeme(nullptr);
    }
}

void Pages::wholeSets(const Box &b, const vector<const Costume *> &choices) {
    auto &d = *draft;
    auto &f = d.profile.finish;
    vector<wstring> hints;
    vector<Box> boxes;
    int current = -1;
    const int columns = woodland(d.dressed->family) ? (choices.size() > 4 ? 3 : 2) : 4;
    const int rows = (int(choices.size()) + columns - 1) / columns;
    const double gap = 8, wide = (b.w - (columns - 1) * gap) / columns, height = (b.h - gap * (rows - 1)) / rows;
    for (int i = 0; i < int(choices.size()); ++i) {
        const auto &style = *choices[i];
        if (style.kind == f.setAction())
            current = i;
        hints.push_back(wstring(L"Wear ") + style.title + L" and try " + style.action);
        boxes.push_back({b.x + (i % columns) * (wide + gap), b.y + (i / columns) * (height + gap), wide, height});
    }
    // Render each tile on the current pet once per change of coat, body or scale.
    // Selecting a different card only restarts the large preview.
    const double side = std::max(1., std::min(height - 43, wide - 12));
    constexpr int pixels = 348;
    auto &cache = d.costumes;
    Finish recipe = f;
    recipe.meme = 0;
    recipe.pieces = {};
    recipe.regularReaction = false;
    if (cache.body != d.dressed->body || cache.on != recipe || cache.pictures.size() != choices.size()) {
        cache.pictures.assign(choices.size(), {});
        cache.body = d.dressed->body;
        cache.on = recipe;
    }
    if (std::any_of(cache.pictures.begin(), cache.pictures.end(), [](const Art &a) { return !a; })) {
        ui.lift();
        auto page = studio.canvas({pixels, pixels});
        vector<uint8_t> data(pixels * pixels * 4);
        for (size_t i = 0; i < choices.size(); ++i) {
            if (cache.pictures[i])
                continue;
            const auto &style = *choices[i];
            recipe.wearMeme(&style);
            const auto pet = dressed(d.dressed, recipe);
            if (!page)
                break;
            SCPortrait p{};
            const double size = pixels * .625;
            sc_model_flourish(pet->motion(), style.kind, style.moment, -1, .06, style.heading, size, &p);
            studio.clear(*page);
            if (!studio.draw(*pet, p, *page, .5 * pixels, pixels * sc_pivot_y(), !pet->paleLine) ||
                !studio.read(*page, page->size, data.data(), pixels * 4))
                continue;
            cache.pictures[i] = croppedCard(ui, data, pixels, false);
        }
        ui.lower();
    }
    const int next = ui.choice(id("full sets"), boxes, current, [&](int i, const Box &at, bool on, double lit, bool focus) {
        const auto &style = *choices[size_t(i)];
        ui.describe(Ui::choiceKey(id("full sets"), i), at, wstring(style.title) + L", " + style.action, Ui::Role::Option, on, id("full sets"));
        ui.fill(at, on ? ui.look.full() : mix(ui.look.pale(), ui.look.paleLit(), lit), 17);
        if (on)
            ui.edge(at.in(1), ui.look.strong(), 2, 16);
        const bool multiline = style.kind == SCFlourishFetch && at.w < 115;
        const double picture = std::max(1., multiline ? side - 12 : side);
        if (const auto &image = cache.pictures[size_t(i)])
            ui.place(image, {at.middle().x, at.y + (height - (multiline ? 53 : 41)) / 2}, std::min((at.w - 12) / image.w, picture / image.h));
        if (multiline) {
            ui.words(L"No Take,", {at.x, at.bottom() - 53, at.w, 15}, {12, 800}, ui.look.ink(), Side::Middle);
            ui.words(L"Only Throw", {at.x, at.bottom() - 39, at.w, 15}, {12, 800}, ui.look.ink(), Side::Middle);
        } else
            ui.words(style.title, {at.x, at.bottom() - 41, at.w, 19},
                     ui.fitted(style.title, {15, 800}, at.w - 8, .64), ui.look.ink(), Side::Middle);
        ui.words(style.action, {at.x, at.bottom() - 23, at.w, 16}, ui.fitted(style.action, {12.5, 600}, at.w - 10, .76), ui.look.ink(.78), Side::Middle);
        if (on) {
            const Spot check{at.right() - 17, at.y + 17};
            ui.disc(check, 8.5, ui.look.strong());
            ui.icon(Icon::Check, check, 10, ui.look.onStrong());
        }
        if (focus)
            ui.focusRing(at, 17, 1.5);
    }, hints, columns);
    if (next >= 0 && current != next) {
        const auto *selected = choices[size_t(next)];
        d.browsing = selected->kind;
        f.wearMeme(selected);
        previewMeme(selected);
    }
}

void Pages::details(const Box &b) {
    Draft &d = *draft;
    Finish &f = d.profile.finish;
    const auto was = f;
    const auto *worn = d.dressed->costumesAllowed() ? costume(f.setAction(), d.dressed->family) : nullptr;
    const bool compact = b.h < 302 || worn;
    const double gap = compact ? 3. : 6.;
    double y = b.y;
    const auto choose = [&](const char *key, const wchar_t *label, const vector<wstring> &words, int value) {
        ui.words(label, {b.x, y, 48, 30}, {14, 700}, ui.look.ink());
        const int result = ui.segments(id(key), {b.x + 48, y, b.w - 48, 30}, words, value);
        y += 30 + gap;
        return result;
    };
    f.glint = Finish::Glint(choose("glint", L"Eyes", {L"Original", L"Shine", L"Star", L"Heart"}, f.glint));
    if (dyes(14, {b.x, y, b.w, 33}, L"Glint", Mark, f.glintColor, 0xfff8de) && f.glint == Finish::Natural)
        f.glint = Finish::Shine;
    if (f.glint != was.glint || f.glintColor != was.glintColor)
        d.yaw = -.05, d.reaction = 0;
    y += 33 + gap;
    f.tip = Finish::TailInk(choose("tip", L"Tail", {L"Original", L"Tip", L"Rings", L"Fade"}, f.tip));
    if (dyes(15, {b.x, y, b.w, 33}, L"Tip", Coat, f.tipColor, 0xfff2d2) && f.tip == Finish::Unpainted)
        f.tip = Finish::Tip;
    if (f.tip != was.tip || f.tipColor != was.tipColor)
        d.yaw = -1.12, d.reaction = 0;
    y += 33 + gap;
    const auto preview = [&](Greeting greeting) {
        if (ui.reduced)
            return;
        if (worn && !f.regularReaction)
            return previewMeme(worn);
        d.reaction = reaction(greeting, d.take);
        d.take = (d.take + 1) % int(std::size(surprises));
        d.yaw = d.reaction == SCFlourishShow && !canine(d.dressed->movement()) ? -.57 : d.reaction == SCFlourishPlay ? -.55 : -.17;
        d.replay();
        d.paused = d.paws = false;
        ui.again();
    };
    ui.words(L"Double-click in Pets", {b.x, y, b.w - 82, 24}, {14, 700}, ui.look.ink());
    const bool enabled = ui.enabled;
    ui.enabled = enabled && !ui.reduced;
    ui.describe(id("try greeting"), {b.right() - 82, y, 82, 24}, L"Try this greeting");
    if (ui.press(id("try greeting"), {b.right() - 82, y, 82, 24}, Press::bare(24, 13), L"Try it", Icon::Play, L"Play this reaction on the preview"))
        preview(d.profile.favorite);
    ui.enabled = enabled;
    y += 24 + gap;
    if (worn) {
        bool use = !f.regularReaction;
        ui.describe(id("costume reaction"), {b.x, y, ui.wide(worn->action, {14, 700}) + 46, 26},
                    worn->action, Ui::Role::Check, use);
        if (ui.toggle(id("costume reaction"), {b.x, y + 13}, worn->action, {14, 700}, use)) {
            f.regularReaction = !use;
            preview(d.profile.favorite);
        }
        if (use)
            return;
        y += 26 + gap;
    }
    const auto labels = greetings(d.dressed->movement());
    const double each = (b.w - 8) / 3, height = std::clamp((b.bottom() - y - 8 - (compact ? 0 : 20)) / 3, 21., 30.);
    vector<Box> slots;
    int current = 0;
    for (int i = 0; i < int(std::size(welcome)); i++) {
        slots.push_back({b.x + i % 3 * (each + 4), y + i / 3 * (height + 4), each, height});
        if (welcome[i] == d.profile.favorite)
            current = i;
    }
    const int next = ui.choice(id("favorite"), slots, current, [&](int i, const Box &at, bool on, double lit, bool focus) {
        ui.fill(at, on ? ui.look.strong() : mix(ui.look.pale(), ui.look.paleLit(), lit), height / 2);
        ui.describe(Ui::choiceKey(id("favorite"), i), at, labels[i], Ui::Role::Option, on,
                    id("favorite"));
        ui.words(labels[i], at, ui.fitted(labels[i], {13.5, 700}, at.w - 8, .8),
                 on ? ui.look.onStrong() : ui.look.ink(), Side::Middle);
        if (focus)
            ui.focusRing(at, height / 2, 1);
    }, labels, 3);
    if (next >= 0 && next != current) {
        d.profile.favorite = welcome[next];
        preview(d.profile.favorite);
    }
    if (!compact) {
        const wstring hint = L"Tap the nose for a sneeze, a paw for a high five or the tail to play.";
        ui.words(hint, {b.x, y + 3 * height + 12, b.w, 16}, ui.fitted(hint, {13, 500}, b.w, .85), ui.look.ink());
    }
}
void Pages::colours(const Box &b) {
    auto &d = *draft;
    auto &f = d.profile.finish;
    auto &r = f.regions;
    const auto *design = f.design(d.base);
    const auto other = design && design->info.iris != design->info.otherIris
                           ? Finish::Dye(design->info.otherIris) : Finish::Dye{};
    const auto look = [&](double yaw, bool pads = false) {
        d.paws = pads;
        d.yaw = yaw;
        d.reaction = 0;
        ui.again();
    };
    const auto view = id("maker colors");
    const Box body{b.x, b.y + 47, b.w, b.h - 47};
    ui.words(L"Colors", {b.x + 3, b.y, b.w - 217, 35}, {19, 850}, ui.look.ink());
    const int mode = ui.segments(id("preview paws"), {b.right() - 215, b.y, 212, 35},
                                 {L"Whole pet", L"Paw pads"}, d.paws ? 1 : 0, {Icon::None, Icon::Paw});
    const bool switched = mode != int(d.paws);
    if (switched)
        look(mode ? 0. : -.58, mode == 1);

    // A single scrolling palette. Each row is bound directly to the draft.
    const bool split = f.otherEye.has_value();
    constexpr double line = 40, header = 30, divider = 19;
    const double length = 8 + 7 * header + 6 * divider + 22 + 30 +
                          (split ? 23 : 22) * line;
    MakerList list(ui, view, d.lastColorFocus, body, length);
    const Box area = list.content();
    double y = area.y;
    const auto title = [&](int n, const wchar_t *name, bool changed) {
        if (n) {
            ui.fill({area.x, y + 8, area.w, 1}, ui.look.ink(.11));
            y += divider;
        }
        const Box at{area.x, y, area.w, header};
        y += header;
        return makerTitle(ui, id("reset color group", n), at, name, changed);
    };
    const auto row = [&](int index, const wchar_t *name, Family family, Finish::Dye &tint,
                         double yaw, uint32_t previous = 0) {
        const Box at{area.x, y, area.w, line};
        y += line;
        if (!dyes(index, at, name, family, tint, previous))
            return;
        look(yaw, index == 3);
        if (index == 14 && tint && !f.glint)
            f.glint = Finish::Shine;
        if (index == 15 && tint && !f.tip)
            f.tip = Finish::Tip;
    };
    const auto fur = [&](const wchar_t *name, FurColors::Zone zone, double yaw, Family family = Coat) {
        row(Draft::regionRow + zone, name, family, r[zone], yaw);
    };
    if (title(0, L"Coat", f.coat || r[FurColors::Light] || r[FurColors::Dark] || f.markDye)) {
        f.coat = f.markDye = r[FurColors::Light] = r[FurColors::Dark] = {};
        look(-.62);
    }
    const wstring hint = L"Pick a swatch or mix a color in the well on the right.";
    ui.words(hint, {area.x, y, area.w, 20}, ui.fitted(hint, {12.5, 600}, area.w, .8), ui.look.soft());
    y += 22;
    row(0, L"Base", Coat, f.coat, -.64, design ? design->info.coat : 0);
    fur(L"Light fur", FurColors::Light, -.56);
    fur(L"Dark fur", FurColors::Dark, -.85);
    if (f.marks != Finish::OwnMarks)
        row(8, L"Markings", Coat, f.markDye, -.5, Finish::cream);
    else {
        const wstring note = L"Choose markings in Shape to paint a pattern.";
        ui.words(note, {area.x, y, area.w, line}, ui.fitted(note, {12.5, 600}, area.w, .8), ui.look.soft());
        y += line;
    }

    if (title(1, L"Face & ears", r[FurColors::Head] || r[FurColors::Muzzle] || r[FurColors::Nose] ||
                                  r[FurColors::Ears] || r[FurColors::InnerEars])) {
        for (int i = FurColors::Head; i <= FurColors::InnerEars; ++i)
            r[i].reset();
        look(-.12);
    }
    fur(L"Head", FurColors::Head, -.21);
    fur(L"Muzzle", FurColors::Muzzle, -.14);
    fur(L"Nose", FurColors::Nose, -.08, Beans);
    fur(L"Ears", FurColors::Ears, -.54);
    fur(L"Inner ears", FurColors::InnerEars, -.12, Beans);

    if (title(2, L"Eyes", f.eyes || f.otherEye != other || f.glintColor)) {
        f.eyes = f.glintColor = {};
        f.otherEye = other;
        look(0.);
    }
    bool two = f.otherEye.has_value();
    ui.describe(id("two eyes"), {area.x, y, 170, 30}, L"Different eye colors", Ui::Role::Check, two);
    if (ui.toggle(id("two eyes"), {area.x, y + 15}, L"Different eye colors", {13.5, 600}, two)) {
        f.otherEye = two ? Finish::Dye(f.eyes == Finish::Dye(0x62c9ffu) ? 0xffb741u : 0x62c9ffu) : Finish::Dye{};
        look(0.);
    }
    y += 30;
    row(1, split ? L"Left eye" : L"Both eyes", Eyes, f.eyes, 0, design ? design->info.iris : 0);
    if (split)
        row(2, L"Right eye", Eyes, f.otherEye, 0, other.value_or(0));
    row(14, L"Glint", Mark, f.glintColor, 0, 0xfff8de);

    if (title(3, L"Body", r[FurColors::Chest] || r[FurColors::Belly] || r[FurColors::Back])) {
        r[FurColors::Chest] = r[FurColors::Belly] = r[FurColors::Back] = {};
        look(-.76);
    }
    fur(L"Chest", FurColors::Chest, -.38);
    fur(L"Belly", FurColors::Belly, -1.12);
    fur(L"Back", FurColors::Back, -2.14);

    const auto feetStart = y + divider;
    if (title(4, L"Legs & paws", r[FurColors::FrontLegs] || r[FurColors::BackLegs] ||
                                   r[FurColors::FrontPaws] || r[FurColors::BackPaws] || f.beans)) {
        for (int i = FurColors::FrontLegs; i <= FurColors::BackPaws; ++i)
            r[i].reset();
        f.beans.reset();
        look(-.72);
    }
    fur(L"Front legs", FurColors::FrontLegs, -.38);
    fur(L"Back legs", FurColors::BackLegs, -2.22);
    fur(L"Front paws", FurColors::FrontPaws, -.32);
    fur(L"Back paws", FurColors::BackPaws, -2.11);
    row(3, L"Toe beans", Beans, f.beans, 0.);
    if (switched && mode == 1)
        list.show(feetStart - area.y);
    if (title(5, L"Tail", r[FurColors::Tail] || f.tipColor)) {
        r[FurColors::Tail] = f.tipColor = {};
        look(-1.48);
    }
    fur(L"Tail", FurColors::Tail, -1.48);
    row(15, L"Tip", Coat, f.tipColor, -1.48, 0xfff2d2);
    if (title(6, L"Room", bool(d.profile.page))) {
        d.profile.page.reset();
        look(-.42);
    }
    row(4, L"Accent", Paper, d.profile.page, -.42, design ? design->info.accent : 0);
    list.end();
}
/// The creator shows designs and original pets in two independent keyboard groups.
void Pages::movement(const Box &b) {
    auto &d = *draft;
    ui.words(L"Choose a movement style", {b.x, b.y, b.w, 24}, {17, 800}, ui.look.ink());
    ui.paragraph(L"Changes the walk, reactions, sounds and treats. Your design stays the same.",
                 {b.x, b.y + 27, b.w, 40}, {13, 500}, ui.look.ink(.84));
    constexpr int columns = 4;
    constexpr int rows = (SCSpeciesCount + columns - 1) / columns;
    const double gap = 5, width = (b.w - (columns - 1) * gap) / columns, high = (b.h - 65 - gap * (rows - 1)) / rows;
    vector<Box> cards;
    vector<wstring> titles;
    vector<SCSpecies> available;
    int selected = -1;
    for (auto f : families) {
        const auto *file = CatFile::named(speciesInfo(f).favorite);
        if (!file || file->family != f)
            continue;
        const int i = int(available.size());
        if (f == d.dressed->movement())
            selected = i;
        available.push_back(f);
        cards.push_back({b.x + i % columns * (width + gap), b.y + 65 + i / columns * (high + gap), width, high});
        auto &title = titles.emplace_back(speciesInfo(f).noun);
        title.front() = wchar_t(std::towupper(title.front()));
    }
    const int next = ui.choice(id("move like"), cards, selected, [&](int i, const Box &card, bool on, double lit, bool focus) {
        const auto *file = CatFile::named(speciesInfo(available[size_t(i)]).favorite);
        ui.describe(Ui::choiceKey(id("move like"), i), card, titles[i], Ui::Role::Option, on, id("move like"));
        ui.fill(card, on ? ui.look.strong() : mix(ui.look.pale(), ui.look.paleLit(), lit), 18);
        const double side = std::min({62., high - 24, width - 14});
        const Spot center{card.middle().x, card.middle().y - 9};
        ui.disc(center, side / 2, with(white, .94));
        if (const auto &art = portrait(L"/" + file->name, file->face))
            ui.place(art, {center.x, center.y + side * .08}, .84 * side / art.w);
        const auto &title = titles[size_t(i)];
        ui.words(title, {card.x, center.y + side / 2, card.w, 18},
                 ui.fitted(title, {13, 750}, width - 8, .78), on ? ui.look.onStrong() : ui.look.ink(), Side::Middle);
        if (focus)
            ui.focusRing(card, 18, 1);
    }, titles, columns);
    if (next != selected && next >= 0) {
        const auto family = available[size_t(next)];
        auto p = d.profile;
        p.movement = family == d.dressed->family ? std::nullopt : std::optional(family);
        if (applyFit(p)) {
            d.choosingMovement = false;
            d.sheet = d.mesh ? Sheet::Model : Sheet::Personality;
            d.yaw = -.84;
            d.audition = SCWalk;
        }
    }
}

void Pages::fitModel(const Box &b) {
    auto &d = *draft;
    if (!d.mesh || !d.profile.fit)
        return;
    ModelFit fit = *d.profile.fit;
    const bool named = d.mesh->named, compact = b.h < 280;
    const double top = b.y + 38, row = top + (compact ? 40 : 49);
    vector<wstring> labels{L"Auto fit"};
    vector<SCBindMode> modes{SCBindAuto};
    if (named) {
        labels.emplace_back(L"Shadow rig");
        modes.push_back(SCBindNamed);
    }
    labels.emplace_back(L"Solid");
    modes.push_back(SCBindSolid);
    const auto was = int(std::find(modes.begin(), modes.end(), fit.mode) - modes.begin());
    const auto mode = ui.segments(id("fit mode"), {b.x, b.y, b.w, 32}, labels, was);
    if (mode != was && mode >= 0)
        fit = ModelFit{modes[size_t(mode)]};
    const wchar_t *hint = fit.mode == SCBindNamed ? L"Uses the joint names, weights and proportions in your model." :
                           fit.mode == SCBindSolid ? L"Keeps the whole shape together like a toy." :
                           named ? L"Fits your model to the paws and keeps its named joints." :
                                   L"Fits the legs, ears and tail to a standing four-legged pet.";
    ui.paragraph(hint, {b.x, top, b.w, 38}, {13, 600}, ui.look.ink(.84));
    if (fit.mode == SCBindNamed) {
        constexpr int clips[] = {SCWalk, SCRun, SCPurr, SCSleep};
        const vector<wstring> names{L"Walk", L"Run", L"Affection", L"Sleep"};
        const double width = (b.w - 21) / 4, high = std::min(b.bottom() - row - 62, width + 24);
        const int pixels = int(std::ceil(k * std::max(36., std::min(width - 6, high - 23))));
        auto &samples = d.motions;
        samples.of(*d.dressed, d.dressed->finish, pixels, 4);
        vector<Box> boxes;
        int selected = -1;
        ui.lift();
        for (int i = 0; i < 4; ++i) {
            if (d.audition == clips[i])
                selected = i;
            boxes.push_back({b.x + (width + 7) * i, row, width, high});
            if (!samples.pictures[size_t(i)])
                samples.pictures[size_t(i)] = sample(*d.dressed, clips[i], -.71, pixels);
        }
        ui.lower();
        const int next = ui.choice(
            id("model pose"), boxes, selected,
            [&](int i, const Box &card, bool on, double lit, bool focus) {
                ui.describe(Ui::choiceKey(id("model pose"), i), card, names[size_t(i)], Ui::Role::Option,
                            on, id("model pose"));
                tile(card, samples.pictures[size_t(i)], pixels, names[size_t(i)].c_str(), on, lit, focus,
                     false);
            },
            names, 4);
        if (next >= 0 && next != selected) {
            d.audition = clips[next];
            d.paused = false;
            d.phase = 0;
            ui.again();
        }
    } else {
        ui.words(L"Up", {b.x, row, 43, 34}, {15, 700}, ui.look.ink());
        fit.zUp = ui.segments(id("model up"), {b.x + 43, row, b.w - 181, 34}, {L"Y", L"Z"}, fit.zUp) == 1;
        const Box rotate{b.right() - 128, row, 128, 34};
        ui.describe(id("rotate model"), rotate, L"Rotate model 90°");
        if (ui.press(id("rotate model"), rotate, Press::pill(), L"Rotate 90°", Icon::Redo))
            fit.turns = (fit.turns + 1) % 4;
        const double y = row + (compact ? 40 : 48);
        ui.words(L"Fit", {b.x, y, 43, 34}, {15, 700}, ui.look.ink());
        const double sizes[] = {.82, 1, 1.13};
        const int selected = fit.scale < .91 ? 0 : fit.scale < 1.065 ? 1 : 2;
        const int next = ui.segments(id("model size"), {b.x + 43, y, b.w - 43, 34}, {L"Smaller", L"Original", L"Larger"}, selected);
        if (next >= 0 && next != selected)
            fit.scale = sizes[next];
    }
    if (fit != *d.profile.fit) {
        auto p = d.profile;
        p.fit = fit;
        if (applyFit(p))
            d.yaw = -.42;
    }
    const auto label = fit.mode == SCBindSolid ? L"One piece" : named ? L"Named joints" : L"Automatic joints";
    ui.words(label, {b.x, b.bottom() - 54, b.w, 20}, {14, 800}, ui.look.ink());
    ui.paragraph(L"Try a walk, a run and a nap. Drag the pet to check each side.",
                 {b.x, b.bottom() - 32, b.w, 35}, {12.5, 600}, ui.look.ink(.78));
}

void Pages::looks(const Box &b) {
    Draft &d = *draft;
    auto &f = d.profile.finish;
    const bool dog = d.dressed->dog;
    const auto family = d.dressed->family;
    // The shared Looks.png contains four tightly packed columns. A reduced build may lack
    // the atlas, in which case each design still has its name and its base pet's portrait.
    if (!woodland(family) && !std::exchange(d.readFaces, true)) {
        if (const auto atlas = Resource::find(L"LOOKS", L"FACE")) {
            int w = 0, h = 0;
            auto px = decode(atlas, w, h);
            const int side = w / 4;
            if (!px.empty() && side > 0 && w % 4 == 0)
                for (const auto &look : PetDesign::all()) {
                    const int i = look.index - 1, left = i % 4 * side, top = i / 4 * side;
                    if (bool(look.info.dog) != dog || top + side > h)
                        continue;
                    // The source is square. Clip premultiplied colours as well as alpha
                    // before making the smaller versions so shoulders stay inside the disc.
                    auto *tile = px.data() + (size_t(top) * w + left) * 4;
                    for (int y = 0; y < side; y++)
                        for (int x = 0; x < side; x++) {
                            const double radius = side / 1.8;
                            const double distance = std::hypot(x + .5 - side / 2., y + .5 - side / 2.);
                            const double amount = std::clamp(radius - distance + .5, 0., 1.);
                            auto *pixel = tile + (size_t(y) * w + x) * 4;
                            for (int ch = 0; ch < 4; ch++)
                                pixel[ch] = uint8_t(std::lround(pixel[ch] * amount));
                        }
                    d.designs[look.key] = ui.art(tile, side, side, w * 4, side / 72., .5, .5);
                }
        }
    }
    // The order of the atlas is independent of display order. Keep a base
    // and a coat with the same name distinct, with the rig visible underneath.
    struct LookItem {
        const CatFile *file;
        const PetDesign *coat;
        CreatorGrid::Entry card;
    };
    vector<LookItem> choices;
    const auto *selected = f.design(d.base);
    int index = 0;
    for (const auto &file : CatFile::all()) {
        if (file.family != family)
            continue;
        const bool missing = !file.available();
        const wstring title = *file.breed              ? file.breed
                              : file.name == L"Shadow" ? L"Black cat"
                                                       : file.name;
        choices.push_back({&file,
                           nullptr,
                           {Ui::choiceKey(id("base"), index++), title, file.name, L"base " + file.name,
                            !selected && d.base == file.name, missing}});
        for (const auto &look : PetDesign::all()) {
            if (look.base != file.name)
                continue;
            const auto &files = CatFile::all();
            const bool sameName = std::any_of(files.begin(), files.end(), [&](const CatFile &other) {
                return other.family == family && _wcsicmp(other.breed, look.title.c_str()) == 0;
            });
            const wstring coat = look.key == L"shiba" ? L"Shiba coat" : look.title + (sameName ? L" coat" : L"");
            choices.push_back({&file,
                               &look,
                               {id("coat", look.index), coat, file.name + L" coat",
                                title + L" " + look.title, selected == &look, missing}});
        }
    }
    std::stable_sort(choices.begin(), choices.end(), [](const auto &a, const auto &b) {
        const int result = _wcsicmp(a.card.title.c_str(), b.card.title.c_str());
        return result != 0 ? result < 0 : !a.coat && b.coat;
    });
    vector<CreatorGrid::Entry> entries;
    for (const auto &choice : choices)
        entries.push_back(choice.card);
    const int change = d.looks.draw(ui, b, false, entries, [&](int i, Spot center, double side) {
        const auto &[file, coat, card] = choices[i];
        const auto tint =
            coat ? toneOf(coat->info.accent) : Tone{file->eye[0], file->eye[1], file->eye[2]};
        ui.disc(center, side / 2, with(tint));
        const auto art = coat ? d.designs.find(coat->key) : d.designs.end();
        if (art != d.designs.end() && art->second)
            ui.place(art->second, center, side * .9 / art->second.w);
        else if (const auto &image = portrait(L"/" + file->name, file->face))
            ui.place(image, center + Spot{0, side * .08}, side * .84 / image.w);
    });
    if (change < 0)
        return;
    const auto &choice = choices[change];
    if (d.base != choice.file->name && !d.profile.finish.creator->dabs.empty()) {
        house.issue(L"The paint is attached to this body. Save a copy first, or clear its paint layers in Colors before switching bodies. Your draft is unchanged.");
        return;
    }
    if (choice.file->available()) {
        d.applyLook(*choice.file, choice.coat);
    } else if (!house.downloads->busy()) {
        d.wanted = choice.file;
        d.wantedCoat = choice.coat;
        house.downloads->issue.clear();
        ui.forget();
        ui.focusKey(id("get look"), !ui.in.released);
    } else {
        house.issue(L"Finish or cancel the library transfer before getting another look.");
    }
    ui.again();
}

void Pages::confirmLook() {
    auto &d = *draft;
    auto &queue = *house.downloads;
    const auto *entry = PetSupply::shared().find(d.wanted->name);
    if (!entry) {
        d.wanted = nullptr;
        return;
    }
    const auto original = ui.look;
    ui.isolate();
    ui.enabled = true;
    bool open = true;
    const wstring title = d.fetching ? L"Getting " + entry->name : L"Get " + entry->name + L"?";
    const auto panel = ui.card(title, all, 432, 202, open, false);
    const wstring size = number(std::ceil(entry->length / 100000.) / 10.) + L" MB";
    const auto message = !queue.issue.empty() ? queue.issue
                         : d.fetching ? L"Adding this look to your library…"
                                      : L"Add this pet to your library to try the look. Your changes "
                                        L"stay in the editor until you save.";
    ui.paragraph(message, {panel.x, panel.y, panel.w, 58}, {14.5, 600}, ui.look.soft());
    const Box get{panel.right() - 146, panel.bottom() - 36, 146, 36};
    const Box cancel{get.x - 109, get.y, 101, get.h};
    const auto label = L"Get " + size;
    ui.describe(id("cancel look"), cancel, L"Cancel");
    if (ui.press(id("cancel look"), cancel, Press::pale(36), L"Cancel"))
        open = false;
    if (d.fetching) {
        ui.fill({get.x, get.middle().y - 3, get.w, 6}, ui.look.groove(), 3);
        ui.fill({get.x, get.middle().y - 3, get.w * queue.fraction(), 6}, ui.look.strong(), 3);
    } else {
        ui.describe(id("get look"), get, L"Get " + entry->name + L", " + size);
        if (ui.press(id("get look"), get, Press::strong(36), label) && open) {
            queue.start({entry->name}, true);
            d.fetching = queue.busy();
            ui.again();
        }
    }
    if (!open) {
        if (d.fetching)
            queue.cancel();
        d.wanted = nullptr;
        d.fetching = false;
        ui.forget();
        ui.again();
    }
    ui.look = original;
    ui.level = 0;
}

void Pages::features(const Box &frame) {
    auto &d = *draft;
    auto &f = d.profile.finish;
    auto &shape = f.proportions;
    constexpr double bodyHeight = 30 + 9 + 105 + 10 + 9 * 39 + 12 + 17;
    const double high = std::clamp(std::floor((frame.h - 114) / 4), 78., 101.);
    const double featureHeight = 36 + 46 + 3 * (34 + 2 * (high + 7)) +
                                 (f.groom.pattern ? 43 : 0) + 2 * (high + 8) + 34;
    MakerList list(ui, id("maker body"), d.lastBodyFocus, frame, 8 + bodyHeight + featureHeight);
    const Box b = list.content();
    double y = b.y;
    const auto face = [&](double yaw) {
        d.yaw = yaw;
        d.paws = false;
        d.reaction = 0;
        ui.again();
    };
    const auto jump = [&](bool top) {
        const Id key = id("jump shape", top);
        const Box at{b.x + 116, y + 1, 112, 28};
        const auto name = top ? L"Body shape" : L"Features";
        ui.describe(key, at, top ? L"Go to body shape" : L"Go to features");
        if (ui.press(key, at, {Press::Pale, 28, 7, 12.5, 700}, name, top ? Icon::Up : Icon::Down)) {
            list.show(top ? 0. : bodyHeight);
            ui.focusKey(id("jump shape", !top), false);
        }
    };
    if (makerTitle(ui, id("reset body"), {b.x, y, b.w, 30}, L"Body shape", !shape.empty())) {
        shape = {};
        face(-.88);
    }
    jump(false);
    y += 39;
    // Keep the swatches fixed as a comparison while the sliders move.
    Finish reference;
    reference.selectLook(f.design(d.base));
    auto &builds = d.builds;
    builds.of(*d.dressed, reference, ui.look.dark ? 220 : -220, 3);
    const double card = (b.w - 12) / 3.;
    vector<Box> cards;
    const vector<wstring> names{L"Slim", L"Original", L"Chunky"};
    const int build = shape[BodyShape::Build];
    const int selected = build == -100 ? 0 : build == 100 ? 2 : build == 0 ? 1 : -1;
    const Id group = id("build presets");
    for (int i = 0; i < 3; ++i) {
        const Box at{b.x + (card + 6) * i, y, card, 105};
        cards.push_back(at);
        if (list.visible(at) && !builds.pictures[i]) {
            auto style = reference;
            style.proportions[BodyShape::Build] = (i - 1) * 100;
            const auto pet = dressed(d.dressed, style);
            ui.lift();
            builds.pictures[i] = sample(*pet, SCIdle, -.88, 220);
            ui.lower();
        }
    }
    const int preset = ui.choice(group, cards, selected, [&](int i, Box at, bool on, double lit, bool focus) {
        ui.describe(Ui::choiceKey(group, i), at, L"Body build, " + names[i], Ui::Role::Option, on, group);
        if (!list.visible(at))
            return;
        ui.fill(at, on ? ui.look.full() : mix(ui.look.pale(), ui.look.paleLit(), lit), 13);
        if (const auto &photo = builds.pictures[i])
            ui.picture(photo->page.get(), Box::around({at.middle().x, at.y + 41}, 80, 80));
        ui.words(names[i], {at.x, at.bottom() - 25, at.w, 20}, {13.5, 800}, ui.look.ink(), Side::Middle);
        if (on) {
            const Spot check{at.right() - 13, at.y + 13};
            ui.edge(at, ui.look.strong(), 2, 13);
            ui.disc(check, 8, ui.look.strong());
            ui.icon(Icon::Check, check, 10, ui.look.onStrong());
        }
        if (focus)
            ui.focusRing(at, 13, 0);
    }, names);
    if (preset >= 0 && preset != selected) {
        shape[BodyShape::Build] = (preset - 1) * 100;
        face(-.88);
    }
    y += 115;
    const auto adjustment = [&](const wchar_t *name, BodyShape::Part part, double yaw) {
        int &amount = shape[part];
        const auto key = id("body adjustment", part);
        const Box row{b.x, y, b.w, 39};
        y += row.h;
        const Box slider{b.x + 54, row.y + 5, b.w - 54 - 114, 29};
        ui.words(name, {b.x, row.y, 52, row.h}, {14, 750}, ui.look.ink());
        double v = amount;
        if (ui.slide(key, slider, v, -100, 100, 2).changed) {
            amount = int(std::lround(v));
            face(yaw);
        }
        const auto desc = amount == 0 ? L"Original"
            : part == BodyShape::Build ? (amount < -65 ? L"Slim" : amount < 0 ? L"Lean" : amount <= 65 ? L"Plump" : L"Chunky")
            : part == BodyShape::Legs || part == BodyShape::Tail ? (amount < 0 ? L"Thinner" : L"Thicker")
            : amount < 0 ? L"Smaller" : L"Larger";
        const auto value = amount ? wstring(desc) + L" " + std::to_wstring(std::abs(amount)) : wstring(desc);
        const Box text{slider.right() + 4, row.y, 75, row.h};
        ui.words(value, text, ui.fitted(value, {12.5, 650}, text.w, .8), ui.look.soft(), Side::Right);
        ui.describe(key, slider, wstring(name) + L", " + value, Ui::Role::Slider);
        const Id reset = id("reset adjustment", part);
        const Box undo{row.right() - 27, row.middle().y - 13, 26, 26};
        const bool before = ui.enabled;
        ui.enabled &= amount != 0;
        const auto label = wstring(L"Reset ") + name;
        ui.describe(reset, undo, label);
        auto style = Press::disc(26);
        style.size = 11;
        if (ui.press(reset, undo, style, L"", Icon::Undo, label)) {
            amount = 0;
            face(yaw);
        }
        ui.enabled = before;
    };
    adjustment(L"Build", BodyShape::Build, -.88);
    ui.fill({b.x, y + 5, b.w, 1}, ui.look.ink(.1));
    y += 12;
    adjustment(L"Chest", BodyShape::Chest, -.56);
    adjustment(L"Belly", BodyShape::Belly, -1.22);
    adjustment(L"Hips", BodyShape::Hips, -2.14);
    adjustment(L"Legs", BodyShape::Legs, -.82);
    adjustment(L"Paws", BodyShape::Paws, -.42);
    adjustment(L"Head", BodyShape::Head, -.24);
    adjustment(L"Ears", BodyShape::Ears, -.15);
    adjustment(L"Tail", BodyShape::Tail, -1.52);
    ui.fill({b.x, y + 7, b.w, 1}, ui.look.ink(.1));
    y += 17;
    const bool altered = f.face || f.ears || f.tail || f.marks || f.markDye || !f.groom.empty();
    if (makerTitle(ui, id("reset features"), {b.x, y, b.w, 30}, L"Features", altered)) {
        f.face = Finish::OwnFace;
        f.ears = Finish::OwnEars;
        f.tail = Finish::OwnTail;
        f.marks = Finish::OwnMarks;
        f.markDye.reset();
        f.groom = {};
        face(-.34);
    }
    jump(true);
    y += 36;
    double fluff = f.groom.fluff;
    if (ui.bar(id("fluff"), {b.x, y, b.w, 38}, L"Fluff", std::to_wstring(f.groom.fluff) + L"%",
               fluff, 0, 100, 2)) {
        f.groom.fluff = int(std::lround(fluff));
        face(-1.32);
    }
    y += 46;
    // The classic and fitted silhouettes are one choice per feature. They
    // never stack, and choosing an original style clears only its own field.
    Finish bare = f.in({});
    bare.face = Finish::OwnFace;
    bare.ears = Finish::OwnEars;
    bare.tail = Finish::OwnTail;
    bare.marks = Finish::OwnMarks;
    bare.proportions = {};
    bare.groom = {};
    int made = 0;
    const auto feature = [&](int index, const char *key, const wchar_t *title,
                             const vector<wstring> &labels, double yaw) {
        const bool close = index < 2;
        const bool grid = index == 0 || index == 2 || index == 4;
        const int chosen = index == 0 ? (f.groom.head ? 2 + f.groom.head : int(f.face))
                         : index == 1 ? int(f.ears)
                         : index == 2 ? (f.groom.tail ? 3 + f.groom.tail : int(f.tail))
                         : index == 3 ? int(f.marks) : f.groom.pattern;
        const auto apply = [index](Finish &style, int i) {
            switch (index) {
            case 0:
                style.face = i < 3 ? Finish::Face(i) : Finish::OwnFace;
                style.groom.head = std::max(0, i - 2);
                break;
            case 1: style.ears = Finish::Ears(i); break;
            case 2:
                style.tail = i < 4 ? Finish::Tail(i) : Finish::OwnTail;
                style.groom.tail = std::max(0, i - 3);
                break;
            case 3: style.marks = Finish::Marks(i); break;
            case 4:
                style.groom.pattern = i;
                if (i == 0)
                    style.groom.pigment.reset();
                break;
            }
        };
        const int pixels = close ? 152 : 180;
        auto &cache = d.shapes[index];
        const Id group = id(key);
        auto neutral = grid ? reference : bare;
        if (grid) {
            // A neutral coat keeps even the darkest template legible.
            neutral.coat = 0xcb8b61;
            if (index == 4)
                neutral.groom.pigment = 0x502d43;
            if (makerTitle(ui, id("reset groom", index), {b.x, y, b.w, 28}, title,
                           chosen != 0 || (index == 4 && f.groom.pigment))) {
                apply(f, 0);
                face(yaw);
            }
            y += 34;
        } else
            ui.words(title, {b.x, y, 47, high}, {14, 750}, ui.look.ink());
        cache.of(*d.dressed, neutral, ui.look.dark ? pixels : -pixels, labels.size());
        const double label = grid ? 0 : 51, width = (b.w - label - 15) / 4;
        vector<Box> boxes;
        for (int i = 0; i < int(labels.size()); ++i) {
            boxes.push_back({b.x + label + (i % 4) * (width + 5), y + (i / 4) * (high + 7), width, high});
            auto &picture = cache.pictures[i];
            if (picture || !list.visible(boxes.back()))
                continue;
            // Keep scrolling and slider feedback responsive on uncached cards.
            if (made >= 2) {
                ui.again();
                continue;
            }
            ++made;
            auto one = neutral;
            apply(one, i);
            auto actor = dressed(d.dressed, one);
            ui.lift();
            if (close) {
                auto image = studio.canvas({pixels, pixels});
                if (image) {
                    studio.clear(*image);
                    SCPortrait pose{};
                    const bool longEars = actor->longEars();
                    sc_model_portrait(actor->motion(), SCSit, .02, yaw,
                                      pixels * (longEars ? 1.14 : 1.33), &pose);
                    if (studio.draw(*actor, pose, *image, pixels * .5 - pose.head.x,
                                    pixels * (longEars ? .69 : .61) - pose.head.y, ui.look.dark))
                        picture = std::move(image);
                }
            } else
                picture = sample(*actor, SCIdle, yaw, pixels);
            ui.lower();
        }
        const int next = ui.choice(
            group, boxes, chosen,
            [&](int i, const Box &at, bool selected, double lit, bool focused) {
                ui.describe(Ui::choiceKey(group, i), at, wstring(title) + L", " + labels[i],
                            Ui::Role::Option, selected, group);
                if (!list.visible(at))
                    return;
                ui.fill(at, selected ? ui.look.full() : mix(ui.look.pale(), ui.look.paleLit(), lit), 12);
                const auto &image = cache.pictures[i];
                const double side = std::min(at.w - 6, high - 27);
                if (image)
                    ui.picture(image->page.get(),
                               Box::around({at.middle().x, at.y + 4 + (high - 27) * .5}, side, side));
                ui.words(labels[i], {at.x + 2, at.bottom() - 21, at.w - 4, 17},
                         ui.fitted(labels[i], {12.5, 750}, at.w - 6, .78), ui.look.ink(), Side::Middle);
                if (selected) {
                    const Spot mark{at.right() - 11, at.y + 11};
                    ui.edge(at, ui.look.strong(), 2, 12);
                    ui.disc(mark, 6.5, ui.look.strong());
                    ui.icon(Icon::Check, mark, 8, ui.look.onStrong());
                }
                if (focused)
                    ui.focusRing(at, 12, 0);
            },
            labels, 4);
        if (next != chosen && next >= 0) {
            apply(f, next);
            face(yaw);
        }
        y += grid ? 2 * (high + 7) : high + 8;
    };
    feature(0, "head", L"Head shape",
            {L"Original", L"Round", L"Narrow", L"Apple", L"Wedge", L"Square", L"Heart"}, -.12);
    feature(2, "tail", L"Tail shape",
            {L"Original", L"Slim", L"Plume", L"Brush", L"Fan", L"Taper", L"Paddle", L"Pom"}, -1.67);
    feature(4, "coat pattern", L"Coat pattern",
            {L"Original", L"Tiger", L"Rosettes", L"Saddle", L"Dapple", L"Tuxedo", L"Marble"}, -.88);
    if (f.groom.pattern) {
        if (dyes(16, {b.x, y, b.w, 36}, L"Pattern", Coat, f.groom.pigment, 0x592e35))
            face(-.88);
        y += 43;
    }
    feature(1, "ears", L"Ears", {L"Original", L"Short", L"Tall", L"Tilted"}, -.22);
    feature(3, "marks", L"Marks", {L"Original", L"Socks", L"Blaze", L"Spots"}, -.63);
    if (f.marks != Finish::OwnMarks)
        dyes(8, {b.x, y, b.w, 34}, L"Markings", Coat, f.markDye, Finish::cream);
    else
        ui.words(L"Previews show each shape without accessories.", {b.x, y, b.w, 30}, {12.5, 550},
                 ui.look.soft());
    list.end();
}
void Pages::outfit(const Box &b) {
    Draft &d = *draft;
    const Rack was = d.rack;
    const bool pieces = d.dressed->costumesAllowed();
    if (!pieces && d.rack == Rack::Pieces) {
        d.rack = Rack::Sets;
        ui.again();
        return;
    }
    static const vector<wstring> names_{L"Presets", L"Neck", L"Hats",  L"Clothes",
                                        L"Glasses", L"Back", L"Pieces"};
    vector<Rack> racks{Rack::Sets, Rack::Neck, Rack::Hats, Rack::Clothes, Rack::Glasses, Rack::Back};
    if (pieces)
        racks.insert(racks.begin() + 1, Rack::Pieces);
    const int count = int(racks.size());
    const double relative[] = {57, 45, 42, 57, 57, 44, 53};
    const double room = b.w - 8 - (count - 1);
    const double factor = room / (pieces ? 355. : 302.);
    vector<Box> boxes;
    double x = b.x + 4;
    for (int i = 0; i < count; ++i) {
        const double width = relative[int(racks[i])] * factor;
        boxes.push_back({x, b.y + 4, width, 29});
        x += width + 1;
    }
    ui.fill({b.x, b.y + 35, b.w, 1}, ui.look.ink(.11));
    const int prior = int(std::find(racks.begin(), racks.end(), was) - racks.begin());
    const int next = ui.choice(
        id("rack"), boxes, prior, [&](int i, const Box &at, bool on, double lit, bool focused) {
            ui.fill(at, ui.look.ink(lit * .075), 9);
            const auto &name = names_[int(racks[i])];
            ui.describe(Ui::choiceKey(id("rack"), i), at, name, Ui::Role::Tab, on, id("rack"));
            ui.words(name, at, ui.fitted(name, {13, on ? 850 : 700}, at.w - 3, .8),
                     on ? ui.look.strong() : ui.look.soft(), Side::Middle);
            if (on)
                ui.fill({at.x + 4, at.bottom() + 1, at.w - 8, 2.5}, ui.look.strong(), 1.25);
            if (focused)
                ui.focusRing(at, 9, 0);
        });
    if (next >= 0 && next < count)
        d.rack = racks[next];
    if (d.rack != was) {
        d.yaw = facingFor(d.rack);
        d.samples[int(d.rack)].seen = false;
        d.accessories.reveal = true;
        ui.again();
        return;
    }
    const Box rest{b.x, b.y + 44, b.w, b.h - 44};
    if (was == Rack::Pieces)
        setPieces(rest);
    else
        was == Rack::Sets ? outfits(rest) : was == Rack::Neck ? neckwear(rest) : shelf(rest);
}
// Fit by the actual labels. A fixed sixth of the compact editor clips
// "Midnight" even though the shorter names leave enough room beside it.
static int outfitTabs(Ui &ui, Id group, Box row, const vector<wstring> &labels, int selected) {
    Type font{14., 700};
    const double available = row.w - 8 - 2 * (labels.size() - 1);
    double sum;
    for (;;) {
        sum = 0;
        for (const auto &label : labels) sum += ui.wide(label, font);
        if (sum + 9 * labels.size() <= available || font.size <= 11) break;
        font.size -= .5;
    }
    const double pad = (available - sum) / labels.size();
    ui.fill(row, ui.look.pale(), row.h * .36);
    vector<Box> tiles;
    double x = row.x + 4;
    for (const auto &label : labels) {
        const double w = ui.wide(label, font) + pad;
        tiles.push_back({x, row.y + 4, w, row.h - 8});
        x += w + 2;
    }
    return ui.choice(group, tiles, selected, [&](int i, Box tile, bool on, double lit, bool focus) {
        ui.fill(tile, on ? ui.look.strong() : ui.look.ink(.10 * lit), 10);
        ui.words(labels[i], tile, ui.fitted(labels[i], font, tile.w - 4, .88),
                 on ? ui.look.onStrong() : ui.look.ink(), Side::Middle);
        ui.describe(Ui::choiceKey(group, i), tile, labels[i], Ui::Role::Tab, on, group);
        if (focus) ui.focusRing(tile, 10, 1);
    }, labels);
}
// Lotus's near-side gills cover the front of the pendant at the usual
// three-quarter angle. Adjust just the selection moment, never a later drag.
static bool midnightClock(const Finish &f) {
    return f.wear == Wear::collar && f.charm == Charm::clock;
}
void Pages::neckwear(const Box &b) {
    Draft &d = *draft;
    Finish &f = d.profile.finish;
    constexpr double gap = 6;
    double y = b.y;
    const bool covered = d.dressed->costumesAllowed() &&
                         (f.wearing()[SCSetNeck] || (f.meme && f.appearance(d.dressed->family).wear != f.wear));
    constexpr int midnight = int(std::size(racks::wears));
    auto choices = namesOf(racks::wears);
    choices.emplace_back(racks::charms[int(Charm::clock)]);
    const bool hadClock = !covered && midnightClock(f);
    const int chosen = covered ? -1 : hadClock ? midnight : int(f.wear);
    const int next = outfitTabs(ui, id("wear"), {b.x, y, b.w, 40}, choices, chosen);
    if (next >= 0 && next != chosen) {
        if (d.dressed->costumesAllowed())
            f.equip(SCSetNeck, nullptr);
        f.wear = next == midnight ? Wear::collar : Wear(next);
        if (next == midnight)
            f.charm = Charm::clock;
        else if (f.wear == Wear::collar && f.charm == Charm::clock)
            f.charm = Charm::disc;
    } else if (covered) {
        ui.words(L"Choose neckwear to replace the set piece.", {b.x, y + 54, b.w, 28}, {14, 600}, ui.look.ink(.78), Side::Middle);
        return;
    }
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
            f.charm = Charm(outfitTabs(ui, id("tag"), {b.x, y, b.w, 40}, namesOf(racks::charms), int(f.charm)));
            if (!hadClock && midnightClock(f) && !d.mesh && d.base == L"Lotus")
                d.yaw = -1.4;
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
            g.wearMeme(nullptr);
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
        {
            if (d.dressed->costumesAllowed())
                f.equip(SCSetNeck, nullptr);
            f.wear = wears[i];
        }
    }
}
/// Him with something on, for a small picture.
std::shared_ptr<Studio::Canvas> Pages::sample(const Cat &c, int clip, double yaw, int side) {
    Framing framing;
    framing.look(c, clip, yaw);
    SCPortrait p{};
    sc_model_portrait(c.motion(), clip, Framing::first(clip), yaw, framing.scale * side, &p);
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
void Pages::outfits(const Box &b) {
    Draft &d = *draft;
    Finish &f = d.profile.finish;
    constexpr int many = int(std::size(freshSets));
    static_assert(std::size(racks::christmas) == many);
    static_assert(std::size(newYearLooks) == many && std::size(galaLooks) == many);
    if (d.setPage < 0) {
        SYSTEMTIME local{};
        GetLocalTime(&local);
        d.setPage = outfitPage(f, local.wMonth, local.wDay);
    }
    d.setPage = outfitTabs(ui, id("outfit collection"), {b.x, b.y, b.w, 32},
                            {L"Everyday", L"Christmas", L"New Year", L"Gala"}, d.setPage);
    const bool winter = d.setPage == 1, newYear = d.setPage == 2, gala = d.setPage == 3;
    const auto recipe = [&](int i) {
        if (gala)
            return galaLooks[i].outfit();
        return newYear ? newYearLooks[i].outfit()
                       : winter ? Finish::christmas(ChristmasLook(i)) : freshSets[i].outfit();
    };
    const auto name = [&](int i) {
        if (gala)
            return galaLooks[i].pieces.name;
        return newYear ? newYearLooks[i].pieces.name : winter ? racks::christmas[i] : freshSets[i].name;
    };
    constexpr double gap = 6, header = 32 + gap;
    const double wide = (b.w - 2 * gap) / 3, high = (b.h - header - 8 - 36 - gap) / 2, side = std::min(high - 25, wide);
    const int pixels = std::max(8, int(std::lround(side * k)));
    auto &s = gala ? d.gala : newYear ? d.newYear : winter ? d.winter : d.samples[int(Rack::Sets)];
    s.of(*d.dressed, f.in({}), pixels, many);
    int chosen = -1, made_ = 0;
    vector<Box> boxes;
    for (int i = 0; i < many; i++) {
        Finish set = f.in(recipe(i));
        if (set == f)
            chosen = i;
        boxes.push_back({b.x + i % 3 * (wide + gap), b.y + header + i / 3 * (high + gap), wide, high});
        if (s.pictures[size_t(i)] || d.dressed->name != d.base)
            continue;
        if (++made_ > 3) {
            ui.again();
            continue;
        }
        ui.lift();
        set.wearMeme(nullptr);
        const bool showClock = gala && !d.mesh && d.base == L"Lotus" && midnightClock(set);
        s.pictures[size_t(i)] = sample(*dressed(d.dressed, set), SCIdle, showClock ? -1.4 : -.54, pixels);
        ui.lower();
    }
    const auto put = [&](const Finish &outfit) {
        if (!d.before)
            d.before = f;
        f = f.in(outfit);
        ui.again();
    };
    const int next = ui.choice(
        id("outfit set", d.setPage), boxes, chosen,
        [&](int i, const Box &c, bool on, double lit, bool focused) {
            ui.describe(Ui::choiceKey(id("outfit set", d.setPage), i), c, name(i), Ui::Role::Option, on,
                        id("outfit set", d.setPage));
            tile(c, s.pictures[size_t(i)], pixels, name(i), on, lit, focused);
        },
        {}, 3);
    if (next != chosen && next >= 0) {
        const auto newLook = recipe(next);
        if (gala && !midnightClock(f) && midnightClock(newLook) && !d.mesh && d.base == L"Lotus")
            d.yaw = -1.4;
        put(newLook);
    }
    const Box row{b.x, b.bottom() - 36, b.w, 36};
    const double y = row.middle().y;
    ui.icon(winter ? Icon::Flake : Icon::Sparkle, {row.x + 9, y}, 16, ui.look.ink());
    Press pale = Press::pale(32);
    pale.side = 12, pale.size = 14;
    const double off = ui.widthOf(pale, L"Take off"), back = ui.widthOf(pale, L"Undo set");
    const wstring title = chosen < 0 ? L"Mix & match" : name(chosen);
    const double room = row.w - 31 - off - (d.before ? back + 7 : 0);
    ui.words(title, {row.x + 25, row.y, room, row.h}, ui.fitted(title, {14, 700}, room, .78), ui.look.ink());
    const bool any = !(f.in({}) == f), was = ui.enabled;
    ui.enabled = was && any, ui.fade = any ? 1 : .4;
    ui.describe(id("take off"), {row.right() - off, y - 16, off, 32}, L"Take off");
    if (ui.press(id("take off"), {row.right() - off, y - 16, off, 32}, pale, L"Take off", Icon::None, L"Remove all clothing and accessories"))
        put({});
    ui.enabled = was, ui.fade = 1;
    if (d.before)
        ui.describe(id("undo set"), {row.right() - off - 7 - back, y - 16, back, 32}, L"Undo set");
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
        auto &f = d.profile.finish;
        const auto set = f.wearing();
        const bool covered = d.dressed->costumesAllowed() && (d.rack == Rack::Hats ? (set[SCSetHead] || set[SCSetDetail] || f.meme)
                             : d.rack == Rack::Clothes ? set[SCSetClothes] || f.meme == SCFlourishTwist
                             : d.rack == Rack::Back ? set[SCSetBack] != 0
                             : f.meme || set[SCSetHead] == SCFlourishToast);
        const int many = int(std::size(pieces)), chosen = covered ? -1 : int(worn);
        constexpr double gap = 6, below = 23, edge = 3, beside = 27; // the words in a tile, what is around all of them, and the arrows
        const Box view{b.x - edge, b.y, b.w - beside - gap + edge, b.h - 8 - 36};
        const double wide = (view.w - 2 * edge - 2 * gap) / 3, high = std::max(68., (view.h - 12) / 2), side = std::min(high - below - 6, wide - 12);
        const double length = double((many + 2) / 3) * (high + gap) - gap + 2 * edge;
        // Him without anything that could hide a small thing.
        Finish bare = d.profile.finish;
        bare.wearMeme(nullptr);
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
        // A last page with a single row stops half a page from the previous
        // one. Ui::scroll snaps to device pixels, which can round that tie down.
        const bool atEnd = length - view.h - down <= .5 / k + 1e-6;
        const int sheet = atEnd ? sheets - 1 : std::clamp(int(std::lround(down / each)), 0, sheets - 1);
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
            const Box visible = c.shared(view);
            if (visible.h > .5) {
                const Id group = id("piece", int(d.rack));
                ui.describe(Ui::choiceKey(group, i), visible, pieces[i].name, Ui::Role::Option, on, group);
            }
            tile(c, s.pictures[size_t(i)], pixels, pieces[i].name, on, lit, focused, i == 0);
        }, {}, 3);
        ui.unclip();
        if (next != chosen && next >= 0) {
            // Preserve unrelated pieces. A normal hat owns the whole head,
            // while ordinary glasses only conflict with the toast frame.
            if (d.dressed->costumesAllowed()) {
                if (d.rack == Rack::Hats) {
                    f.equip(SCSetHead, nullptr);
                    f.equip(SCSetDetail, nullptr);
                } else if (d.rack == Rack::Clothes)
                    f.equip(SCSetClothes, nullptr);
                else if (d.rack == Rack::Back)
                    f.equip(SCSetBack, nullptr);
                else if (set[SCSetHead] == SCFlourishToast)
                    f.equip(SCSetHead, nullptr);
                else if (f.meme)
                    f.pieces = set, f.meme = 0;
            }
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
                const Id key = id(name, int(d.rack));
                const Box button = Box::around({x, y + beside / 2}, beside, beside);
                ui.describe(key, button, what);
                if (ui.press(key, button, disc, L"", icon, what))
                    open(to), ui.again();
                ui.enabled = was, ui.fade = solid;
            };
            turn_("sheet before", Icon::Up, L"Previous page", sheet - 1);
            y += beside + gap;
            for (int i = 0; i < sheets; i++, y += 17) {
                const Box dot{x - 12, y, 24, 17};
                if (i + 1 == sheets) {
                    const auto key = id("gala page", int(d.rack));
                    const bool tapped = ui.hit(key, dot);
                    ui.icon(Icon::Sparkle, dot.middle(), 14,
                            i == sheet || ui.over(dot) ? ui.look.strong() : ui.look.ink(.72));
                    ui.describe(key, dot, L"Jump to Gala pieces");
                    ui.help(key, dot, L"Jump to Gala pieces");
                    if (tapped) open(i), ui.again();
                    continue;
                }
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
    ui.place(sampleTip(), m, scale);
}
// The preview uses the same five bitmaps as the operating system. The
// divider beneath the controls really resizes the two example panes.
void Pages::arrowControls(const Box &b, double gap) {
    auto &s = prefs.dot;
    if (!arrows.front() || arrowStyle != s) {
        arrowStyle = s;
        constexpr Arrow roles[]{Arrow::Horizontal, Arrow::Vertical, Arrow::Falling, Arrow::Rising, Arrow::Move};
        constexpr int side = 128;
        for (size_t k = 0; k < arrows.size(); ++k) {
            auto pixels = arrowPixels(side, roles[k], s);
            for (size_t i = 0; i < pixels.size(); i += 4)
                for (int c = 0; c < 3; ++c)
                    pixels[i + c] = uint8_t((pixels[i + c] * pixels[i + 3] + 127) / 255);
            arrows[k] = ui.art(pixels.data(), side, side, side * 4, 4, .5, .5);
        }
    }
    const double step = b.w / arrows.size();
    ui.fill(b, with(toneOf(0xfff9f1)), 19);
    ui.fill({b.x + 2 * step, b.y, 3 * step, b.h}, with(toneOf(0x282434)), 19);
    ui.fill({b.x + 2 * step, b.y, 20, b.h}, with(toneOf(0x282434)));
    for (size_t i = 0; i < arrows.size(); ++i)
        ui.place(arrows[i], {b.x + step * (i + .5), b.middle().y}, std::min(1.75, (step - 12) / 32));
    auto &a = s.arrows;
    const double x = b.x, w = b.w;
    double y = b.bottom() + gap;
    a.open = ui.segments(id("arrow shape"), {x, y, w, 32}, {L"Solid tips", L"Open tips"}, a.open) == 1;
    y += 32 + gap;
    ui.bar(id("arrow span"), {x, y, w, 36}, L"Arrow size", arrowSize.label(a.span()), a.length, 20, 28, 1);
    y += 36 + gap;
    ui.tile(id("arrow title"), {x, y, w, 36}, L"Move arrows on title bars", a.titleBars,
            L"Show four directions when a window can be dragged.");
    y += 36 + gap;
    const Box sample{x, y, w, 58};
    const auto handle = id("practice divider");
    const auto grip = [&] { return Box::around({x + w * split, sample.middle().y}, 22, sample.h); };
    const bool held = ui.isDown(handle);
    ui.hit(handle, grip());
    if (held || ui.isDown(handle))
        split = std::clamp((ui.in.at.x - x) / w, .20, .80);
    if (ui.selected(handle))
        split = std::clamp(split + (ui.take(VK_LEFT) ? -.04 : ui.take(VK_RIGHT) ? .04 : 0.), .20, .80);
    divider = grip();
    const bool over = ui.over(divider) || ui.isDown(handle);
    const auto cx = divider.middle().x;
    ui.fill(sample, ui.look.pale(), 15);
    ui.fill({x + 5, y + 5, w * split - 10, 48}, ui.look.groove(), 11);
    const auto ink = ui.look.soft();
    for (int j = 0; j < 3; ++j) {
        const double length = std::min(79., (w * split - 34) * (j == 1 ? .65 : 1));
        ui.fill({x + 16, y + 16 + 11 * j, length, 4}, ink, 2);
    }
    ui.fill({cx + 15, y + 16, std::min(110., (w * (1 - split) - 30) * .84), 6}, ink, 3);
    ui.fill({cx + 15, y + 32, std::min(72., (w * (1 - split) - 30) * .60), 4}, ink, 2);
    ui.fill({cx - 2, y + 8, 4, 42}, over ? ui.look.strong() : ui.look.ink(), 2);
    if (ui.focus(handle))
        ui.focusRing(divider.in(3), 8, 1);
    ui.words(L"Drag the divider to try your arrows.", {x, sample.bottom() + 5, w, 21}, {14, 600}, ui.look.ink(), Side::Middle);
    ui.words(L"Colors follow the Dot tab.", {x, sample.bottom() + 26, w, 19}, {13, 500}, ui.look.soft(), Side::Middle);
}
/// In place of the settings. The real pointer changes along with it, as it is the dot over the app.
void Pages::editDot() {
    const bool window = where == Where::Window;
    DotStyle &s = prefs.dot;
    const DotStyle before = s;
    const double w = std::min(all.w - 36, window ? 482. : 344.), left = (all.w - w) / 2, gap = window ? 8 : 10;
    const double shown = window ? 82 : 93, rows = window ? 113 : 122, says = window ? 17 : 34;
    const double from = head + 6, to = all.h - (window ? 12 : foot + 6), high = 36 + 32 + shown + rows + 83 + says + 5 * gap;
    double y = from + std::max(0., (to - from - high) / 2);
    ui.enabled = mixing.row < 0;
    ui.words(L"Cursor", {left, y, w / 2, 36}, {21, 800}, ui.look.ink());
    const Press strong = Press::strong(36);
    Press bare = Press::bare(36, 15, false);
    bare.side = 12;
    const double done_ = ui.widthOf(strong, L"Done"), reset = ui.widthOf(bare, L"Reset");
    if (cursorSheet != 4)
        ui.describe(id("dot reset"), {left + w - done_ - 8 - reset, y, reset, 36},
                    L"Reset this cursor tab");
    ui.describe(id("dot done"), {left + w - done_, y, done_, 36}, L"Done editing the cursor");
    if (cursorSheet != 4 && ui.press(id("dot reset"), {left + w - done_ - 8 - reset, y, reset, 36}, bare,
                                     L"Reset", Icon::None,
                                     cursorSheet == 3   ? L"Reset shape, palette and effects"
                                     : cursorSheet == 2 ? L"Restore the arrows"
                                     : cursorSheet == 1 ? L"Restore the text cursor"
                                                        : L"Restore the gold dot")) {
        if (cursorSheet == 3) {
            s.decor = {};
            s.apply(tipColors[0]);
        } else if (cursorSheet == 2)
            s.arrows = {};
        else if (cursorSheet == 1)
            s.text = {};
        else {
            s = {};
            s.text = before.text;
            s.arrows = before.arrows;
            s.decor = before.decor;
        }
    }
    bool leave_ = ui.press(id("dot done"), {left + w - done_, y, done_, 36}, strong, L"Done");
    y += 36 + gap;
    cursorSheet = ui.segments(id("cursor type"), {left, y, w, 32},
                              {L"Dot", L"Text", L"Arrows", L"Styles", L"Tools"}, cursorSheet);
    y += 32 + gap;
    if (cursorSheet != 3) { accents.stop(); previewBeat = -1; }
    if (cursorSheet >= 2) {
        if (cursorSheet == 2) arrowControls({left, y, w, shown}, gap);
        else if (cursorSheet == 4)
            toolControls({left, y, w, to - y});
        else styles({left, y, w, shown}, gap);
        if (cursorSheet == 3 && mixing.row == 17 && blend())
            s.decor.ink = PalettePicker::rgb(mixing.tone);
        if (!(s == before) && !ui.isDown(id("effect intensity")))
            changed();
        if (mixing.row < 0 && (leave_ || ui.take(VK_ESCAPE) || ui.take(VK_RETURN))) {
            editing = false;
            cursorSheet = 0;
            divider = {};
            split = .38;
            accents.stop();
            ui.forget();
            ui.again();
        }
        return;
    }
    const bool editingText = cursorSheet == 1;
    if (editingText && (!textPreview || !(previewStyle == s))) {
        const int side = Pointer::textSide(128, s);
        auto pixels = Pointer::picture(side, previewStyle = s, false, TextMouse::Phase::Hover);
        for (size_t i = 0; i < pixels.size(); i += 4)
            for (int c = 0; c < 3; c++)
                pixels[i + c] = uint8_t((pixels[i + c] * pixels[i + 3] + 127) / 255);
        textPreview = ui.art(pixels.data(), side, side, side * 4, 4, .5, .5);
    }
    // Actual size and enlarged, on both light and dark backgrounds.
    const Colour pale = with(toneOf(0xfff9f1)), dark = with(toneOf(0x282434));
    ui.fill({left, y, w / 2 + 22, shown}, pale, 22);
    ui.fill({left + w / 2, y, w / 2, shown}, dark, 22);
    ui.fill({left + w / 2, y, 22, shown}, dark);
    for (int i = 0; i < 2; i++) {
        const double between = window ? 27 : 20, x = left + w / 4 + i * w / 2 - (20 + between + 74) / 2;
        if (editingText) {
            ui.place(textPreview, {x + 20, y + shown / 2});
            const double zoom = s.text.beam() ? std::min(2.25, (shown - 6) / (s.text.length() + s.text.width() + 2)) : 2.25;
            ui.place(textPreview, {x + 20 + between + 37, y + shown / 2}, zoom);
            continue;
        }
        dotSample({x + 10, y + shown / 2}, 1);
        dotSample({x + 20 + between + 37, y + shown / 2}, 4);
    }
    y += shown + gap;
    if (editingText) {
        auto &pen = s.text;
        pen.kind = TextPointer::Kind(ui.segments(id("text styles"), {left, y, w, 34}, {L"My dot", L"I-beam", L"Slim", L"Split", L"Ring"}, int(pen.kind)));
        y += 34 + gap;
        if (pen.beam()) {
            dyes(13, {left, y, w, 42}, L"Ink", Mark, pen.color, DotStyle::ink);
            ui.bar(id("text height"), {left, y + 48, w, 38}, L"Height", beamSize.label(pen.height), pen.height, 14, 32, 1);
            ui.bar(id("text weight"), {left, y + 93, w, 38}, L"Weight", penWeight.label(pen.weight), pen.weight, 1, 3, .5);
        } else {
            ui.words(L"Try selecting a word or typing here.", {left, y + 8, w, 24}, {15, 700}, ui.look.ink(), Side::Middle);
            leave_ |= ui.field(id("practice"), {left, y + 42, w, 40}, practice, L"Try your text cursor", {16, 500}, 80).done;
            ui.words(pen.kind == TextPointer::Ring ? L"The center stays clear for reading." : L"Uses your dot colors. This sample isn’t saved.",
                     {left, y + 92, w, 22}, {13, 600}, ui.look.ink(), Side::Middle);
        }
        y += 138 + gap;
        const wchar_t *hint = pen.kind == TextPointer::Dot ? L"The dot gets smaller when you select text." : L"Your app still controls its insertion caret.";
        ui.words(hint, {left, y, w, 17}, {14, 500}, ui.look.ink(), Side::Middle);
        ui.words(prefs.typing ? L"Type to hide the mark. Move to show it again." : L"Turn on Typing to hide the mark as you type.",
                 {left, y + 18, w, 17}, {14, 500}, ui.look.ink(), Side::Middle);
    } else {
        const double each = (rows - 2) / 3;
        dyes(10, {left, y, w, each}, L"Outer", Mark, s.outer, DotStyle::cream);
        dyes(11, {left, y + each + 1, w, each}, L"Outline", Mark, s.outline, DotStyle::ink);
        dyes(12, {left, y + 2 * (each + 1), w, each}, L"Inner", Mark, s.inner, DotStyle::gold);
        y += rows + gap;
        ui.bar(id("dot size"), {left, y, w, 38}, L"Dot size", dotSize.label(s.diameter), s.diameter, DotStyle::least, DotStyle::most, 1);
        ui.bar(id("dot inside"), {left, y + 45, w, 38}, L"Inner circle", insideSize.label(s.innerPercent), s.innerPercent, DotStyle::leastInner, DotStyle::mostInner, 5);
        y += 83 + gap;
        ui.words(L"The center stays on your click point for every pet.", {left, y, w, 17}, {14, 500}, ui.look.ink(), Side::Middle);
    }
    if (const int row = mixing.row; row >= 0) {
        if (blend())
            (row == 10 ? s.outer : row == 11 ? s.outline : row == 12 ? s.inner : s.text.color) = dyeOf(mixing.tone);
    } else if (ui.take(VK_ESCAPE) || ui.take(VK_RETURN))
        leave_ = true;
    if (!(s == before))
        changed();
    if (leave_) {
        editing = false;
        cursorSheet = 0;
        split = .38;
        divider = {};
        practice = L"Shadow is sleeping.";
        ui.forget();
        ui.again();
    }
}
} // namespace win
