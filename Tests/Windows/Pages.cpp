// Any page of the Windows app as a picture, without opening a window:
//   Pages.exe <folder> <scale> window:cats:Mochi:dark panel:settings:Mango:light ...
// After the page (cats, play, studio, settings), the pet and the light there can be more:
//   studio: tool=0..3 trick=1..8 camera focus=minutes  starterlook=0..11
//   help programs paused switched excused                                          what is on the page
//   dot outer=459fff outline= inner=ff557f dotsize=14 ratio=65                      the page for the
//   dot, and how it looks customize features christmas outfit hats clothes glasses back personality
//   where he gets his looks, and which sheet import=fig | import=acorn | import=glb examples under
//   Art/Creator, draft only sets newset=0..5 | christmas set=0..5 matching outfits starter library=0..13
//   shelf=0..5 loved=Jun needed=Jun                         starter applies to the whole invocation
//   preview orchard coast alpine pond topic=0..3 drawing=0..3                     Art Studio,
//   landscape, settings topic poses=0..5 | styles tipstyle=6,3 trail=3,3 clicks=2 pose and cursor
//   editors create looks design=shiba                                                      choose a coat
//   in the new pet creator fullsets setkey=geeble own=1 regular=1 set, own colors, regular greeting
//   piece=head,cheer piece=clothes,bongo                                          slot and stable source
//   key details glint=2 tip=1 glintdye=ff557f tipdye=459fff favorite=3                   painted tail,
//   eyes and greeting text=0..4 pen=32,3 dot, beam, slim beam, split, ring and beam height, weight
//   edges=0|1 noedges reduce ending=3                                               edge settings and
//   reduced motion sight=0..2 marked shape=0..4 aim=.25,.75 right                                 game
//   crosshair, position and list made=Juniper he is one that somebody has made from this one, and so are
//   others=3                                                                       so many more
//   name=Momo coat=8c533e eyes= other= beans= page= wear=1 pattern=2 tag=1 fabric=  how he looks, as
//   numbers from Racks.hpp hat=2 worn=3 frame=1 bag=1 ears=1 tail=2 head=1 marks=1 set=0 hatdye=
//   clothdye= glassdye= backdye= markdye=   and more of that mood=1 mellow, curious or playful
//   write=Momo                                                                     on the keyboard
//   862x541                                                                        its size in points
//   at=430,300  click=430,300  down=9,9  up=9,9  key=9  ctrl=51  wheel=200         what a hand does, in
//   this order glide=700,200,.3                                                                over
//   there in so many seconds shot a picture in between then=0.5 some time before it goes on seconds=2
//   from the last of that to the picture soak=2000,3 so many rounds: 1 turns the pages, 2 changes the
//   pet, 3 both, and
//                                                                                   4 opens Customize,
//                                                                                   looks at every rack
//                                                                                   and dresses him.
//                                                                                   Says what the app
//                                                                                   itself holds at the
//                                                                                   least in each
//                                                                                   quarter, and what
//                                                                                   Windows gives the
//                                                                                   whole process. Wine
//                                                                                   doesn't know that
// Says afterwards what the settings have become.
#include "../../Windows/App/Pages.hpp"
#include "StudioPresets.hpp"
#include "Encode.hpp"
#include <psapi.h>
namespace win { extern bool preloadTestLibrary; }
using namespace win;

/// What has been taken with `new` and not given back.
static std::atomic<int64_t> held{0}, pieces{0};
void *operator new(size_t n) {
    void *p = std::malloc(n ? n : 1);
    if (!p)
        throw std::bad_alloc();
    held += int64_t(_msize(p)), pieces++;
    return p;
}
// Keep the custom allocator boundary visible to GCC when this test is built with optimization.
[[gnu::noinline]] void operator delete(void *p) noexcept {
    if (p)
        held -= int64_t(_msize(p)), pieces--;
    std::free(p);
}
void operator delete(void *p, size_t) noexcept { operator delete(p); }

