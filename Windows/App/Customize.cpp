// Where a pet gets a name, another look, something to wear and a personality, and where new cats are
// made. One draft for one pet: neither the one on the desktop nor what is kept about him changes
// before Done. The counterpart of PetStudio.swift, WardrobeShelf.swift, StudioPreview.swift and
// PetColors.swift. And at the end where the dot gets its colours, as in DotEditor.swift.
#include "Pages.hpp"
#include "PetFraming.hpp"
#include "PoseEditor.hpp"
#include "PetFiles.hpp"
#include "Pointer.hpp"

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
    wstring who;        // whom one was looking at when it began
    bool fresh = false, duplicate = false; // a new pet of the selected species
    wstring base;       // whose body he has
    bool readFaces = false;
    std::map<wstring, Art> designs;
    Profile profile;
    MeshRef mesh;
    std::unique_ptr<PoseEditor> poses;
    bool choosingMovement = false, guide = false, copied = false;
    int audition = SCWalk;
    CatRef dressed;
    Sheet sheet = Sheet::Colours;
    Rack rack = Rack::Sets;
    int coatPage = -1, setPage = -1; // Auto-select the saved look or outfit until the first choice.
    int setMode = -1, browsing = 0;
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
    } samples[6], winter, motions;
    // Cache a cropped still of each performance for the current pet and outfit.
    struct {
        vector<Art> pictures;
        Finish on;
        uint64_t body = 0;
    } costumes, pieces;
};
namespace {
/// How he stands while one looks for something of this kind.
double facingFor(Pages::Rack r) {
    switch (r) {
    case Pages::Rack::Sets: return -.62;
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
    case Pages::Rack::Sets:
    case Pages::Rack::Neck: return;
    }
}
} // namespace
Pages::Pages(Studio &s, Prefs &p, House h) : ui(s), studio(s), prefs(p), house(std::move(h)) {}
Pages::~Pages() = default;
void Pages::putAside() {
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
    d.sheet = d.mesh ? Sheet::Model : Sheet::Personality;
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
        d.poses = std::make_unique<PoseEditor>(d.dressed, d.profile, d.mesh, d.yaw);
        ui.forget();
        ui.again();
    } catch (const std::exception &e) { house.issue(wide(e.what())); }
}
void Pages::importClips(const wstring &path) {
    if (animating()) draft->poses->importFile(path);
}
void Pages::tailor() {
    Draft &d = *draft;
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
    const double w = std::min(all.w - 48, 1060.), h = std::min(all.h - 88, 558.), form = std::min(498., std::max(392., w * .52));
    const double left = (all.w - w) / 2, top_ = 60 + (all.h - 60 - 22 - h) / 2;
    ui.enabled = mixing.row < 0 && !d.leaving && !d.guide;
    // Its own row at the top. The three buttons of the window are to the right of it.
    const double y = 11;
    const wstring title = d.duplicate ? L"New copy" : d.fresh ? (d.mesh ? L"Import a pet" : L"Create " + speciesInfo(d.dressed->family).withArticle()) : L"Customize";
    ui.words(title, {24, y, 200, 38}, ui.fitted(title, {19, 800}, 190, .85), ui.look.ink());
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
        d.coatPage = d.setPage = d.setMode = -1;
        d.browsing = 0;
        if (!d.mesh && (d.fresh || made_))
            d.profile.nickname = d.fresh ? prefs.newName() : prefs.called(d.who);
        d.yaw = facing;
        d.reaction = 0;
        d.paws = false;
        ui.again();
    }
    if (made_) {
        const Box b{x - 36, y + 1, 36, 36};
        top.push_back(b);
        Press disc = Press::disc(36);
        disc.size = 15;
        if (ui.press(id("remove"), b, disc, L"", Icon::Bin, L"Remove this custom pet"))
            d.leaving = true;
        x -= 44;
    }
    if (button("export pet", bare, L"Export", L"Save a portable .shadowpet file (Ctrl+S)"))
        house.petFile(true);
    if (!d.fresh) {
        const Box copy{x - 36, y + 1, 36, 36};
        top.push_back(copy);
        ui.describe(id("duplicate draft"), copy, L"Make a copy");
        if (ui.press(id("duplicate draft"), copy, Press::disc(36), L"", Icon::Restore,
                     L"Make a copy with this look, movement and poses")) {
            d.fresh = d.duplicate = true;
            d.profile.base = d.base;
            d.profile.nickname = prefs.newName();
            d.profile.made = 0;
            ui.again();
        }
        x -= 44;
    }
    const Box guide{x - 36, y + 1, 36, 36};
    top.push_back(guide);
    if (ui.press(id("pet guide"), guide, Press::disc(36), L"", Icon::Question, L"Make a model or copy instructions for an AI assistant")) {
        d.guide = true;
        d.copied = false;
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
    const bool canChoose = d.fresh || made_;
    const double moveWidth = canChoose ? 114 : 0;
    save |= ui.field(id("nickname"), {inner.x + says, inner.y, inner.w - says - moveWidth, 38}, d.profile.nickname, d.base, {16, 700}, Profile::longest).done;
    if (canChoose) {
        const Box moves{inner.right() - 106, inner.y, 106, 38};
        if (ui.press(id("movement menu"), moves, Press::pill(), [&](const Box &b, Colour c) {
                auto label = wstring(speciesInfo(d.dressed->movement()).noun);
                label.front() = wchar_t(std::towupper(label.front()));
                ui.words(L"Moves like", {b.x + 12, b.y + 2, 75, 15}, {11, 600}, ui.look.ink(.78));
                ui.words(label, {b.x + 12, b.y + 15, 78, 20}, ui.fitted(label, {14, 800}, 73, .8), c);
                ui.icon(d.choosingMovement ? Icon::Up : Icon::Down, {b.right() - 15, b.middle().y}, 11, c);
            })) {
            d.choosingMovement = !d.choosingMovement;
            d.reaction = 0;
            ui.again();
        }
        ui.help(id("movement menu"), moves, L"Choose another walk, voice, greeting and treat");
    }
    const Sheet was = d.sheet;
    const Box tabs{inner.x, inner.y + 53, inner.w, 40};
    if (d.choosingMovement) {
        movement({inner.x, tabs.y, inner.w, inner.bottom() - tabs.y});
    } else {
        vector<Sheet> sheets;
        vector<wstring> titles;
        const auto tab = [&](Sheet item, const wchar_t *name) {
            sheets.push_back(item);
            titles.emplace_back(name);
        };
        if (d.mesh)
            tab(Sheet::Model, L"Model");
        else {
            if (canChoose) tab(Sheet::Looks, L"Looks");
            tab(Sheet::Features, canChoose ? L"Shape" : L"Features");
            tab(Sheet::Colours, L"Colors");
            tab(Sheet::Details, L"Details");
            tab(Sheet::Outfit, L"Outfit");
            if (d.dressed->costumesAllowed()) tab(Sheet::Memes, L"Sets");
        }
        tab(Sheet::Personality, L"Motion");
        const auto selected = std::find(sheets.begin(), sheets.end(), d.sheet);
        const int next = ui.segments(id("sheets"), tabs, titles, selected == sheets.end() ? 0 : int(selected - sheets.begin()));
        if (next >= 0)
            d.sheet = sheets[size_t(next)];
        if (d.sheet != was) {
            d.reaction = 0;
            d.paws = false;
            d.yaw = d.sheet == Sheet::Personality ? -1.16 : d.sheet == Sheet::Outfit ? facingFor(d.rack) : -.38;
        }
        const Box rest{inner.x, inner.y + 108, inner.w, inner.h - 108};
        switch (was) {
        case Sheet::Model: fitModel(rest); break;
        case Sheet::Looks: looks(rest); break;
        case Sheet::Features: features(rest); break;
        case Sheet::Colours: colours(rest); break;
        case Sheet::Details: details(rest); break;
        case Sheet::Outfit: outfit(rest); break;
        case Sheet::Memes: sets(rest); break;
        case Sheet::Personality: personality(rest); break;
        }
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
            case 14: f.glintColor = dye; break;
            case 15: f.tipColor = dye; break;
            default: f.fabric = dye;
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
        if (was == Sheet::Outfit && !f.meme)
            d.setMode = 1, d.browsing = 0;
        if (was == Sheet::Colours && (f.coat != before.coat || f.eyes != before.eyes || f.otherEye != before.otherEye))
            f.ownMemeCoat = true;
    }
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
    const wstring name = prefs.called(d.who), says = L"The original pet and your other designs will stay in Pets.";
    const Type small_{15, 500};
    const double wide = 420, high = ui.high(says, small_, wide - 40);
    const Box in = ui.card(L"Remove " + name + L" from Pets?", all, wide, 64 + high + 20 + 40 + 18, open, false);
    ui.paragraph(says, {in.x, in.y, in.w, high}, small_, ui.look.ink(.84));
    const Press pale = Press::pale(40), strong = Press::strong(40);
    const wstring remove = wstring(L"Remove ") + speciesInfo(d.dressed->family).noun;
    const double w = ui.widthOf(strong, remove), c = ui.widthOf(pale, L"Cancel"), y = in.bottom() - 40;
    if (ui.press(id("stay"), {in.right() - w - 8 - c, y, c, 40}, pale, L"Cancel"))
        open = false;
    const Box go{in.right() - w, y, w, 40};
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
    const double side = std::min(b.w, b.h - 114), high = 37 + 10 + side + 10 + 40, y = b.y + (b.h - high) / 2;
    ui.words(name, {b.x, y, b.w - 118, 37}, ui.fitted(name, {29, 800, -.75}, b.w - 120, .52), ui.look.dark ? ui.look.strong() : ui.look.ink(), Side::Middle);
    const Box animate{b.right() - 112, y + 1, 112, 35};
    ui.describe(id("animate pet"), animate, L"Animate this pet");
    if (ui.press(id("animate pet"), animate, Press::pill(8, 14), L"Animate", Icon::Sparkle,
                 L"Edit poses, add keyframes or import clips")) animatePet();
    const Box plate{b.x + (b.w - side) / 2, y + 47, side, side};
    const Spot m = plate.middle();
    ui.disc(m, side / 2, ui.look.moon());
    const bool audition = d.sheet == Sheet::Model || d.sheet == Sheet::Personality || d.choosingMovement;
    const int clip = audition ? d.audition : d.sheet == Sheet::Outfit        ? d.rack == Rack::Sets || d.rack == Rack::Clothes || d.rack == Rack::Back ? SCIdle : SCSit
                     : d.sheet == Sheet::Looks       ? SCSit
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
    const bool audible = plays && prefs.sound && !ui.reduced && d.reaction && clip == SCIdle;
    if (!audible)
        d.silence();
    const double dt = std::clamp(now - d.last, 0., .08);
    d.last = now;
    if (plays) {
        d.phase = std::fmod(d.phase + dt * d.profile.motion.value_or(prefs.shared).speed / sc_clip(clip).seconds, 1.);
        ui.again(clip == SCWalk ? 0 : 1 / 30.);
    }
    d.framing.look(*d.dressed, clip, d.yaw, clip == SCIdle ? d.reaction : SCFlourishNone);
    SCPortrait p{};
    sc_model_portrait(d.dressed->motion(), clip, d.phase, d.yaw, d.framing.scale * side * k, &p);
    if (d.reaction && d.progress < 1 && clip == SCIdle) {
        if (plays) {
            d.progress = std::min(1., d.progress + dt * d.profile.motion.value_or(prefs.shared).speed / std::max(.01, sc_flourish_seconds(d.reaction)));
            const auto cue = d.beats.accent(d.reaction, d.progress);
            if (audible && cue != Noise::None) {
                Foley::play(cue, prefs.effectsVolume, d.reaction, true);
                d.heard = true;
            }
        }
        sc_model_flourish(d.dressed->motion(), d.reaction, d.progress, -1, d.phase, d.yaw, d.framing.scale * side * k, &p);
    }
    const RECT within{LONG(plate.x * k), LONG(plate.y * k), LONG(plate.right() * k), LONG(plate.bottom() * k)};
    ui.lift();
    studio.draw(*d.dressed, p, *ui.page, (plate.x + d.framing.middle.x * side) * k, (plate.y + d.framing.middle.y * side) * k, !d.dressed->paleLine, true, &within);
    ui.lower();
    const Press disc = [] { Press s = Press::disc(40); s.size = 15; return s; }();
    const double row = plate.bottom() + 10, x = m.x - 20 - (audition ? 57 : 0);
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
        const Box action{x + 101, row + 3, 105, 34};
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
    if (d.setMode < 0)
        d.setMode = !f.meme && f.hasSet() ? 1 : 0;
    const Box tabs{area.x, area.y, area.w, 34};
    const int previousMode = d.setMode;
    d.setMode = ui.segments(id("set mode"), tabs, {L"Full sets", L"Pieces"}, d.setMode);
    if (previousMode != d.setMode && d.setMode && f.setAction())
        d.browsing = f.setAction();
    const double tab = (tabs.w - 10) / 2;
    for (int i : {0, 1})
        ui.describe(Ui::choiceKey(id("set mode"), i), {tabs.x + 4 + i * (tab + 2), tabs.y + 4, tab, tabs.h - 8},
                    i ? L"Pieces" : L"Full sets", Ui::Role::Tab, d.setMode == i, id("set mode"));
    const Box content{area.x, area.y + 42, area.w, area.h - 42 - 41};
    if (d.setMode)
        setPieces(content, choices);
    else
        wholeSets(content, choices);

    const double y = area.bottom() - 33;
    const auto *active = costume(f.setAction(), d.dressed->family);
    const auto *shown = d.setMode ? costume(d.browsing, d.dressed->family) : nullptr;
    const bool ready = active && (!shown || active == shown);
    const auto items = f.wearing();
    const auto n = std::count_if(items.begin(), items.end(), [](int v) { return v != 0; });
    const auto worn = shown ? std::count(items.begin(), items.end(), shown->kind) : 0;
    const bool mixed = shown && worn && worn < n;
    if (!d.setMode && !n) {
        ui.words(L"Choose a set to try its reaction.", {area.x, y, area.w, 32}, {14, 600}, ui.look.ink(.82), Side::Middle);
        return;
    }
    Press light = Press::pale(32), strong = Press::strong(32);
    if (d.setMode) {
        light.side = 11;
        strong.side = 13;
        light.size = strong.size = 14;
    }
    double right = area.right();
    const auto button = [&](Id key, const Press &press, const wchar_t *title, const wstring &hint) {
        const double width = ui.widthOf(press, title);
        const Box box{right - width, y, width, 32};
        right -= width + 7;
        ui.describe(key, box, hint);
        return ui.press(key, box, press, title, Icon::None, hint);
    };
    if (ready) {
        const bool enabled = ui.enabled;
        ui.enabled = enabled && !ui.reduced;
        if (button(id("replay costume"), strong, L"Replay", wstring(L"Replay ") + active->action))
            previewMeme(active);
        ui.enabled = enabled;
    } else if (shown) {
        const auto required = selection(sc_set_all(shown->kind));
        const bool matched = worn == std::count(required.begin(), required.end(), shown->kind);
        if (button(id("wear all"), strong, matched ? L"Use set" : L"Wear all", wstring(L"Complete ") + shown->title)) {
            for (int slot = SCSetHead; slot <= SCSetNeck; ++slot)
                if (sc_set_piece_name(shown->kind, slot))
                    f.equip(slot, shown);
            // Two fox sets can coexist. An explicit choice wins over the
            // usual preference for the one on the head.
            if (f.setAction() != shown->kind)
                f.wearMeme(shown);
            previewMeme(shown);
        }
    }
    if (mixed && button(id("remove set pieces"), light, L"Remove set", wstring(L"Remove just the ") + shown->title + L" pieces")) {
        for (int slot = SCSetHead; slot <= SCSetNeck; ++slot)
            if (items[slot] == shown->kind)
                f.equip(slot, nullptr);
        previewMeme(nullptr);
    }
    if (n && button(id("remove costume"), light, mixed ? L"Clear all" : L"Take off", L"Remove all set pieces and restore the regular outfit")) {
        f.wearMeme(nullptr);
        previewMeme(nullptr);
    }
    const double left = right - area.x;
    if (ready && left >= 107) {
        ui.toggle(id("my colors"), {area.x, y + 16}, L"My colors", {13.5, 700}, f.ownMemeCoat);
        ui.describe(id("my colors"), {area.x, y, 107, 32}, L"My colors", Ui::Role::Check, f.ownMemeCoat);
    } else if (left >= 65) {
        const auto *hint = !n ? L"Pick a piece to wear it." : !shown ? L"Mixing pieces · ordinary greeting" :
                           mixed ? L"Mix & match" : ready ? L"Complete" : L"Match all pieces";
        ui.words(hint, {area.x, y, left, 32}, ui.fitted(hint, {13.5, 600}, left - 2, .76), ui.look.ink(.82));
    }
}