static vector<wstring> cut(const wstring &s, wchar_t by) {
    vector<wstring> parts{L""};
    for (const wchar_t c : s)
        c == by ? parts.push_back(L"") : void(parts.back() += c);
    return parts;
}
int wmain(int argc, wchar_t **argv) {
    if (argc < 4)
        return 2;
    taking_notes = true;
    for (int i = 3; i < argc; ++i)
        for (const auto &part : cut(argv[i], L':'))
            if (part == L"starter")
                preloadTestLibrary = false;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    const auto studio = Studio::open();
    if (!studio)
        return 1;
    const double k = _wtof(argv[2]);
    int bad = 0;
    for (int n = 3; n < argc; n++) {
        const auto words = cut(argv[n], L':');
        if (words.size() < 4) {
            std::printf("what is %s?\n", narrow(argv[n]).c_str());
            return 2;
        }
        Prefs prefs;
        prefs.choose(words[2]);
        Profile looks;
        int sheet = -1, others = 0;
        wstring imported;
        Pages::Rack rack = Pages::Rack::Neck;
        bool fresh = false, made = false, pose = false;
        const Where where = words[0] == L"panel" ? Where::Panel : Where::Window;
        const Page page = words[1] == L"play" ? Page::Play : words[1] == L"studio" ? Page::Studio : words[1] == L"settings" ? Page::Settings : Page::Cats;
        int soak = 0, what_ = 0;
        double w = where == Where::Panel ? Pages::panelWide : 862, h = where == Where::Panel ? Pages::height(page) : 541, wait = 2;
        bool excused = false;
        House house;
        house.preview = std::find(words.begin() + 4, words.end(), L"preview") != words.end();
        house.changed = [] {};
        updates::View update;
        house.updateView = [&] { return update; };
        house.cursorAvailable = [&] { return !excused; };
        house.status = [&] { return prefs.enabled ? L"On your desktop" : L"Paused"; };
        Pages *here = nullptr;
        house.customize = [&](bool another) { here->customize(another); };
        Pages pages(*studio, prefs, house);
        here = &pages;
        pages.page = page;
        int trick = 0, startFocus = 0, outfit = -1;
        struct Move {
            Event event;
            double wait = 0; // or only time goes by
            double glide = 0;
            bool shot = false;
        };
        vector<Move> hand;
        for (size_t i = 4; i < words.size(); i++) {
            const auto pair = cut(words[i], L'=');
            const wstring &what = pair[0], rest = pair.size() > 1 ? pair[1] : L"";
            double x = 0, y = 0;
            swscanf(rest.c_str(), L"%lf,%lf", &x, &y);
            Event e;
            e.at = {x, y};
            const uint32_t dye = uint32_t(wcstoul(rest.c_str(), nullptr, 16));
            if (what == L"updates") {
                using namespace updates;
                pages.updatesOpen = rest != L"badge";
                update.daily = !rest.empty();
                update.checked = L"Dec 26, 22:45";
                if (rest == L"ahead") {
                    update.phase = Phase::Ahead;
                    update.message = L"Your copy is newer than the public Windows release (3.6.1).";
                } else if (rest == L"failed") {
                    update.phase = Phase::Failed;
                    update.message = L"Shadow could not verify this update. Your copy is unchanged.";
                } else if (rest == L"found" || rest == L"ready" || rest == L"down" || rest == L"badge") {
                    update.latest = L"3.8.5";
                    update.bytes = 159200000;
                    update.phase = Phase::Available;
                    update.message = L"Shadow 3.8.5 is available.";
                    update.notes = L"New reactions for the woodland pets.";
                    if (rest == L"ready") {
                        update.phase = Phase::Ready;
                        update.message = L"Verified and ready. Shadow will keep a backup.";
                    } else if (rest == L"down") {
                        update.phase = Phase::Downloading;
                        update.progress = 63;
                        update.message = L"Downloading and verifying…";
                    }
                }
            }
            else if (what == L"help") pages.help = true;
            else if (what == L"programs") {
                pages.programs = true;
                prefs.excluded = {{L"photoshop.exe", L"Adobe Photoshop 2027"}, {L"blender.exe", L"Blender"}, {L"obs64.exe", L"OBS Studio"}};
            } else if (what == L"paused") prefs.enabled = false;
            else if (what == L"switched")
                prefs.playInverted = true;
            else if (what == L"orchard")
                prefs.playScene = 1;
            else if (what == L"coast")
                prefs.playScene = 2;
            else if (what == L"alpine")
                prefs.playScene = 3;
            else if (what == L"pond")
                prefs.playScene = 4;
            else if (what == L"tool")
                pages.openTool(Pages::Tool(std::clamp(int(x), 0, 3)));
            else if (what == L"camera")
                pages.openPhoto();
            else if (what == L"trick")
                trick = int(x);
            else if (what == L"focus")
                startFocus = std::clamp(int(x), 1, 120);
            else if (what == L"starterlook")
                outfit = std::clamp(int(x), 0, int(std::size(studioOutfits)) - 1);
            else if (what == L"nosolo")
                prefs.independentPlay = false;
            else if (what == L"topic")
                pages.topic = std::clamp(int(x), 0, 3);
            else if (what == L"drawing") {
                prefs.drawing.mode = DrawingMode(std::clamp(int(x), 0, 3));
                pages.openDrawing();
            }
            else if (what == L"dot") pages.editing = true;
            else if (what == L"arrows") pages.arrowsTab(), prefs.dot.arrows.open = x > 0;
            else if (what == L"arrowlength") prefs.dot.arrows.length = x;
            else if (what == L"styles") pages.stylesTab();
            else if (what == L"tipstyle") {
                prefs.dot.decor.shape = TipShape(std::clamp(int(x), 0, 6));
                prefs.dot.apply(tipColors[std::clamp(int(y), 0, 7)]);
            } else if (what == L"trail") {
                prefs.dot.decor.motion = TipMotion(std::clamp(int(x), 0, 3));
                prefs.dot.decor.trail = TipTrail(std::clamp(int(y), 0, 3));
            } else if (what == L"clicks") prefs.dot.decor.click = TipClick(std::clamp(int(x), 0, 3));
            else if (what == L"edges") pages.edging = true, pages.zooming = x > 0;
            else if (what == L"noedges") prefs.edges.enabled = false;
            else if (what == L"reduce") pages.ui.reduced = true;
            else if (what == L"ending") prefs.edges.zoom.end = Landing(int(x));
            else if (what == L"spare") {
                pages.aiming = true;
                pages.gamesTab = 1;
                pages.sightPage = -1;
                if (rest == L"watch") prefs.sight.roam.enabled = false;
                if (rest == L"jump") pages.spareDemo = Wander::Jump;
                if (rest == L"firefly") pages.spareDemo = Wander::Chase;
                if (rest == L"ball") pages.spareDemo = Wander::Toss;
                if (rest == L"hide") pages.spareDemo = Wander::Dive;
            }
            else if (what == L"game") {
                pages.aiming = true;
                pages.sightPage = -1;
                prefs.sight.mode(GameMode(std::clamp(int(x), 0, 3)));
                if (rest == L"apps" || x == 1 || x == 2) {
                    pages.gamesTab = 2;
                    prefs.follow(L"file:c:\\games\\climb.exe", L"Cloud Climber");
                    prefs.follow(L"file:c:\\games\\garden.exe", L"Star Garden");
                    prefs.followed.begin()->second.cursor = GameMode::Dot;
                }
                if (rest == L"empty")
                    pages.gamesTab = 2;
                if (rest == L"list")
                    pages.gamesTab = 3;
            }
            else if (what == L"sight") pages.aiming = true, pages.sightPage = int(x);
            else if (what == L"shape") prefs.sight.shape = GameSight::Kind(int(x));
            else if (what == L"aim") prefs.sight.place(x, y);
            else if (what == L"right") prefs.sight.right = true;
            else if (what == L"marked") prefs.sight.games = {{L"game.exe", L"Mountain flight"}}, prefs.sight.enabled = true;
            else if (what == L"text") prefs.dot.text.kind = TextPointer::Kind(int(x)), pages.textTab();
            else if (what == L"pen") prefs.dot.text.height = x, prefs.dot.text.weight = y;
            else if (what == L"outer") prefs.dot.outer = dye;
            else if (what == L"outline") prefs.dot.outline = dye;
            else if (what == L"inner") prefs.dot.inner = dye;
            else if (what == L"dotsize") prefs.dot.diameter = x;
            else if (what == L"ratio") prefs.dot.innerPercent = x;
            else if (what == L"excused") excused = true;
            else if (what == L"import") imported = rest == L"fig" ? L"Fig.shadowpet" : rest == L"glb" ? L"Acorn.glb" : L"Acorn.shadowpet";
            else if (what == L"starter" || what == L"preview")
                continue;
            else if (what == L"library") pages.browse(rest.empty() ? -1 : int(x));
            else if (what == L"shelf") pages.libraryTab = std::clamp(int(x), 0, 5);
            else if (what == L"loved") prefs.favoritePets.insert(rest);
            else if (what == L"needed") prefs.restoreID = rest;
            else if (what == L"poses") {
                pose = true;
                sheet = int(Pages::Sheet::Personality);
                if (!rest.empty()) {
                    PoseBook book;
                    book.example(int(x));
                    looks.animations = checkedActions(book.takes);
                }
            }
            else if (what == L"customize") sheet = std::max(int(Pages::Sheet::Colours), sheet);
            else if (what == L"features") sheet = int(Pages::Sheet::Features);
            else if (what == L"create") fresh = true, sheet = int(Pages::Sheet::Looks);
            else if (what == L"looks") sheet = int(Pages::Sheet::Looks);
            else if (what == L"design") {
                const auto *look = PetDesign::find(rest);
                if (!look || look->base != prefs.cat)
                    return 2;
                looks.finish.selectLook(look);
            }
            else if (what == L"memes" || what == L"fullsets") sheet = int(Pages::Sheet::Memes);
            else if (what == L"piece") {
                const auto pair = cut(rest, L',');
                if (pair.size() != 2)
                    return 2;
                const auto *style = costume(pair[1]);
                const auto at = std::find_if(std::begin(pieceSlots), std::end(pieceSlots),
                                             [&](const auto &slot) { return pair[0] == wide(slot.key); });
                if (!style || style->family != prefs.family() || at == std::end(pieceSlots) ||
                    !looks.finish.equip(int(at - pieceSlots), style))
                    return 2;
            }
            else if (what == L"meme" || what == L"setkey") {
                const auto *style = costume(rest);
                if (!style || style->family != prefs.family())
                    return 2;
                looks.finish.wearMeme(style);
            }
            else if (what == L"own") looks.finish.ownMemeCoat = x != 0;
            else if (what == L"regular") looks.finish.regularReaction = x != 0;
            else if (what == L"details") sheet = int(Pages::Sheet::Details);
            else if (what == L"glint") looks.finish.glint = Finish::Glint(int(x));
            else if (what == L"tip") looks.finish.tip = Finish::TailInk(int(x));
            else if (what == L"tipdye") looks.finish.tipColor = dye;
            else if (what == L"glintdye") looks.finish.glintColor = dye;
            else if (what == L"favorite") looks.favorite = Greeting(int(x));
            else if (what == L"outfit") sheet = int(Pages::Sheet::Outfit);
            else if (what == L"pieces") sheet = int(Pages::Sheet::Outfit), rack = Pages::Rack::Pieces;
            else if (what == L"sets" || what == L"christmas") {
                sheet = int(Pages::Sheet::Outfit);
                rack = Pages::Rack::Sets;
                if (what == L"christmas")
                    looks.finish = looks.finish.in(Finish::christmas(ChristmasLook::santa));
            }
            else if (what == L"newset") {
                if (x < 0 || x >= std::size(freshSets)) return 2;
                looks.finish = looks.finish.in(freshSets[int(x)].outfit());
            }
            else if (what == L"hats") sheet = int(Pages::Sheet::Outfit), rack = Pages::Rack::Hats;
            else if (what == L"clothes") sheet = int(Pages::Sheet::Outfit), rack = Pages::Rack::Clothes;
            else if (what == L"glasses") sheet = int(Pages::Sheet::Outfit), rack = Pages::Rack::Glasses;
            else if (what == L"back") sheet = int(Pages::Sheet::Outfit), rack = Pages::Rack::Back;
            else if (what == L"personality") sheet = int(Pages::Sheet::Personality);
            else if (what == L"made") made = true, looks.nickname = rest;
            else if (what == L"others") others = int(x);
            else if (what == L"hat") looks.finish.hat = Hat(int(x));
            else if (what == L"worn") looks.finish.clothes = Clothes(int(x));
            else if (what == L"frame") looks.finish.glasses = Eyewear(int(x));
            else if (what == L"bag") looks.finish.back = Back(int(x));
            else if (what == L"set") looks.finish = looks.finish.in(Finish::christmas(ChristmasLook(int(x))));
            else if (what == L"glassdye") looks.finish.glassDye = dye;
            else if (what == L"backdye") looks.finish.backDye = dye;
            else if (what == L"ears") looks.finish.ears = Finish::Ears(int(x));
            else if (what == L"tail") looks.finish.tail = Finish::Tail(int(x));
            else if (what == L"head") looks.finish.face = Finish::Face(int(x));
            else if (what == L"marks") looks.finish.marks = Finish::Marks(int(x));
            else if (what == L"hatdye") looks.finish.hatDye = dye;
            else if (what == L"clothdye") looks.finish.clothDye = dye;
            else if (what == L"markdye") looks.finish.markDye = dye;
            else if (what == L"name") looks.nickname = rest;
            else if (what == L"coat") looks.finish.coat = dye;
            else if (what == L"eyes") looks.finish.eyes = dye;
            else if (what == L"other") looks.finish.otherEye = dye;
            else if (what == L"beans") looks.finish.beans = dye;
            else if (what == L"page") looks.page = dye;
            else if (what == L"fabric") looks.finish.fabric = dye;
            else if (what == L"wear") looks.finish.wear = Wear(int(x));
            else if (what == L"pattern") looks.finish.pattern = Pattern(int(x));
            else if (what == L"tag") looks.finish.charm = Charm(int(x));
            else if (what == L"mood") looks.motion = x < 1.5 ? mellow : x < 2.5 ? curious : playful;
            else if (what == L"write") {
                for (const wchar_t c : rest) {
                    e.kind = Event::Letter, e.key = c, e.at = {};
                    hand.push_back({e});
                }
            }
            else if (what == L"seconds") wait = x;
            else if (what == L"soak") soak = int(x), what_ = int(y);
            else if (what == L"then") hand.push_back({{}, x});
            else if (what == L"shot") hand.push_back({{}, 0, 0, true});
            else if (what == L"glide") {
                double s = .3;
                swscanf(rest.c_str(), L"%*lf,%*lf,%lf", &s);
                hand.push_back({e, 0, std::max(.02, s)});
            }
            else if (what == L"at" || what == L"down" || what == L"up" || what == L"click") {
                hand.push_back({e});
                e.button = SCPrimary;
                if (what == L"down" || what == L"click") e.kind = Event::Down, hand.push_back({e});
                if (what == L"up" || what == L"click") e.kind = Event::Up, hand.push_back({e});
            } else if (what == L"key" || what == L"ctrl") {
                e.kind = Event::Key, e.key = UINT(x), e.control = what == L"ctrl";
                hand.push_back({e});
            } else if (what == L"wheel") {
                e.kind = Event::Wheel, e.wheel = x, e.at = hand.empty() ? Spot{} : hand.back().event.at;
                hand.push_back({e});
            } else if (const auto x_ = what.find(L'x'); x_ != wstring::npos && iswdigit(what[0]))
                w = _wtof(what.c_str()), h = _wtof(what.c_str() + x_ + 1);
            else
                std::printf("what is %s?\n", narrow(words[i]).c_str());
        }
        const Size size{int(std::lround(w * k)), int(std::lround(h * k))};
        const auto canvas = studio->canvas(size);
        for (int i = 0; i < others; i++) {
            Profile one;
            one.base = CatFile::kind(prefs.family())[size_t(i + 3) % CatFile::kind(prefs.family()).size()]->name, one.made = uint64_t(i + 1), one.nickname = L"Another " + std::to_wstring(i + 1);
            prefs.keep(L"custom-" + std::to_wstring(i), one);
        }
        if (made) {
            looks.base = prefs.cat, looks.made = 100;
            prefs.keep(L"custom-this", looks);
            prefs.choose(L"custom-this");
        } else if (!fresh)
            prefs.keep(prefs.cat, looks);
        if (outfit >= 0) {
            const auto example = studioOutfits[outfit].look(prefs);
            prefs.keep(prefs.cat, example.dressed(prefs.profile()));
            prefs.lookbook.capture(prefs, example.title);
        }
        if (trick)
            house.life->play(prefs.cat, trick, 100);
        if (startFocus) {
            prefs.routines.minutes = startFocus;
            house.life->focus.start(100 - startFocus * 21, prefs.routines);
        }
        if (const auto *file = prefs.file(); !looks.finish.plain() && !fresh)
            prefs.pets[prefs.cat].face = studio->face(*dressed(file->open(), looks.finish), file->brow);
        if (!imported.empty()) {
            try {
                pages.imported(exchange::read(L"Art\\Creator\\" + imported, prefs.family()));
            } catch (const std::exception &e) {
                std::fprintf(stderr, "Import failed: %s\n", e.what());
                return 1;
            }
        } else if (sheet >= 0)
            pages.sketch(Pages::Sheet(sheet), looks, rack, fresh);
        if (pose) pages.animatePet();
        double t = 100, spent = 0, end = 100 + wait, next = 100.6;
        int pictures = 0, shots = 0;
        vector<uint8_t> px(size_t(size.wide) * size.high * 4);
        wstring name = wstring(argv[n]).substr(0, 150), told;
        for (auto &c : name)
            if (wcschr(L":=,.*", c))
                c = L'-';
        const auto save = [&](const wstring &as) {
            const bool ok = pages.isFine() && studio->read(*canvas, size, px.data(), size_t(size.wide) * 4);
            for (size_t i = 3; i < px.size(); i += 4)
                px[i] = 255;
            return ok && encode(wstring(argv[1]) + L"\\" + as + L".png", px.data(), size.wide, size.high);
        };
        Spot from, was; // of a hand that glides
        if (house.preview)
            pages.ui.anywhere = was = {w * .69, h * .66};
        double leftAt = 0;
        // Everything the hand does comes once he has arrived.
        if (!hand.empty())
            end = 1e9;
        for (; t < end; t += 1 / 60., pictures++) {
            if (t >= next && !hand.empty()) {
                const Move m = hand.front();
                if (m.glide > 0) {
                    if (leftAt <= 0)
                        leftAt = t - 1 / 60., from = was;
                    const double u = std::min(1., (t - leftAt) / m.glide);
                    Event e = m.event;
                    e.at = {mix(from.x, m.event.at.x, u), mix(from.y, m.event.at.y, u)};
                    pages.ui.feed(e);
                    pages.ui.anywhere = was = e.at;
                    if (u >= 1)
                        leftAt = 0, hand.erase(hand.begin());
                } else {
                    hand.erase(hand.begin());
                    if (m.wait > 0)
                        next = t + m.wait;
                    else if (m.shot)
                        bad += !save(name.substr(0, 60) + L"." + std::to_wstring(++shots));
                    else {
                        pages.ui.feed(m.event);
                        if (m.event.kind == Event::Move)
                            pages.ui.anywhere = was = m.event.at;
                    }
                }
                if (hand.empty())
                    end = t + wait;
            }
            const double s = now();
            pages.draw(*canvas, k, t, where, words[3] == L"dark");
            spent += now() - s;
            if (told != pages.telling())
                if (told = pages.telling(); !told.empty())
                    std::printf("    %5.2f s: %s\n", t - 100, narrow(told).c_str());
        }
        const bool kept = save(name);
        bad += !kept;
        std::printf("%-60s %4d pictures, %.1f ms each%s\n", narrow(name).c_str(), pictures, 1000 * spent / pictures, kept ? "" : ", NOT SAVED");
        int64_t least[4], fewest[4];
        std::fill(least, least + 4, INT64_MAX), std::fill(fewest, fewest + 4, INT64_MAX);
        for (int i = 0; i < soak; i++) {
            if (what_ & 1)
                pages.turn(Page((int(pages.page) + 1) % 4));
            if (what_ & 2 && i % 4 == 0)
                prefs.choose(CatFile::all()[size_t(i / 4) % CatFile::all().size()].name);
            if (what_ & 4) {
                Profile now_;
                now_.finish = Finish::christmas(ChristmasLook(size_t(i / 8) % std::size(racks::christmas)));
                pages.leave();
                pages.sketch(Pages::Sheet(i % 8 == 0 ? 0 : i % 8 == 1 ? 1 : i % 8 == 7 ? 3 : 2), now_, Pages::Rack(std::max(0, i % 8 - 2) % 6), i % 16 > 7);
            }
            for (int f = 0; f < 6; f++) {
                pages.draw(*canvas, k, t += 1 / 60., where, i / 8 % 2);
                studio->immediate()->Flush();
            }
            // Showing them would wait for the graphics chip. Without that they pile up in front of it.
            Ref<ID3D11Query> done;
            D3D11_QUERY_DESC what{D3D11_QUERY_EVENT, 0};
            if (SUCCEEDED(studio->device()->CreateQuery(&what, done.put()))) {
                studio->immediate()->End(done.get());
                BOOL yes = FALSE;
                for (const double from = now(); studio->immediate()->GetData(done.get(), &yes, sizeof yes, 0) == S_FALSE && now() - from < 2;)
                    Sleep(0);
            }
            if (i % std::max(1, soak / 16) == 0) {
                PROCESS_MEMORY_COUNTERS_EX m{};
                K32GetProcessMemoryInfo(GetCurrentProcess(), reinterpret_cast<PROCESS_MEMORY_COUNTERS *>(&m), sizeof m);
                std::printf("%s%.0f/%.0f", i ? " " : "    asked for and in use, in MB: ", m.PrivateUsage / 1048576., m.WorkingSetSize / 1048576.);
                std::fflush(stdout);
            }
            const size_t q = size_t(i) * 4 / size_t(soak);
            least[q] = std::min(least[q], held.load()), fewest[q] = std::min(fewest[q], pieces.load());
        }
        if (soak)
            std::printf("\n    held at the least, quarter after quarter: %.2f %.2f %.2f %.2f MB in %lld %lld %lld %lld pieces\n", least[0] / 1e6, least[1] / 1e6, least[2] / 1e6,
                        least[3] / 1e6, (long long)fewest[0], (long long)fewest[1], (long long)fewest[2], (long long)fewest[3]);
        const Motion m = prefs.motion();
        std::printf("    page %d, %s, %s, size %g speed %g sense %g sit %g sleep %g, pointer %d, sounds "
                    "%d games %d tricks %d typing %d music %d battery %d gestures %d\n",
                    int(pages.page), narrow(prefs.label(prefs.cat)).c_str(),
                    prefs.enabled ? "on" : "paused", prefs.size, m.speed, m.sensitivity, m.sit, m.sleep,
                    prefs.mode(), prefs.sound, !prefs.sight.enabled, prefs.tricks, prefs.typing,
                    prefs.music, prefs.power, prefs.gestures);
        if (pages.edging || prefs.edges != EdgeHabits{})
            std::printf("    edges %d, game %d, bottom %d, greeting %d, delay %g, zoom %d, length %d, ending %d, spare %d\n",
                prefs.edges.enabled, int(prefs.edges.game), prefs.edges.bottom, int(prefs.edges.greeting), prefs.edges.delay,
                int(prefs.edges.zoom.frequency), int(prefs.edges.zoom.length), int(prefs.edges.zoom.end), prefs.edges.zoom.spare);
        if (pages.aiming || prefs.sight.enabled)
            std::printf("    crosshair %d enabled %d at %.5f %.5f size %g opacity %g right %d\n", int(prefs.sight.shape), prefs.sight.enabled, prefs.sight.x, prefs.sight.y, prefs.sight.size, prefs.sight.opacity, prefs.sight.right);
        const Profile &own = prefs.profile();
        if (const auto *style = costume(own.finish.meme))
            std::printf("    costume %s, own colors %d, regular greeting %d\n", narrow(style->key).c_str(),
                        int(own.finish.ownMemeCoat), int(own.finish.regularReaction));
        if (own.isMade() || own.favorite != Greeting::Surprise)
            std::printf("    design %s, highlight %d, tail paint %d, greeting %d\n",
                        narrow(own.finish.lookKey).c_str(), int(own.finish.glint), int(own.finish.tip), int(own.favorite));
        for (const auto &id : prefs.made())
            std::printf("    made here: %s, from %s%s\n", narrow(prefs.called(id)).c_str(), narrow(prefs.base(id)).c_str(), id == prefs.cat ? ", and it is this one" : "");
        const auto say = [](const Finish::Dye &d) {
            char t[10] = "own";
            if (d)
                std::snprintf(t, sizeof t, "%06x", *d);
            return std::string(t);
        };
        if (!(prefs.dot == DotStyle{}))
            std::printf("    the dot is %s, %s and %s, %g px and %g%%\n", say(prefs.dot.outer).c_str(), say(prefs.dot.outline).c_str(), say(prefs.dot.inner).c_str(), prefs.dot.diameter, prefs.dot.innerPercent);
        std::printf("    %s, coat %s eyes %s %s beans %s page %s, wears %d %d %d %06x, %s, face of %zu bytes\n", pages.isCustomizing() ? "being customized" : "kept", say(own.finish.coat).c_str(),
                    say(own.finish.eyes).c_str(), say(own.finish.otherEye).c_str(), say(own.finish.beans).c_str(), say(own.page).c_str(), int(own.finish.wear), int(own.finish.pattern),
                    int(own.finish.charm), own.finish.fabric, own.motion ? "moves in his own way" : "moves like all", own.face.size());
        if (const Finish &f = own.finish; !(f.in({}) == f) || f.ears || f.tail || f.face || f.marks)
            std::printf("    hat %s %s, clothes %s %s, glasses %s %s, back %s %s, ears %d, tail %d, head %d, marks %d %s\n", narrow(racks::hats[size_t(f.hat)].name).c_str(),
                        say(f.hatDye).c_str(), narrow(racks::clothes[size_t(f.clothes)].name).c_str(), say(f.clothDye).c_str(), narrow(racks::glasses[size_t(f.glasses)].name).c_str(),
                        say(f.glassDye).c_str(), narrow(racks::backs[size_t(f.back)].name).c_str(), say(f.backDye).c_str(), f.ears, f.tail, f.face, f.marks, say(f.markDye).c_str());
        std::fflush(stdout);
    }
    return bad;
}