// Browsing only changes the cards below the switcher. It never
// applies a whole set or replaces the selection on the turntable.
void Pages::setPieces(const Box &b, const vector<const Costume *> &choices) {
    auto &d = *draft;
    auto &f = d.profile.finish;
    const auto items = f.wearing();
    const auto count = [&](int kind) {
        return int(std::count(items.begin(), items.end(), kind));
    };
    const auto total = [](int kind) {
        const auto all = selection(sc_set_all(kind));
        return int(std::count(all.begin(), all.end(), kind));
    };
    const auto find = [&](int kind) {
        auto it = std::find_if(choices.begin(), choices.end(), [&](const Costume *c) { return c->kind == kind; });
        return int(it - choices.begin());
    };
    const int n = int(choices.size());
    int index = find(d.browsing);
    if (index == n) {
        index = find(f.setAction());
        for (int piece : items)
            if (index == n && piece)
                index = find(piece);
        if (index == n)
            index = 0;
        d.browsing = choices[index]->kind;
    }
    const auto *style = choices[index];
    const int kind = style->kind, have = count(kind), needed = total(kind);
    if (!needed)
        return;
    const auto progress = std::to_wstring(have) + L" of " + std::to_wstring(needed);
    const wstring status = wstring(style->action) + (f.setAction() == kind ? L"  ·  Ready" : L"");
    const Box line{b.x, b.y, b.w, 49};
    const auto previous = id("previous set"), next = id("next set"), picker = id("browse sets");
    const Press step = Press::disc(34);
    const Box back = Box::around({line.x + 17, line.middle().y}, 34, 34);
    const Box forward = Box::around({line.right() - 17, line.middle().y}, 34, 34);
    const Box title{line.x + 40, line.y, line.w - 80, line.h};
    ui.describe(previous, back, L"Previous set");
    ui.describe(picker, title, wstring(style->title) + L", " + progress + L" pieces, " + status);
    ui.describe(next, forward, L"Next set");
    int to = index;
    if (ui.press(previous, back, step, L"", Icon::Previous, L"Previous set"))
        to = (index + n - 1) % n;
    const bool open = ui.press(picker, title, Press::bare(49, 15, false), [&](const Box &q, Colour ink) {
        const Type t = ui.fitted(style->title, {16, 800}, q.w - 83, .75);
        const double width = ui.wide(style->title, t);
        const double x = q.middle().x - (width + 74) / 2;
        ui.words(style->title, {x, q.y + 1, width, 23}, t, ink);
        ui.icon(Icon::Down, {x + width + 10, q.y + 13}, 11, ink);
        const Box badge{x + width + 22, q.y + 3, 52, 20};
        ui.fill(badge, have == needed ? ui.look.strong() : ui.look.full(), 10);
        ui.words(progress, badge, {12, 800}, have == needed ? ui.look.onStrong() : ink, Side::Middle);
        ui.words(status, {q.x, q.y + 23, q.w, 22}, ui.fitted(status, {13, 650}, q.w - 10, .8), ui.look.ink(.78), Side::Middle);
    });
    ui.help(picker, title, L"Browse sets without changing your outfit. Use the left and right arrows.");
    if (ui.press(next, forward, step, L"", Icon::Next, L"Next set"))
        to = (index + 1) % n;
    if (ui.selected(previous) || ui.selected(picker) || ui.selected(next)) {
        if (ui.take(VK_LEFT)) to = (index + n - 1) % n;
        if (ui.take(VK_RIGHT)) to = (index + 1) % n;
    }
    if (open) {
        vector<wstring> menu;
        for (const auto *entry : choices)
            menu.push_back(wstring(entry->title) + L"   " + std::to_wstring(count(entry->kind)) + L"/" + std::to_wstring(total(entry->kind)));
        const int choice = house.audition(menu);
        if (choice >= 0 && choice < n)
            to = choice;
    }
    if (to != index) {
        d.browsing = choices[to]->kind;
        ui.again();
    }

    vector<int> slots;
    for (int i = SCSetHead; i <= SCSetNeck; ++i)
        if (sc_set_piece_name(kind, i))
            slots.push_back(i);
    const double gap = 8, wide = (b.w - (needed - 1) * gap) / needed;
    const double high = b.h - line.h - 5;
    // Render real geometry for the loose accessories. Clothes and neckwear
    // stay on the animal so the shape of the garment remains recognizable.
    const Finish clean = f.in({});
    Finish cacheKey = clean;
    cacheKey.wearMeme(style);
    auto &cache = d.pieces;
    if (cache.body != d.dressed->body || cache.on != cacheKey || cache.pictures.size() != slots.size()) {
        cache.pictures.assign(slots.size(), {});
        cache.on = cacheKey;
        cache.body = d.dressed->body;
        ui.lift();
        constexpr int pixels = 480;
        auto page = studio.canvas({pixels, pixels});
        vector<uint8_t> data(pixels * pixels * 4);
        for (size_t i = 0; page && i < slots.size(); ++i) {
            const int slot = slots[i];
            Finish one = clean;
            one.equip(slot, style);
            one.ownMemeCoat = true;
            const auto actor = dressed(d.dressed, one);
            if (slot <= SCSetBack) {
                for (double zoom : {1.5, 1.05, .70}) {
                    if (studio.piece(*actor, slot, *page, zoom) &&
                        studio.read(*page, page->size, data.data(), pixels * 4)) {
                        cache.pictures[i] = croppedCard(ui, data, pixels, true);
                        if (cache.pictures[i])
                            break;
                    }
                }
            }
            if (!cache.pictures[i]) {
                const auto body = sample(*actor, slot == SCSetNeck ? SCSit : SCIdle, pieceSlots[slot].yaw, pixels);
                if (body && studio.read(*body, body->size, data.data(), pixels * 4))
                    cache.pictures[i] = croppedCard(ui, data, pixels, false);
            }
        }
        ui.lower();
    }
    int change = -1;
    for (int i = 0; i < needed; ++i) {
        const int slot = slots[i];
        const auto &part = pieceSlots[slot];
        const auto label = win::wide(sc_set_piece_name(kind, slot));
        const bool on = items[slot] == kind;
        const Box card{b.x + i * (wide + gap), line.bottom() + 5, wide, high};
        const auto key = id("set piece", kind * 8 + slot);
        ui.describe(key, card, label + L", " + part.title, Ui::Role::Check, on);
        if (ui.hit(key, card))
            change = slot;
        if (ui.selected(key)) {
            int adjacent = ui.take(VK_LEFT) ? i - 1 : ui.take(VK_RIGHT) ? i + 1 : i;
            if (adjacent != i && adjacent >= 0 && adjacent < needed)
                ui.focusKey(id("set piece", kind * 8 + slots[adjacent]));
        }
        const double glow = ui.lit(key, ui.over(card));
        ui.fill(card, on ? ui.look.full() : mix(ui.look.pale(), ui.look.paleLit(), glow), 15);
        if (on) ui.edge(card.in(1), ui.look.strong(), 2, 14);
        if (const auto &picture = cache.pictures[i]) {
            const double space = high - 41;
            const double inset = slot <= SCSetBack ? 12 : 4;
            const double scale = std::min({(wide - 24) / picture.w, (space - inset * 2) / picture.h, 2.});
            ui.place(picture, {card.middle().x, card.y + space * .5 + 3}, scale);
        }
        const Spot check{card.right() - 15, card.y + 15};
        if (on) {
            ui.disc(check, 8.5, ui.look.strong());
            ui.icon(Icon::Check, check, 10, ui.look.onStrong());
        } else
            ui.ring(check, 7, ui.look.ink(.48), 1.5);
        ui.words(label, {card.x, card.bottom() - 40, wide, 20}, ui.fitted(label, {14, 800}, wide - 10, .72), ui.look.ink(), Side::Middle);
        const auto category = wstring(part.title) + (on ? L"  ·  On" : L"");
        ui.words(category, {card.x, card.bottom() - 22, wide, 16}, {12, 650}, ui.look.ink(.76), Side::Middle);
        if (ui.focus(key))
            ui.focusRing(card, 15, 1);
        ui.help(key, card, wstring(on ? L"Take off " : L"Wear ") + label + L" · " + part.title);
    }
    if (change >= 0) {
        f.equip(change, items[change] == kind ? nullptr : style);
        previewMeme(f.setAction() == kind ? style : nullptr);
        if (!d.reaction)
            d.yaw = pieceSlots[change].yaw;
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
    if (ui.press(id("try greeting"), {b.right() - 82, y, 82, 24}, Press::bare(24, 13), L"Try it", Icon::Play, L"Play this reaction on the preview"))
        preview(d.profile.favorite);
    ui.enabled = enabled;
    y += 24 + gap;
    if (worn) {
        bool use = !f.regularReaction;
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
    Draft &d = *draft;
    Finish &f = d.profile.finish;
    const int rows = f.otherEye ? 5 : 4;
    const double fixed = 27 + 9 + 3, high = std::min(63., (b.h - fixed) / rows);
    double y = b.y;
    const auto *design = f.design(d.base);
    const auto row = [&](int n, const wchar_t *name, int family, Finish::Dye &dye) {
        uint32_t original = 0;
        if (design) {
            if (family == Coat)
                original = design->info.coat;
            else if (family == Eyes)
                original = design->info.iris;
            else if (family == Paper)
                original = design->info.accent;
        }
        if (dyes(n, {b.x, y, b.w, high}, name, family, dye, original)) {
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
        const int next = ui.choice(id("model pose"), boxes, selected, [&](int i, const Box &card, bool on, double lit, bool focus) {
            tile(card, samples.pictures[size_t(i)], pixels, names[size_t(i)].c_str(), on, lit, focus, false);
        }, names, 4);
        if (next >= 0 && next != selected) {
            d.audition = clips[next];
            d.paused = false;
            d.phase = 0;
            ui.again();
        }
    } else {
        ui.words(L"Up", {b.x, row, 43, 34}, {15, 700}, ui.look.ink());
        fit.zUp = ui.segments(id("model up"), {b.x + 43, row, b.w - 181, 34}, {L"Y", L"Z"}, fit.zUp) == 1;
        if (ui.press(id("rotate model"), {b.right() - 128, row, 128, 34}, Press::pill(), L"Rotate 90°", Icon::Redo))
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
    const auto files = CatFile::kind(d.dressed->family);
    if (files.empty())
        return;
    const auto choose = [&](const wstring &base, const PetDesign *look) {
        d.base = base;
        f.selectLook(look);
        d.yaw = -.34;
        d.paws = false;
        d.reaction = 0;
        ui.again();
    };
    if (woodland(d.dressed->family)) {
        // Each of these breeds has its own body. Choose it directly, without
        // borrowing a cat or dog coat from the designs atlas.
        vector<Box> cards;
        vector<wstring> labels;
        const int columns = files.size() > 6 ? 4 : files.size() > 4 ? 3 : 2;
        const double gap = 8, width = (b.w - gap * (columns - 1)) / columns;
        const int rows = (int(files.size()) + columns - 1) / columns;
        const double high = (b.h - (rows - 1) * gap) / rows;
        const double side = std::min({88., high - 34, width - 28});
        int current = -1;
        for (int i = 0; i < int(files.size()); ++i) {
            const auto &file = *files[size_t(i)];
            cards.push_back({b.x + i % columns * (width + gap), b.y + i / columns * (high + gap), width, high});
            labels.emplace_back(*file.breed ? file.breed : file.name);
            if (file.name == d.base)
                current = i;
        }
        const int next = ui.choice(id("base"), cards, current, [&](int i, const Box &at, bool on, double lit, bool focused) {
            const auto &file = *files[size_t(i)];
            ui.describe(Ui::choiceKey(id("base"), i), at, labels[i], Ui::Role::Option, on, id("base"));
            const Spot m{at.middle().x, at.middle().y - 12};
            ui.fill(at, on ? ui.look.full() : mix(ui.look.pale(), ui.look.paleLit(), lit), 18);
            ui.disc(m, side / 2, with({file.eye[0], file.eye[1], file.eye[2]}));
            if (const auto &art = portrait(L"/" + file.name, file.face))
                ui.place(art, m, (side - 6) / art.w);
            const auto &label = labels[size_t(i)];
            ui.words(label, {at.x, m.y + side / 2 + 3, at.w, 20}, ui.fitted(label, {15, 800}, width - 14, .72), ui.look.ink(), Side::Middle);
            if (on) {
                ui.edge(at.in(1), ui.look.strong(), 2, 17);
                Spot check{at.right() - 17, at.y + 17};
                ui.disc(check, 8.5, ui.look.strong());
                ui.icon(Icon::Check, check, 10, ui.look.onStrong());
            }
            if (focused)
                ui.focusRing(at, 18, 1.5);
        }, labels, columns);
        if (next != current && next >= 0)
            choose(files[size_t(next)]->name, nullptr);
        return;
    }
    // The shared Looks.png contains four tightly packed columns. A reduced build may lack
    // the atlas, in which case each design still has its name and its base pet's portrait.
    if (!std::exchange(d.readFaces, true)) {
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
    // Keep catalogue indices stable. Filter after slicing the four-column atlas.
    const auto *selected = f.design(d.base);
    vector<const PetDesign *> available[2];
    vector<const CatFile *> bases[2];
    for (const auto &look : PetDesign::all())
        if (bool(look.info.dog) == dog)
            for (const auto *file : files)
                if (file->name == look.base) {
                    available[look.classic()].push_back(&look);
                    bases[look.classic()].push_back(file);
                    break;
                }
    const bool both = !available[0].empty() && !available[1].empty();
    int page = d.coatPage < 0 ? (selected && selected->classic() ? 1 : 0) : d.coatPage;
    if (!both)
        page = available[0].empty() ? 1 : 0;
    const int columns = 4;
    const double gap = b.h < 290 ? 5 : 8, width = (b.w - 3 * gap) / columns;
    const double header = both ? 34 + gap : 0;
    if (both)
        d.coatPage = ui.segments(id("coat collection"), {b.x, b.y, b.w, 34}, {L"New coats", L"Classics"}, page);
    // Leave the original templates visible on both coat pages, including all 19 dogs.
    const int n = int(files.size()), across = n > 11 ? (n + 1) / 2 : n;
    const bool stacked = n > across;
    const double space = stacked ? 6 : std::min(8., (b.w - n * 23) / std::max(1, n - 1));
    const double side = std::min(stacked ? 30. : 38., (b.w + space) / across - space);
    const double block = stacked ? 2 * side + space : 38;
    const auto &entries = available[page];
    if (!entries.empty()) {
        const int rows = (int(entries.size()) + columns - 1) / columns;
        const double high = (b.h - header - (block + 28) - rows * gap) / rows;
        const double diameter = std::max(1., std::min({84., high - 23, width - 10.}));
        vector<Box> boxes;
        vector<wstring> labels;
        int current = -1;
        for (int i = 0; i < int(entries.size()); i++) {
            boxes.push_back({b.x + (i % columns) * (width + gap), b.y + header + (i / columns) * (high + gap), width, high});
            labels.push_back(entries[size_t(i)]->title);
            if (entries[size_t(i)] == selected)
                current = i;
        }
        const int next = ui.choice(id("design", page), boxes, current, [&](int i, const Box &at, bool on, double lit, bool focused) {
            const auto &look = *entries[size_t(i)];
            const auto &file = *bases[page][size_t(i)];
            const Spot center{at.middle().x, at.middle().y - 10};
            ui.disc(center, diameter / 2, with(toneOf(look.info.accent)));
            const auto face = d.designs.find(look.key);
            const auto &art = face != d.designs.end() && face->second ? face->second : portrait(L"/" + file.name, file.face);
            if (art)
                ui.place(art, center, diameter * .9 / art.w);
            ui.ring(center, diameter / 2, ui.look.ink(on ? 1. : .09 + .6 * lit), on ? 2.5 : 1.5);
            if (on) {
                const Spot check{center.x + diameter * .35, center.y + diameter * .35};
                ui.disc(check, 10.5, ui.look.card());
                ui.disc(check, 9, ui.look.strong());
                ui.icon(Icon::Check, check, 11, ui.look.onStrong());
            }
            if (focused)
                ui.focusRing(Box::around(center, diameter, diameter), diameter / 2, 1.5);
            ui.words(look.title, {at.x, center.y + diameter / 2 + 2, at.w, 18},
                     ui.fitted(look.title, {13.5, on ? 900 : 700}, at.w - 1, .73), ui.look.ink(), Side::Middle);
        }, labels, columns);
        if (next != current && next >= 0)
            choose(entries[size_t(next)]->base, entries[size_t(next)]);
    }
    const double y = b.bottom() - block - 1;
    ui.words(dog ? L"Original dogs" : L"Original cats", {b.x, y - 27, b.w, 20}, {14, 700}, ui.look.ink());
    vector<Box> boxes;
    vector<wstring> names;
    int chosen = -1;
    for (int i = 0; i < n; i++) {
        const int row = i / across, inRow = std::min(across, n - row * across);
        const double start = b.x + (b.w - inRow * side - (inRow - 1) * space) / 2;
        boxes.push_back({start + (i % across) * (side + space), y + (stacked ? row * (side + space) : (block - side) / 2), side, side});
        names.push_back(L"Base · " + files[size_t(i)]->name);
        if (!selected && files[size_t(i)]->name == d.base)
            chosen = i;
    }
    const int next = ui.choice(id("base"), boxes, chosen, [&](int i, const Box &at, bool on, double lit, bool focused) {
        const auto &file = *files[size_t(i)];
        ui.describe(Ui::choiceKey(id("base"), i), at, names[i], Ui::Role::Option, on, id("base"));
        const Spot m = at.middle();
        ui.disc(m, side / 2, with({file.eye[0], file.eye[1], file.eye[2]}));
        if (const auto &art = portrait(L"/" + file.name, file.face))
            ui.place(art, m, (side - 4) / art.w);
        if (on)
            ui.ring(m, side / 2, ui.look.ink(), 2.5);
        else if (lit > 0)
            ui.ring(m, side / 2, ui.look.ink(.55 * lit), 1.5);
        if (focused)
            ui.focusRing(at, side / 2, .5);
    }, names, stacked ? across : 0);
    if (next != chosen && next >= 0)
        choose(files[size_t(next)]->name, nullptr);
}

void Pages::features(const Box &b) {
    Draft &d = *draft;
    Finish &f = d.profile.finish;
    const Type label{14, 700};
    constexpr double says = 47 + 8, high = 37, gap = 7;
    double y = b.y;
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
    static const vector<wstring> names_{L"Presets", L"Neck", L"Hats", L"Clothes", L"Glasses", L"Back"};
    const double tight = 47, broad = 59, other = (b.w - 8 - 5 - broad - 2 * tight) / 3;
    vector<Box> boxes;
    double x = b.x + 4;
    for (int i = 0; i < 6; i++) {
        const double wide = i == int(Rack::Sets) ? broad : i == int(Rack::Neck) || i == int(Rack::Back) ? tight : other;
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
    was == Rack::Sets ? outfits(rest) : was == Rack::Neck ? neckwear(rest) : shelf(rest);
}
void Pages::neckwear(const Box &b) {
    Draft &d = *draft;
    Finish &f = d.profile.finish;
    constexpr double gap = 6;
    double y = b.y;
    const bool covered = d.dressed->costumesAllowed() &&
                         (f.wearing()[SCSetNeck] || (f.meme && f.appearance(d.dressed->family).wear != f.wear));
    const int chosen = covered ? -1 : int(f.wear);
    const int next = ui.segments(id("wear"), {b.x, y, b.w, 40}, namesOf(racks::wears), chosen);
    if (next >= 0 && next != chosen) {
        if (d.dressed->costumesAllowed())
            f.equip(SCSetNeck, nullptr);
        f.wear = Wear(next);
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
    if (d.setPage < 0) {
        d.setPage = 0;
        for (int i = 0; i < many; ++i)
            if (f.in(Finish::christmas(ChristmasLook(i))) == f)
                d.setPage = 1;
    }
    const bool winter = d.setPage == 1;
    d.setPage = ui.segments(id("outfit collection"), {b.x, b.y, b.w, 32}, {L"Everyday", L"Christmas"}, d.setPage);
    const auto recipe = [&](int i) { return winter ? Finish::christmas(ChristmasLook(i)) : freshSets[i].outfit(); };
    const auto name = [&](int i) { return winter ? racks::christmas[i] : freshSets[i].name; };
    constexpr double gap = 6, header = 32 + gap;
    const double wide = (b.w - 2 * gap) / 3, high = (b.h - header - 8 - 36 - gap) / 2, side = std::min(high - 25, wide);
    const int pixels = std::max(8, int(std::lround(side * k)));
    auto &s = winter ? d.winter : d.samples[int(Rack::Sets)];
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
        s.pictures[size_t(i)] = sample(*dressed(d.dressed, set), SCIdle, -.54, pixels);
        ui.lower();
    }
    const auto put = [&](const Finish &outfit) {
        if (!d.before)
            d.before = f;
        f = f.in(outfit);
        ui.again();
    };
    const int next = ui.choice(id("outfit set", winter), boxes, chosen, [&](int i, const Box &c, bool on, double lit, bool focused) {
        tile(c, s.pictures[size_t(i)], pixels, name(i), on, lit, focused);
    }, {}, 3);
    if (next != chosen && next >= 0)
        put(recipe(next));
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
    if (s.decor.shape != TipShape::Dot) {
        ui.place(sampleTip(), m, scale);
        return;
    }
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
    if (ui.press(id("dot reset"), {left + w - done_ - 8 - reset, y, reset, 36}, bare, L"Reset", Icon::None,
                 cursorSheet == 3 ? L"Reset shape, palette and effects" : cursorSheet == 2 ? L"Restore the arrows" :
                 cursorSheet == 1 ? L"Restore the text cursor" : L"Restore the gold dot")) {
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
    cursorSheet = ui.segments(id("cursor type"), {left, y, w, 32}, {L"Dot", L"Text cursor", L"Arrows", L"Styles"}, cursorSheet);
    y += 32 + gap;
    if (cursorSheet != 3) { accents.stop(); previewBeat = -1; }
    if (cursorSheet == 2 || cursorSheet == 3) {
        if (cursorSheet == 2) arrowControls({left, y, w, shown}, gap);
        else styles({left, y, w, shown}, gap);
        if (!(s == before))
            changed();
        if (leave_ || ui.take(VK_ESCAPE) || ui.take(VK_RETURN)) {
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
