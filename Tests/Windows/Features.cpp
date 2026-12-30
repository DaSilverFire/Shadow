// Repeatable checks of the desktop and page behaviors. No input injected and no desktop capture.
#include "Desktop.hpp"
#include "Show.hpp"
#include "Encode.hpp"
#include "RenderComparison.hpp"
#include "Updates.hpp"
#include <map>
#include <set>
#include <stdexcept>

using namespace win;
static int checked = 0;
static void check(bool ok, const char *what) {
    if (!ok)
        throw std::runtime_error(what);
    checked++;
}

#include "TapChecks.hpp"
#include "RiversideChecks.hpp"
#include "SpinChecks.hpp"

static void watchingDisplay() {
    auto screen = [](double x, double y, double w, double h, double scale = 1.) {
        return Display{{x, y, w, h}, {x, y, w, h - 40}, scale};
    };
    const auto center = screen(0, 0, 3840, 2160), tall = screen(3840, 0, 682, 2560), left = screen(-2560, 0, 2560, 1440);
    const vector<Display> desk{center, tall, left};
    const auto seat = [&](SCPoint start) { return Retreat::plan(start, 100, 0, desk).seat; };
    check(seat({80, 700}) == 2, "watch from the near left screen despite the taller right edge");
    check(seat({3760, 700}) == 1, "watch from the near right screen");
    check(seat({1800, 700}) == 2 && seat({2040, 700}) == 1, "take the shorter route on either side of center");
    check(seat({20, 2110}) == 2, "short diagonal wins even below the left screen");
    check(seat({1880, 2110}) == 1, "vertical offset counts in the distance to the nearest screen");
    check(Retreat::plan({80, 700}, 100, 1, {left, center, tall}).seat == 0, "negative origin with reordered displays");
    check(Retreat::plan({-2400, 800}, 100, 2, desk).seat == 0, "game on the left");
    check(Retreat::plan({4030, 1100}, 100, 1, desk).seat == 0, "game on the right");
    const auto top = screen(400, -900, 1600, 900, 1.5);
    const auto bottom = screen(-400, 2160, 3900, 1200, 2);
    const auto up = Retreat::plan({1000, 30}, 100, 0, {center, bottom, top});
    check(up.seat == 2 && up.at.y == -94 && up.look.x == 1920 && up.look.y == 1080, "near upper screen respects taskbar and scale");
    check(Retreat::plan({1000, 2050}, 100, 0, {center, bottom, top}).seat == 1, "near lower screen");
    check(Retreat::plan({3800, 50}, 100, 0, {center, left, screen(3860, 0, 1000, 800)}).seat == 2,
          "a narrow gap does not force the far screen");
    check(Retreat::plan({10, 730}, 100, 0, {center, center, tall}).seat == 2, "ignore mirrors of the game");
    const auto leave = Retreat::plan({10, 730}, 100, 0, {center});
    check(leave.seat < 0 && leave.at.x < 0 && leave.at.y == 730, "leave by the near side on a single monitor");
    check(Retreat::plan({3700, 500}, 100, 0, {center, center}).at.x > 3840, "mirrored monitors leave together");
    check(Retreat::plan({20, 500}, 100, 0, {center, {}, tall}).seat == 2, "skip an empty monitor");
    check(Retreat::plan({4030, 700}, 100, 2, desk).seat == 0, "game moved to the other end of the desk");
    const auto equal = screen(3840, 0, 2560, 1440);
    const auto tie = Retreat::plan({1920, 700}, 100, 0, {center, left, equal});
    const auto reordered = Retreat::plan({1920, 700}, 100, 0, {center, equal, left});
    check(tie.at.x == reordered.at.x && tie.at.y == reordered.at.y, "enumeration order cannot change an equal-distance choice");
    check(seat({1920, 700}) == 1, "prefer the longer common edge only at equal distance");
}

static void textCursors() {
    TextMouse m;
    POINT p{400, 300};
    using Phase = TextMouse::Phase;
    check(m.sample(p, true, 7, 0) == Phase::Hover, "initial hover");
    check(m.sample(p, true, 8, 0) == Phase::Hidden, "type to hide");
    check(m.sample(p, true, 8, 0) == Phase::Hidden, "stay hidden");
    check(m.sample(p, true, 8, 0, 0, true) == Phase::Hover, "wheel to show");
    check(m.sample(p, true, 9, SCPrimary) == Phase::Selecting, "selection takes priority");
    check(m.sample({-20, 340}, false, 9, SCPrimary) == Phase::Selecting, "drag through field edge");
    check(m.sample(p, false, 9, 0) == Phase::Plain, "release outside");
    check(m.sample(p, true, {}, 0) == Phase::Hover, "typing disabled");
    check(m.sample(p, true, 25, 0) == Phase::Hover, "typing enabled again");
    check(m.sample(p, true, 26, 0, SCPrimary) == Phase::Hover, "quick click wakes");
    check(m.sample(p, true, 27, 0) == Phase::Hidden, "hide again");
    check(m.sample({401, 300}, true, 27, 0) == Phase::Hover, "one pixel wakes");
    for (int base : {32, 40, 48, 64, 96}) {
        DotStyle dot;
        dot.inner = 0x11bb66;
        const auto area = [](const auto &b) {
            int count = 0;
            for (size_t i = 3; i < b.size(); i += 4)
                count += b[i];
            return count;
        };
        for (int kind = 0; kind < 5; kind++) {
            dot.text.kind = TextPointer::Kind(kind);
            const int side = Pointer::textSide(base, dot);
            auto hover = Pointer::picture(side, dot, false, Phase::Hover);
            auto drag = Pointer::picture(side, dot, false, Phase::Selecting);
            const size_t hot = size_t(side / 2 * (side + 1)) * 4;
            check(area(hover) > 0 && area(drag) > 0, "visible pointer");
            if (!kind) {
                check(hover[hot + 1] == 0xbb && drag[hot + 1] == 0xbb, "text uses dot color at hotspot");
                check(area(drag) < area(hover) && area(hover) < area(Pointer::picture(side, dot)), "precise selection");
            } else if (kind >= 3)
                check(hover[hot + 3] == 0, "split and ring have open centers");
            else
                check(hover[hot + 3] > 230, "beam over hotspot");
            check(!area(Pointer::picture(side, dot, false, Phase::Hidden)), "no ink while typing");
        }
    }
}
// Include the maximum height, heavy ink, outline and curved tips in the actual cursor bitmap.
static void tallTextCursors() {
    for (const int plainSide : {32, 40, 48, 64, 96, 128, 192, 256}) {
        for (const auto kind : {TextPointer::Beam, TextPointer::Slim, TextPointer::Split}) {
            DotStyle style;
            style.text.kind = kind;
            style.text.height = 32;
            style.text.weight = 3;
            const int side = Pointer::textSide(plainSide, style);
            const auto image = Pointer::picture(side, style, false, TextMouse::Phase::Hover);
            int first = side, last = -1;
            for (int y = 0; y < side; y++)
                for (int x = 0; x < side; x++)
                    if (image[size_t(y * side + x) * 4 + 3]) {
                        first = std::min(first, y);
                        last = std::max(last, y);
                    }
            check(first > 0 && last < side - 1, "the tallest text cursor clears the bitmap edges");
            check(last - first + 1 >= std::min(plainSide, 204), "height and outline preserved at the selected scale");
            check(first + last == 2 * (side / 2), "tips symmetric about the hotspot");
        }
    }
}
static void designs() {
    Prefs prefs;
    constexpr size_t expected[] = {18, 21, 11, 11, 6, 6, 7, 7, 6, 4, 6, 7, 4, 4};
    static_assert(std::size(expected) == std::size(families));
    // The new bodies share motion guides but keep their own species names.
    const std::map<wstring, wstring> names{
        {L"Lotus", L"axolotl"}, {L"Kiwi", L"gecko"}, {L"Shelly", L"turtle"},
        {L"Oat", L"capybara"}, {L"Clove", L"capybara"}, {L"Nimbus", L"chinchilla"},
        {L"Lilac", L"chinchilla"}, {L"Burr", L"hedgehog"}, {L"Posy", L"hedgehog"}};
    for (const auto &[name, noun] : names) {
        Prefs sample;
        sample.choose(name);
        check(sample.cat == name && sample.newName() == L"My " + noun, "new body name");
    }
    for (auto family : families) {
        const auto kind = prefs.everyone(family);
        check(kind.size() == expected[family], "correct number of pets in each family");
        for (const auto &id : kind) {
            const auto pet = prefs.file(id)->open();
            check(pet && pet->family == family && sc_model_species(pet->model) == family && pet->dog == canine(family), "model, picker and head rig agree");
        }
        prefs.chooseKind(family);
        check(prefs.cat == speciesInfo(family).favorite, "first choice for each family");
        prefs.choose(kind[0]);
        const auto special = names.find(kind[0]);
        const wstring noun = special == names.end() ? speciesInfo(family).noun : special->second;
        check(prefs.newName() == L"My " + noun, "default name");
        const wstring id = Prefs::newId();
        Profile created;
        created.base = kind[0];
        created.nickname = prefs.newName();
        created.finish.tip = Finish::Rings;
        created.finish.glint = Finish::Heart;
        created.finish.tipColor = 0xda6542;
        created.finish.glintColor = 0xfeeef8;
        created.favorite = Greeting::Play;
        prefs.keep(id, created);
        prefs.choose(id);
        check(prefs.family() == family && prefs.everyone(family).back() == id, "custom design belongs to its species");
        check(prefs.label(id).find(L"Custom " + noun) != wstring::npos, "correct species label");
        check(prefs.newName() == created.nickname + L" 2", "unique default name");
        check(!created.finish.plain(), "features require a custom thumbnail");
        prefs.chooseKind(family == SCSpeciesCat ? SCSpeciesDog : SCSpeciesCat);
        prefs.chooseKind(family);
        check(prefs.cat == id && prefs.profile() == created, "return to last custom pet");
        prefs.remove(id);
        check(prefs.cat == kind[0] && prefs.everyone(family) == kind, "return to original when removed");
    }
    check(prefs.pets.empty(), "no orphaned pets");
    SCPortrait pose{};
    pose.span = 100;
    pose.poolCount = 8;
    pose.pools[3][0] = -1;
    pose.pools[5][0] = 1;
    pose.pools[7][2] = 1;
    auto part = Petting::target({-100, 0}, {}, pose);
    check(part && !part->tail && part->side == 1, "left front paw");
    part = Petting::target({100, 0}, {}, pose);
    check(part && !part->tail && part->side == -1, "right front paw");
    part = Petting::target({0, -100}, {}, pose);
    check(part && part->tail, "tail follows its joint");
    check(!Petting::target({}, {}, pose) && !Petting::target({50, 150}, {}, pose), "face and empty space are not paws");
    std::set<int> next;
    for (int i = 0; i < int(std::size(surprises)); i++)
        next.insert(reaction(Greeting::Surprise, i));
    check(next.size() == 8 && reaction(Greeting::Surprise, 8) == SCFlourishWave, "all eight surprise reactions rotate");
    check(int(Greeting::Run) == 5 && reaction(Greeting::Run, 0) == 0, "preserve the old run setting");
    for (const auto item : welcome)
        check(reaction(item, 1) && sc_flourish_seconds(reaction(item, 1)) > 0, "every greeting is a playable pose");
}

static void creatorDesigns() {
    Prefs p;
    const auto cats = p.everyone(SCSpeciesCat), dogs = p.everyone(SCSpeciesDog);
    std::set<wstring> keys;
    int kittens = 0, puppies = 0;
    for (const auto &d : PetDesign::all()) {
        check(!d.title.empty() && keys.insert(d.key).second && PetDesign::find(d.key) == &d, "unique design key");
        const auto *file = CatFile::named(d.base);
        if (!file || file->name != d.base)
            continue; // a reduced fixture may ship just one rig
        file->family == SCSpeciesDog ? ++puppies : ++kittens;
        const auto cat = file->open();
        check(cat && cat->dog == bool(d.info.dog), "design matches the rig and species");
        Profile q;
        q.base = d.base;
        q.made = 42;
        q.nickname = L"Juno";
        auto &f = q.finish;
        f.selectLook(&d);
        check(f.design(d.base) == &d && !f.design(L"an unrelated model") && !f.plain(), "the design only applies to its own model");
        check(f.otherEye == (d.info.otherIris == d.info.iris ? Finish::Dye{} : Finish::Dye(d.info.otherIris)), "design's default second eye");
        check(q.pageDye() == d.info.accent, "default page tint follows the design");
        q.page = 0x123456;
        check(q.pageDye() == q.page, "chosen page tint wins");
        const auto id = Prefs::newId();
        p.keep(id, q);
        p.choose(id);
        check(p.label(id) == L"Juno · " + d.title && p.family() == file->family, "custom label and species");
        p.remove(id);
        check(p.everyone(SCSpeciesCat) == cats && p.everyone(SCSpeciesDog) == dogs, "styles do not expand the original pet lists");
        f.selectLook(nullptr);
        check(f.plain(), "choosing an original clears only the design and its default second eye");
        f.coat = 0x123456;
        f.otherEye = 0x063772;
        f.hat = Hat::crown;
        f.beans = 0xbc409a;
        f.glint = Finish::Star;
        f.tip = Finish::Rings;
        const auto before = f;
        f.selectLook(&d);
        f.selectLook(nullptr);
        check(f == before && q.nickname == L"Juno", "manual dyes and accessories survive switching designs");
        const SCMesh m = sc_model_mesh(cat->model);
        vector<SCVertex> styled(size_t(m.vertexCount));
        check(!sc_model_look(cat->model, d.index, -1, styled.data(), m.vertexCount - 1) &&
              sc_model_look(cat->model, d.index, -1, styled.data(), m.vertexCount), "design requires the complete rig");
        bool stable = true;
        for (int i = 0; i < m.vertexCount; i++) {
            const auto &v = styled[size_t(i)], &original = m.vertices[i];
            stable &= std::memcmp(v.bones, original.bones, sizeof v.bones) == 0 &&
                      std::memcmp(v.weights, original.weights, sizeof v.weights) == 0;
            for (float value : v.position)
                stable &= std::isfinite(value);
        }
        check(stable, "the styled rest mesh keeps the original joints and weights");
    }
    check(kittens + puppies > 0 && !PetDesign::find(L"unavailable"), "known and missing creator keys");
    if (CatFile::all().size() == 118)
        check(kittens == 16 && puppies == 16 && keys.size() == 32, "sixteen looks for each creator");
    for (int i = 0; i < 6; ++i) {
        const auto f = freshSets[i].outfit();
        check(int(f.hat) == 30 + i && int(f.clothes) == 18 + i && int(f.glasses) == 18 + i && int(f.back) == 18 + i,
              "new outfit maps to four individual pieces");
        check(!f.hatDye && !f.clothDye && !f.glassDye && !f.backDye, "set uses the original dyes");
        Finish original;
        original.selectLook(PetDesign::find(L"shiba"));
        original.ears = Finish::Tilted;
        original.tail = Finish::Plume;
        original.face = Finish::Narrow;
        original.marks = Finish::Blaze;
        original.markDye = 0xcb8653;
        original.coat = 0xc1bd9a;
        original.wear = Wear::scarf;
        check(original.in(f).in(original) == original, "outfit changes preserve the complete body and face");
        const auto classic = Finish::christmas(ChristmasLook(i));
        check(original.in(f).in(classic) == original.in(classic), "old holiday outfit can replace a new set");
    }
    std::printf("%d cat and %d dog designs checked\n", kittens, puppies);
}
static void noseTaps() {
    using Press = Petting::NosePress;
    Press touch{{250, 175}, 20};
    check(touch.decide({251, 175}, 20.22, 100, false) == Press::Wait, "short press pending");
    check(touch.decide({251, 175}, 20.22, 100, true) == Press::Sneeze, "nose tap");
    check(touch.decide({250, 175}, 20.28, 100, false) == Press::Stroke, "holding is petting");
    check(touch.decide({242, 175}, 20.18, 100, true) == Press::Stroke, "drag across the nose");
    check(touch.decide({242, 175}, 20.18, 200, true) == Press::Sneeze, "tap tolerance scales with the pet");
    for (const auto &file : CatFile::all()) {
        const auto pet = file.open();
        check(pet && pet->nose[3] == 1, "the pet has a nose anchor");
        for (double a : {-.48, 0., .48}) {
            SCPortrait p{};
            sc_model_portrait(pet->model, SCIdle, .5, a, 220, &p);
            const auto nose = projectFace(p, {312, 485}, pet->nose);
            check(nose && Petting::nose(*pet, {nose->x, nose->y}, {312, 485}, p), "moving nose follows the head");
            check(!Petting::nose(*pet, {nose->x + p.span * .18, nose->y}, {312, 485}, p), "a cheek is not the nose");
            p.yaw += pi;
            check(!projectFace(p, {312, 485}, pet->nose), "no sneeze through the back of the head");
        }
    }
}
static void cues() {
    Hearing h;
    for (auto [kind, time, noise] : std::initializer_list<std::tuple<int, double, Noise>>{
            {SCFlourishHook, .38, Noise::Paw}, {SCFlourishWave, .40, Noise::Boop}, {SCFlourishHop, .20, Noise::Leap},
            {SCFlourishHop, .50, Noise::Paw}, {SCFlourishPlay, .58, Noise::Paws}, {SCBrakeFinish, .27, Noise::Paws},
            {SCFlourishSneeze, .444, Noise::Leap}, {SCFlourishCatch, .432, Noise::Paws},
            {SCFlourishCatch, .558, Noise::Land}, {SCFlourishKiss, .51, Noise::Boop},
            {SCFlourishGnarp, .39, Noise::HighPing}, {SCFlourishGnarp, .59, Noise::LowPing},
            {SCFlourishGeeble, .26, Noise::LowPing}, {SCFlourishGeeble, .46, Noise::HighPing},
            {SCFlourishGeeble, .724, Noise::Land}, {SCFlourishKeys, .188, Noise::Fifth},
            {SCFlourishKeys, .270, Noise::Tonic}, {SCFlourishKeys, .352, Noise::Sixth},
            {SCFlourishKeys, .434, Noise::Third}, {SCFlourishKeys, .516, Noise::Sixth},
            {SCFlourishKeys, .598, Noise::Tonic}, {SCFlourishKeys, .680, Noise::Fifth},
            {SCFlourishKeys, .762, Noise::Third}, {SCFlourishKeys, .846, Noise::Chord},
            {SCFlourishBanana, .687, Noise::Sniff}, {SCFlourishToast, .409, Noise::Pop},
            {SCFlourishToast, .669, Noise::Land}, {SCFlourishWow, .48, Noise::Boop},
            {SCFlourishFetch, .62, Noise::Paws}, {SCFlourishSnoop, .522, Noise::Sniff},
            {SCFlourishSnoop, .632, Noise::Sniff},
            {SCFlourishBamboo, .253, Noise::Nibble}, {SCFlourishBamboo, .442, Noise::Crunch}, {SCFlourishBamboo, .651, Noise::Nibble},
            {SCFlourishBee, .121, Noise::Buzz}, {SCFlourishBee, .373, Noise::Squeak}, {SCFlourishBee, .735, Noise::Paws},
            {SCFlourishSushi, .293, Noise::Flip}, {SCFlourishSushi, .630, Noise::Dough},
            {SCFlourishLantern, .230, Noise::Third}, {SCFlourishLantern, .421, Noise::Fifth}, {SCFlourishLantern, .719, Noise::Twinkle},
            {SCFlourishBin, .211, Noise::Tin}, {SCFlourishBin, .330, Noise::Tin}, {SCFlourishBin, .532, Noise::Pop},
            {SCFlourishCookie, .232, Noise::Rustle}, {SCFlourishCookie, .519, Noise::Paws}, {SCFlourishCookie, .668, Noise::Crunch},
            {SCFlourishSplash, .225, Noise::Bubble}, {SCFlourishSplash, .423, Noise::Bubble}, {SCFlourishSplash, .622, Noise::Bubble}, {SCFlourishSplash, .760, Noise::Bubble},
            {SCFlourishSleuth, .192, Noise::Rustle}, {SCFlourishSleuth, .401, Noise::Rustle}, {SCFlourishSleuth, .644, Noise::Twinkle},
            {SCFlourishCheer, .28, Noise::Clap}, {SCFlourishCheer, .40, Noise::Clap}, {SCFlourishCheer, .52, Noise::Clap},
            {SCFlourishCheer, .64, Noise::Clap}, {SCFlourishCheer, .76, Noise::Clap},
            {SCFlourishSolo, .273, Noise::Third}, {SCFlourishSolo, .446, Noise::Fifth}, {SCFlourishSolo, .712, Noise::Tonic},
            {SCFlourishDiver, .435, Noise::HighPing}, {SCFlourishDiver, .685, Noise::LowPing},
            {SCFlourishSpa, .26, Noise::Bubble}, {SCFlourishSpa, .45, Noise::Bubble}, {SCFlourishSpa, .785, Noise::Twinkle},
            {SCFlourishDisco, .33, Noise::DrumL}, {SCFlourishDisco, .52, Noise::DrumR}, {SCFlourishDisco, .71, Noise::Flam},
            {SCFlourishTwist, .27, Noise::Rustle}, {SCFlourishTwist, .70, Noise::Leap},
            {SCSlideFinish, .30, Noise::Roll}, {SCBounceFinish, .55, Noise::Land}}) {
        check(h.accent(kind, time - .001) == Noise::None, "no sound before contact");
        check(h.accent(kind, time) == noise, "sound at contact");
        check(h.accent(kind, time) == Noise::None, "duplicate frame is silent");
        check(h.accent(kind, time + .001) == Noise::None, "no repeated sound");
    }
    check(h.accent(SCFlourishNone, .99) == Noise::None, "quiet run");
}

static void costumesAndActions() {
    std::set<int> kinds;
    std::set<wstring> keys;
    for (const auto &style : costumes) {
        check(kinds.insert(style.kind).second && keys.insert(style.key).second, "unique costume ID and key");
        check(costume(style.key) == &style && costume(style.kind, style.family) == &style &&
              sc_meme_species(style.kind) == int(style.family), "stable species-specific key");
        check(std::find(std::begin(surprises), std::end(surprises), style.kind) == std::end(surprises),
              "costumes do not become random greetings");
        Finish plain;
        plain.hat = Hat::crown;
        plain.coat = 0x19123d;
        plain.eyes = 0x3194ca;
        plain.otherEye = 0xfb9154;
        plain.glint = Finish::Heart;
        plain.tip = Finish::Rings;
        Finish f = plain;
        f.wearMeme(&style);
        auto painted = f.appearance(style.family);
        check(painted.coat == (style.coat ? Finish::Dye(style.coat) : std::nullopt) && painted.hat == Hat::none && f.hat == Hat::crown &&
              painted.tip == plain.tip, "costume applies without changing the underlying outfit");
        for (auto family : families)
            if (family != style.family)
                check(!costume(style.kind, family) && f.appearance(family) == plain, "wrong species has no costume or dye");
        if (style.high())
            check(painted.eyes == painted.otherEye && painted.glint == Finish::Star, "alien eyes");
        f.ownMemeCoat = true;
        f.regularReaction = true;
        painted = f.appearance(style.family);
        check(painted.coat == plain.coat && painted.eyes == plain.eyes && painted.otherEye == plain.otherEye &&
              painted.glint == plain.glint, "both eye colours and coat restored with My colors");
        f.wearMeme(nullptr);
        check(f == plain, "taking off restores the entire underlying finish");

        SCInput in{};
        in.now = 5;
        const CostumeRequest ask{L"pet", style.kind, 8};
        auto pending = ask;
        check(!pending.ready(L"pet", style.kind, in, false, 1) && !pending.ready(L"pet", style.kind, in, true, .16),
              "do not play while the tray menu is open or pointer is moving");
        in.held = SCPrimary;
        check(!pending.ready(L"pet", style.kind, in, true, .4), "no gesture during a drag");
        in.held = 0;
        check(pending.ready(L"pet", style.kind, in, true, .4) == style.kind, "the selected pose may start");
        for (int cause = 0; cause < 5; ++cause) {
            pending = ask;
            in.now = cause == 0 ? 8 : 5;
            in.pressed = cause == 1 ? SCPrimary : 0;
            in.scroll = cause == 2 ? -.5 : 0;
            check(!pending.ready(cause == 3 ? L"another" : L"pet", cause == 4 ? 0 : style.kind, in, true, 1)
                  && !pending.kind, "expiry, click, wheel, pet and costume change cancel a tray action");
        }
    }
    check(keys.size() == 54 && !costume(L"future") && !costume(0), "fifty-four costumes and a safe fallback");
    std::puts("54 costumes, colours, species and tray cancellation checked");
}

static void cursorOnly() {
    using Route = Desktop::Route;
    const int count = checked;
    for (int mode = 0; mode < 3; ++mode) {
        Prefs p;
        p.mode(mode);
        p.sight.enabled = true;
        p.sight.roam.fullscreen = true;
        p.sight.games[L"game.exe"] = L"Game";
        p.excluded[L"private.exe"] = L"Private";
        const auto app = Program::fileId(L"C:\\Test\\trial.exe");
        p.follow(app, L"Test");
        p.followed.at(app).cursor = GameMode::Dot;
        const auto dot = p.dot;
        p.cursorChoice(3);
        for (int n = 0; n < 6; ++n) {
            p.pointerTheme.index = n;
            const auto policy = [&](const wchar_t *exe, bool game = false, bool custom = false,
                                    bool full = false, bool video = false, bool snip = false) {
                const auto r = Route::choose(p, false, exe, game, custom, app, full, video, false, snip);
                check(!r.pointerMode(p) && !r.drawing && !r.follows() && r.reason != Desktop::Crosshair,
                      "cursor-only route cannot start another pet mode");
                return r.reason;
            };
            check(p.desktopPointer().theme == n && p.mode() == mode && p.cursorChoice() == 3 &&
                      policy(L"trial.exe") == Desktop::Active, "plain theme over a previously followed app");
            check(policy(L"game.exe") == Desktop::Game && policy(L"trial.exe", true) == Desktop::Game,
                  "manual and detected games yield");
            check(policy(L"trial.exe", false, true) == Desktop::OwnCursor &&
                      policy(L"mspaint.exe") == Desktop::OwnCursor, "custom and art tools yield");
            check(policy(L"trial.exe", false, false, true) == Desktop::FullScreen &&
                      policy(L"trial.exe", false, false, false, true) == Desktop::Video,
                  "full-screen and video protections");
            check(policy(L"private.exe") == Desktop::Excluded &&
                      policy(L"game.exe", true, true, true, true, true) == Desktop::Snipping &&
                      Route::choose(p, true, {}, false, false).reason == Desktop::Screen,
                  "protected modes outrank cursor-only themes");
        }
        p.cursorChoice(mode);
        check(!p.pointerTheme.enabled && p.desktopPointer() == dot && p.mode() == mode,
              "cursor-only leaves the previous dot intact");
    }
    std::printf("PASS %d cursor-only routing and restoration checks\n", checked - count);
}
static void gameOptions() {
    Prefs p;
    using Route = Desktop::Route;
    auto pick = [&](bool game, bool custom = false) { return Route::choose(p, false, L"trial.exe", game, custom); };
    check(pick(true).reason == Desktop::Game && pick(false, true).reason == Desktop::OwnCursor, "step aside by default");
    for (auto &guide : {petSize, dotSize, insideSize, sightSize, beamSize, penWeight}) {
        for (int i = 0; i < 5; ++i) {
            check(guide.nearest(guide.stops[i]) == i, "named size preset");
            if (i) {
                const double split = (guide.stops[i] + guide.stops[i - 1]) / 2;
                check(guide.nearest(split) == i && guide.nearest(split - .0001) == i - 1, "named size threshold");
            }
        }
    }
    const wstring player = Program::fileId(L"C:\\Games\\Roblox\\RobloxPlayerBeta.exe");
    const wstring studio = Program::fileId(L"C:\\Games\\Roblox\\RobloxStudioBeta.exe");
    check(!player.empty() && player == Program::fileId(L"c:/games/roblox/robloxplayerbeta.exe"),
          "Windows identity case and separator normalization");
    check(Program::fileId(L"trial.exe").empty() && Program::fileId(L"C:\\*\\game.exe").empty(),
          "no file names or wildcards as follow keys");
    check(!Program::validId(L"app:Chrome") && Program::validId(L"app:studio_org!viewer"),
          "package identity");
    p.follow(L"trial.exe", L"Trial");
    check(p.followed.empty(), "reject imprecise follow rule");
    for (int desktop = 0; desktop < 3; ++desktop) {
        p.mode(desktop);
        for (bool cross : {false, true})
            for (bool full : {false, true}) {
                p.sight.enabled = cross;
                p.sight.roam.fullscreen = full;
                p.sight.games.clear();
                auto screen = [&](const wstring &id, bool game, bool custom, bool fullscreen,
                                  bool video = false, bool paused = false) {
                    return Route::choose(p, false, L"trial.exe", game, custom, id, fullscreen, video,
                                         paused);
                };
                const auto normalGame = cross ? Desktop::Crosshair : Desktop::Game;
                check(pick(true, true).reason == normalGame, "only games get a fixed crosshair");
                check(screen(studio, false, false, true).reason ==
                          (full ? Desktop::FullScreen : Desktop::Active),
                      "full-screen app preference");
                check(screen(studio, false, true, true).reason ==
                          (full ? Desktop::FullScreen : Desktop::OwnCursor),
                      "custom cursor fallback");
                check(screen(studio, false, true, true, false, true).reason == Desktop::Active,
                      "confirmed pause returns ordinary pointer");
                for (auto cursor : {GameMode::Beside, GameMode::Dot}) {
                    p.follow(player, L"Roblox Player");
                    p.followed.at(player).cursor = cursor;
                    p.follow(player, L"Added twice");
                    check(p.followed.size() == 1 && p.followed.at(player).cursor == cursor,
                          "adding twice keeps cursor choice");
                    for (bool game : {false, true})
                        for (bool custom : {false, true}) {
                            auto r = screen(player, game, custom, true);
                            check(r.follows() && r.reason == Desktop::Active && r.inGame == game,
                                  "follow selected application only");
                            check(r.pointerMode(p) == (cursor == GameMode::Dot ? (p.pinned ? 1 : 2) : 0),
                                  "explicit cursor choice including pinned");
                            auto hidden = screen(player, game, custom, true, true);
                            check(hidden.reason == Desktop::Video && !hidden.follows() &&
                                      !hidden.inGame && !hidden.pointerMode(p),
                                  "video before any player rule");
                            check(!screen(studio, game, custom, false).follows(),
                                  "a similar program is not opted in");
                            check(screen(L"file:d:\\games\\roblox\\robloxplayerbeta.exe", true, custom,
                                         false)
                                          .reason == normalGame,
                                  "same basename in another location");
                        }
                    p.sight.games[L"trial.exe"] = L"Trial";
                    check(pick(false).reason == normalGame && !pick(false).follows(),
                          "game list identifies only");
                    check(screen(player, false, false, false).follows(),
                          "game list does not cancel a follow rule");
                    p.excluded[L"trial.exe"] = L"Trial";
                    check(screen(player, true, true, true).reason == Desktop::Excluded,
                          "make way precedes follow");
                    check(screen(player, true, true, true, true).reason == Desktop::Video,
                          "movies precede exclusions");
                    check(Route::choose(p, true, L"trial.exe", true, true, player, true, true).reason ==
                              Desktop::Screen,
                          "screen lock wins");
                    p.enabled = false;
                    check(pick(true).reason == Desktop::Disabled, "pause wins");
                    p.enabled = true;
                    p.excluded.clear();
                    p.sight.place(.1, .8);
                    p.sight.resetDesign();
                    check(p.sight.enabled == cross && p.sight.roam.fullscreen == full &&
                              p.sight.games.size() == 1 && p.sight.x == .5 && p.followed.size() == 1,
                          "reset preserves rules");
                    p.followed.erase(player);
                    p.sight.games.clear();
                    check(!screen(player, true, true, true).follows(), "stop following immediately");
                    check(pick(false).pointerMode(p) == desktop && p.mode() == desktop,
                          "desktop restored");
                }
            }
    }
    std::puts("Per-app choices, full screen, custom cursors, exclusions and restoration checked");
}

static void snipping() {
    const int start = checked;
    const auto match = [](const wchar_t *exe, bool full, LONG_PTR style, LONG_PTR exStyle,
                          bool maximized = false, bool front = false, const wchar_t *package = L"") {
        return RegionSelector::matches({nullptr, 1, {}, exe, package}, full, style, exStyle, maximized,
                                       front);
    };
    for (const auto *exe : {L"screenclippinghost.exe", L"snippingtool.exe", L"screensketch.exe"}) {
        for (auto extra : {0L, long(WS_EX_TRANSPARENT), long(WS_EX_TOPMOST),
                           long(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW)})
            check(match(exe, true, WS_POPUP, extra), "full non-activating snip overlay");
        check(!match(exe, false, WS_OVERLAPPEDWINDOW, 0), "ordinary background editor");
    }
    check(match(L"screenclippinghost.exe", false, 0, 0, false, true),
          "foreground system region selector");
    check(match(L"applicationframehost.exe", true, WS_POPUP, 0, false, true,
                L"microsoft.screensketch_8wekyb3d8bbwe!app"),
          "packaged screenshot overlay");
    check(match(L"applicationframehost.exe", true, WS_POPUP, 0, false, false,
                L"microsoftwindows.client.cbs_cw5n1h2txyewy!screenclipping"),
          "hosted clipping surface");
    for (const auto *exe :
         {L"brave.exe", L"explorer.exe", L"applicationframehost.exe", L"snippingtool.exe.old", L""})
        check(!match(exe, true, WS_POPUP, WS_EX_TOPMOST, false, true),
              "unrelated full window is not a snip");
    for (const auto *exe : {L"snippingtool.exe", L"screensketch.exe"}) {
        check(!match(exe, false, WS_OVERLAPPEDWINDOW, 0, false, true), "editor with a document");
        check(!match(exe, true, WS_OVERLAPPEDWINDOW, WS_EX_TOPMOST, true, true), "maximized editor");
    }
    check(!RegionSelector::visible(nullptr), "closed overlay cannot retain the pointer");
    const SCDisplay left{-1920, 0, 1920, 1080}, right{0, -240, 2560, 1440};
    for (const auto &screen : {left, right})
        check(ScreenMap::covers({-1920, -240, 2560, 1200}, screen), "region tool across both monitors");
    for (int mode : {0, 1, 2}) {
        Prefs prefs;
        prefs.mode(mode);
        const auto app = Program::fileId(L"C:\\Viewer\\viewer.exe");
        prefs.follow(app, L"Viewer");
        for (auto follower : {GameMode::Dot, GameMode::Beside}) {
            prefs.followed.at(app).cursor = follower;
            for (bool cross : {false, true}) {
                prefs.sight.enabled = cross;
                for (bool video : {false, true})
                    for (bool game : {false, true})
                        for (bool full : {false, true}) {
                            const auto route = [&](bool selecting) {
                                return Desktop::Route::choose(prefs, false, L"viewer.exe", game, true,
                                                              app, full, video, false, selecting);
                            };
                            const auto normal = route(false), capture = route(true);
                            check(capture.reason == Desktop::Snipping && !capture.follows() &&
                                      !capture.inGame && !capture.pointerMode(prefs),
                                  "snipping takes precedence over dots, game sights and video");
                            check(route(false) == normal &&
                                      route(false).pointerMode(prefs) == normal.pointerMode(prefs),
                                  "after selection the previous policy applies unchanged");
                        }
            }
        }
        check(Desktop::Route::choose(prefs, false, {}, false, false, {}, false, false, false, true)
                      .reason == Desktop::Snipping,
              "non-activating snip even with no foreground app");
        check(Desktop::Route::choose(prefs, false, {}, false, false).pointerMode(prefs) == mode,
              "normal pointer mode returns after snipping");
        check(Desktop::Route::choose(prefs, true, {}, false, false, {}, false, false, false, true)
                      .reason == Desktop::Screen,
              "a locked display stays asleep");
        prefs.enabled = false;
        check(Desktop::Route::choose(prefs, false, {}, false, false, {}, false, false, false, true)
                      .reason == Desktop::Disabled,
              "snipping never unpauses a pet");
    }
    std::printf("PASS %d synthetic Snipping Tool recognition and pointer policy checks\n",
                checked - start);
}
static void movies() {
    constexpr auto playing = Playback::Playing, paused = Playback::Paused, unknown = Playback::Unknown;
    for (const auto *app : {L"msedge.exe", L"chrome.exe", L"vlc.exe", L"firefox.exe", L"mpv.exe",
                            L"mediaplayer.exe", L"video.ui.exe"})
        check(ScreenMap::player(app), "known full-screen player");
    for (const auto *app : {L"chrome.exe.bak", L"robloxplayerbeta.exe", L"robloxstudiobeta.exe",
                            L"spotify.exe", L"launcher-vlc.exe"})
        check(!ScreenMap::player(app), "not a video application");
    const SCDisplay d{-1440, -240, 1440, 2560};
    check(ScreenMap::covers({-1440, -240, 0, 2320}, d), "negative full-screen coordinates");
    check(!ScreenMap::covers({-1440, -240, 0, 2280}, d), "maximized below taskbar is not full screen");
    {
        const Program brave{HWND(11), 86, L"c:\\browser\\brave.exe", L"brave.exe"};
        const vector<Display> displays{{{0, 0, 1920, 1080}}, {d}};
        check(!brave.fills(displays, {100, 50, 1500, 900}, false, WS_OVERLAPPEDWINDOW),
              "restored Brave window");
        for (LONG gap : {0, 1, 2}) {
            check(!brave.fills(displays, {0, 0, 1920, 1080 - gap}, true, WS_OVERLAPPEDWINDOW),
                  "maximized Brave with auto-hidden taskbar");
            check(!brave.fills(displays, {-1440 + gap, -240, 0, 2320}, true, WS_THICKFRAME),
                  "maximized Brave on vertical monitor with left taskbar");
        }
        check(brave.fills(displays, {0, 0, 1920, 1080}, true, WS_POPUP),
              "borderless Brave video is still eligible");
        check(brave.fills(displays, {-1440, -240, 0, 2320}, false, WS_POPUP),
              "borderless Brave on another screen");
        Prefs p;
        for (auto shape : {Shape::None, Shape::Ordinary}) {
            Manners cursor;
            auto tab = [&](bool locked) {
                cursor.enter(brave, locked);
                return Desktop::Route::choose(p, false, brave.exe, false, cursor.makingWay).reason;
            };
            const auto activity = [&]() {
                bool changed = false;
                for (int i = 0; i < 120; ++i)
                    changed |= cursor.look(shape, shape == Shape::None, 16, false, false, 1. / 60);
                return changed;
            };
            check(tab(false) == Desktop::Active && !activity() && !cursor.makingWay,
                  "an invisible pointer or stationary reports alone cannot send the pet away");
            check(tab(true) == Desktop::Active && activity() && tab(true) == Desktop::OwnCursor,
                  "a browser game can still lock the pointer");
            check(tab(false) == Desktop::Active && !activity() && !cursor.makingWay,
                  "unlock in the same Brave window releases the pet without waiting for movement");
            cursor.enter({HWND(12), 87, {}, L"trial.exe"}, false);
            check(activity() && cursor.makingWay, "ordinary app cursor detection remains enabled");
        }
        std::puts("Brave restored, maximized, auto-hide, borderless, hidden cursor and game unlock passed");
    }
    // A dedicated player keeps the conservative unknown-status behavior.
    const FullWindow a{1, 23, 0, L"mpv.exe"}, b{2, 41, 1, L"vlc.exe"}, third{3, 23, 1, L"mpv.exe"};
    {
        VideoGuard tabs;
        const FullWindow web{5, 77, 0, L"chrome.exe"};
        check(tabs.apply({{web, paused, 12}}, 1).blocked.empty(), "a paused browser tab is not a movie");
        check(tabs.apply({{web, unknown, 0}}, 2).blocked.empty(), "no browser media session");
        check(tabs.apply({{web, playing, 12}}, 3).blocked.contains(0), "actual browser movie protected");
        check(tabs.apply({{web, paused, 12}}, 3.15).blocked.empty(), "pause returns to browsing");
        check(tabs.apply({{web, playing, 12}}, 3.2).blocked.contains(0), "resume protects immediately");
        check(tabs.apply({{web, paused, 17}}, 3.4).blocked.empty(), "a new tab cannot inherit a movie");
        check(tabs.apply({{web, playing, 12}}, 4, 3.25).blocked.empty(), "late playback cannot cause a browser retreat");
        const Program tab{HWND(5), 77, {}, web.exe}, other{HWND(6), 77, {}, web.exe};
        auto live = tabs.apply({{web, playing, 12}, {b, playing, 10}}, 5);
        check(live.protection(tab, 0, true).movie(-1) == 0, "full screen with a fresh video");
        check(live.protection(tab, 0, false).movie(0) < 0, "exit browser full screen before the next sample");
        check(live.protection(other, 0, false).movie(0) < 0, "a different browser window covers the old movie");
        const auto spare = live.protection(other, 2, true);
        check(spare.movie(2) < 0 && spare.movie(0) == 0 && spare.movie(1) == 1 && spare.blocked.size() == 2,
              "second window of the same process keeps following on its own screen");
        const Program editor{HWND(42), 99, {}, L"editor.exe"};
        const Program player{HWND(2), 41, {}, b.exe};
        for (int turn = 0; turn < 6; ++turn) {
            const auto handoff =
                live.protection(turn % 2 ? editor : Program{}, turn % 2 ? 2 : -1, false);
            check(handoff.movie(0) == 0 && handoff.movie(1) == 1 && handoff.movie(2) < 0,
                  "switching focus elsewhere leaves both playing monitors protected");
        }
        check(live.protection(player, 1, false).blocked == std::set<int>{0},
              "a restored standalone player releases its old display before the next poll");
        check(live.protection(editor, 0, true).blocked == std::set<int>{1},
              "new fullscreen surface cannot inherit the previous browser movie");
        check(live.protection(editor, 1, true).blocked == std::set<int>{0},
              "new fullscreen surface cannot inherit the previous standalone player");
        check(live.protection(player, 2, true).blocked == std::set<int>({0, 2}),
              "moving a player clears the old display and protects the new one");
        check(tabs.deadline() > 5 && tabs.deadline() <= 5.67, "a stalled service cannot pin a stale browser video");
        live.expire();
        check(live.blocked == std::set<int>{1} && live.browserVideo.empty(), "expiration keeps the dedicated player clear");
        const FullWindow sameBrowser{6, 77, 2, web.exe};
        check(tabs.apply({{web, playing, 12}, {sameBrowser, playing, 12}}, 6).blocked.empty(),
              "one app-wide session cannot identify two browser windows");
        check(tabs.apply({{web, playing, 0}}, 6.4).blocked.empty(), "no session identity");
        check(tabs.apply({{web, unknown, 12}}, 6.5).blocked.empty(), "unconfirmed playback is not a browser video");
        check(ScreenMap{}.protection(tab, 0, true).movie(0) < 0, "no first-frame retreat before a browser query");
        check(ScreenMap{}.protection({HWND(2), 41, {}, b.exe}, 1, true).movie(0) == 1,
              "standalone movies remain protected before a query");
        for (const auto *exe : {L"chrome.exe", L"msedge.exe", L"firefox.exe", L"brave.exe", L"opera.exe",
                                L"vivaldi.exe", L"arc.exe", L"zen.exe", L"librewolf.exe", L"waterfox.exe",
                                L"chromium.exe", L"duckduckgo.exe", L"floorp.exe"}) {
            check(ScreenMap::browser(exe) && ScreenMap::player(exe) && !ScreenMap::dedicatedPlayer(exe) &&
                  desktopTools(exe), "browser is eligible for playback and ordinary browser cursors");
            Prefs p;
            p.sight.roam.fullscreen = true;
            for (bool full : {false, true}) {
                const auto route = [&](bool movie) {
                    return Desktop::Route::choose(p, false, exe, false, false, {}, full, movie);
                };
                check(route(false).reason == Desktop::Active, "normal or F11 page is still a browser");
                check(route(true).reason == Desktop::Video, "a playing movie stays clear");
                p.sight.games[exe] = L"Game";
                check(route(false).reason == Desktop::Game, "explicit browser game still applies");
                p.sight.games.clear();
                p.excluded[exe] = L"Excluded";
                check(route(false).reason == Desktop::Excluded, "explicit exclusion still applies");
                p.excluded.clear();
            }
        }
        std::puts("Browser play, pause, tab replacement, expiry, F11 and independent windows passed");
    }
    VideoGuard guard;
    auto sample = [&](Playback p, double t) { return guard.apply({{a, p, 92}, {b, playing, 44}}, t); };
    check(sample(unknown, 0).blocked == std::set<int>{0, 1}, "unknown playback protects both screens");
    check(sample(paused, 1).paused.empty() && sample(paused, 3).paused.empty(),
          "stale pause cannot release a movie");
    check(sample(playing, 4).blocked.size() == 2, "observed playing");
    check(sample(paused, 5).paused.empty() && sample(paused, 5.2).paused.empty(), "delayed release");
    auto ready = sample(paused, 5.4);
    check(ready.blocked == std::set<int>{1} && ready.paused == std::set<int>{0},
          "only the correctly paused screen returns");
    {
        auto expired = ready;
        expired.expire();
        check(expired.paused.empty() && expired.blocked == std::set<int>{0, 1},
              "stale pause re-protects dedicated players");
    }
    const auto first = ready.protection({HWND(1), 23, {}, a.exe}, 0, true);
    check(first.movie(0) < 0 && first.movie(1) == 1 &&
              ready.protection({HWND(2), 41, {}, b.exe}, 1, true).movie(0) == 1 &&
              ready.protection({HWND(3), 42, {}, L"other.exe"}, 2, false).movie(0) < 0,
          "pointer and foreground both matter");
    check(ready.confirmedPause({HWND(1), 23}) && !ready.confirmedPause({HWND(2), 23}),
          "only the same window");
    check(sample(playing, 5.41).blocked.size() == 2, "resume immediately");
    check(sample(paused, 6).paused.empty() && sample(paused, 7).paused.size() == 1,
          "pause after resume");
    check(sample(unknown, 8).paused.empty(), "loss of playback evidence");
    for (int i = 0; i < 4; ++i) {
        auto same = guard.apply({{a, i == 0 ? playing : paused, 92}, {third, paused, 92}}, 9 + i);
        check(same.blocked.size() == 2 && same.paused.empty(),
              "two full-screen players in same process");
    }
    check(guard.apply({}, 13) == ScreenMap{}, "leaving full screen clears history");
    sample(playing, 14);
    const vector<VideoGuard::Reading> replacement{{a, paused, 99}};
    const auto switched = guard.apply(replacement, 15);
    check(switched.paused.empty() && guard.apply(replacement, 16).paused.empty(),
          "new tab cannot inherit old playback");
    sample(playing, 17);
    auto replaced = a;
    replaced.window = 11;
    guard.apply({{replaced, paused, 92}}, 18);
    check(guard.apply({{replaced, paused, 92}}, 19).blocked.size() == 1,
          "window replacement cannot inherit old pause");
    const vector<VideoGuard::Reading> moviePlaying{{a, playing, 92}}, moviePaused{{a, paused, 92}};
    guard.apply(moviePlaying, 20);
    guard.apply(moviePaused, 20.1);
    check(guard.apply(moviePaused, 20.5, 20.4).paused.contains(0), "matching pause is accepted");
    const auto deadline = guard.deadline();
    check(std::abs(deadline - 21.06) < .0001, "deadline is relative to query start");
    check(std::abs(VideoGuard::delay(3600, deadline, 20.55) - .51) < .0001,
          "sleeping pet wakes for pause expiry");
    check(VideoGuard::delay(.016, deadline, 20.55) == .016, "expiry never delays an animation");
    check(VideoGuard::delay(1, deadline, 21.07) == 0, "expired guard wakes immediately");
    check(guard.apply(moviePaused, 21.83, 20.6).blocked.contains(0),
          "delayed reply cannot revive protection exception");
    check(guard.apply(moviePaused, 22).blocked.contains(0) &&
              guard.apply(moviePaused, 22.5).blocked.contains(0),
          "a new pause without a new playing observation cannot release the screen");
    guard.apply(moviePlaying, 22.6);
    guard.apply(moviePaused, 22.7);
    check(guard.apply(moviePaused, 23.1).paused.contains(0), "fresh play and pause can release again");
    check(guard.apply(moviePaused, 24.1, 24.0).blocked.contains(0),
          "even a fresh report after a missed deadline needs a new play");
    guard.apply(moviePlaying, 25, 24.1);
    guard.apply(moviePaused, 25.1);
    check(guard.apply(moviePaused, 25.5).blocked.contains(0) && guard.deadline() == 0,
          "late play is also unreliable");
    const vector<Display> all{{{0, 0, 1500, 1000}, {0, 0, 1500, 956}},
                              {{1500, 0, 1600, 1000}, {1500, 0, 1600, 952}},
                              {{-1200, 0, 1200, 1000}, {-1200, 0, 1200, 956}}};
    check(Retreat::plan({1499, 300}, 100, 0, all, {1}).seat == 2, "skip nearer movie display");
    check(Retreat::plan({1499, 300}, 100, 0, all, {1, 2}).seat < 0,
          "occupied displays leave no landing place");
    std::puts("Full-screen geometry, other monitors, player identity, pause, resume, stale and missing "
              "playback checked");
}

static void loading() {
    Launches launches;
    static bool first = true, second = true;
    const auto starting = [](DWORD pid) { return pid == 1 ? first : second; };
    launches.foreground(1, 0, starting);
    launches.foreground(2, .1, starting);
    launches.foreground(1, .2, starting);
    first = false;
    check(launches.waiting(.3, starting) && launches.active.size() == 1, "overlapping app starts stay coalesced");
    second = false;
    check(!launches.waiting(.4, starting), "last window ready ends the startup reaction");
    first = true;
    launches.foreground(0, .5, starting);
    launches.foreground(1, .7, starting);
    check(!launches.waiting(91, starting), "stale launches expire");
    LoadWatch load;
    auto step = [&](double t, bool cursor = true, bool allowed = true, bool pressed = false, bool less = false) {
        return load.step(t, cursor, allowed, pressed, less);
    };
    check(step(0) == SCWaitOff && step(.065) == SCWaitOff && step(.09) == SCWaitChase, "ignore a short wait");
    check(step(.16, false) == SCWaitChase && step(.17) == SCWaitChase, "merge brief interruptions");
    check(step(.27, false) == SCWaitOff && !load.pending(), "clear after loading");
    check(step(.5) == SCWaitOff && step(.6) == SCWaitSpinner, "alternating busy cursor");
    check(step(.62, true, true, true) == SCWaitOff && step(.95) == SCWaitOff && !load.pending(), "input cancels the whole load");
    step(1.1, false);
    check(step(2, true, false) == SCWaitOff && step(2.2) == SCWaitOff, "game suppression");
    load.reset();
    step(3);
    check(step(3.1, true, true, false, true) == SCWaitSpinner, "reduced motion chooses spinner");
    LoadingChase interrupted;
    for (int i = 0; i < 60; ++i)
        interrupted.advance(1. / 60, true, .8);
    for (int i = 0; i < 9; ++i)
        interrupted.advance(1. / 60, false, .8, i == 0);
    check(!interrupted.active(), "input quickly collects all five runners");
    for (const int hz : {30, 60, 120}) {
        for (double pace : {.5, 1., 2.}) {
            LoadingChase a;
            for (int n = 0; n < hz * 9; ++n) {
                const auto old = a;
                a.advance(1. / hz, n < 7.9 * hz, pace);
                if (a.extension() < 0 || a.extension() > 1 || a.scale() <= 0 || a.squash() <= -.1 || a.squash() >= .2)
                    throw std::runtime_error("unbounded loading transition");
                for (int i = 0; i < a.count; i++) {
                    const auto p = a.runner(i), before = old.runner(i);
                    if (p.pull < 0 || p.pull > 1 || (i && p.pull > a.runner(i - 1).pull + 1e-10))
                        throw std::runtime_error("out of order loading contacts");
                    if (p.frame < 0 || p.frame >= a.frames || std::hypot(p.x, p.y) + .55 * p.scale >= .62 ||
                        std::hypot(p.x - before.x, p.y - before.y) > 5.4 / hz)
                        throw std::runtime_error("loading runner jump or out of bounds");
                }
            }
            check(!a.active() && a.opacity() == 1 && a.scale() == 1, "precise merge and stop");
        }
    }
}

static void crosshair() {
    GameSight s;
    check(!s.enabled && s.shape == GameSight::Pet && s.size == 28 && s.opacity == 95, "opt-in sight defaults");
    vector<Display> displays{{{0, 0, 3840, 2160}, {}, 1}, {{-2560, 0, 2560, 1440}, {}, 1.5}, {{3840, 0, 682, 2560}, {}, 2}};
    RECT game{-2000, 100, -1000, 900};
    const auto a = s.target(game, displays);
    check(a && a->point.x == -1500 && a->point.y == 500 && a->scale == 1.5, "center on negative monitor");
    s.place(.25, .75);
    auto b = s.target(game, displays);
    check(b && b->point.x == -1750 && b->point.y == 700 && EqualRect(&game, &b->viewport), "windowed coordinates");
    b = s.target({3700, 0, 4500, 2000}, displays);
    check(b && b->point.x == 3900 && b->point.y == 1500 && b->scale == 2 && b->viewport.left == 3840, "follow and clip to portrait screen");
    check(!s.target({-5000, 0, -3000, 1500}, displays) && !s.target({3, 0, 25, 89}, displays), "no offscreen or minimized sight");
    s.place(2, -1);
    b = s.target(game, displays);
    check(b && b->point.x == -1001 && b->point.y == 100, "edge stays within client");
    auto other = s;
    other.size = NAN; other.opacity = 140; other.x = NAN; other.y = -1;
    other.sanitize();
    check(other.size == 28 && other.opacity == 100 && other.x == .5 && other.y == 0, "invalid settings are safe");
    check(s.sameArt(other), "placement and transparency reuse a still");
    other.right = true;
    check(!s.sameArt(other), "opposite paw repaints");
}
static void visit(const Cat &pet, SCDisplay home, SCPoint edge, int hz, double speed, bool interrupt, double scale = 1) {
    auto engine = std::unique_ptr<SCCompanion, decltype(&sc_destroy)>(sc_create(72), sc_destroy);
    auto *c = engine.get();
    sc_use_model(c, pet.model);
    sc_cursor_mode(c, 2);
    sc_nap_after(c, 60);
    EdgePlay player(72);
    auto o = sc_defaults();
    o.speed = speed;
    o.size = 108;
    o.idleDelay = 15;
    EdgeHabits h;
    h.game = EdgeHabits::Both;
    h.greeting = Greeting::Wave;
    h.delay = .5;
    h.zoom.frequency = ZoomSettings::Off;
    SCInput in{};
    in.screen = home;
    in.scale = scale;
    int click = -1, paw = -1, visits = 0;
    bool peek = false, reach = false, wave = false, accurate = true, continuity = true;
    SCPoint prev{};
    for (int i = 0; i < hz * 13; i++) {
        const auto was = player.step();
        in.now = 15 + double(i) / hz;
        in.pointer = i < hz / 2 ? SCPoint{home.left + home.width / 2, home.top + home.height / 2} : edge;
        in.pressed = interrupt && was == EdgePlay::Reaching && click < 0 ? 1 : 0;
        player.prepare(c, in, o, home, {home}, h, true);
        auto f = sc_step(c, o, in);
        player.finish(c, f, in.now, o.size * scale);
        accurate &= f.hotspot.x == in.pointer.x && f.hotspot.y == in.pointer.y;
        if (player.step() == EdgePlay::Leaving && was != EdgePlay::Leaving)
            visits++;
        peek |= player.step() == EdgePlay::Peeking;
        reach |= player.step() == EdgePlay::Reaching;
        wave |= sc_flourish_active(c) == SCFlourishWave;
        if (in.pressed) {
            click = i;
            check(!sc_edge_away(c), "a click ends the edge visit on this frame");
        }
        if (click >= 0 && paw < 0 && f.clip == SCLeft)
            paw = i;
        if (i > hz * 2 && player.step() == EdgePlay::Reaching)
            continuity &= std::hypot(prev.x - f.anchor.x, prev.y - f.anchor.y) < .42 * o.size * scale;
        prev = f.anchor;
    }
    if (visits != 1 || !peek || !reach || !(interrupt ? click >= 0 : wave) || player.traveling())
        std::fprintf(stderr, "%s %.1fx %d Hz, visits %d peek %d reach %d wave %d click %d step %d\n", narrow(pet.name).c_str(), scale, hz, visits, peek, reach, wave, click, int(player.step()));
    check(visits == 1 && peek && reach && (interrupt ? click >= 0 : wave) && !player.traveling(), "one complete visit per dwell");
    check(accurate && continuity, "no pointer offset or discontinuity");
    if (interrupt)
        check(paw >= click && double(paw - click) / hz < .23, "first click yields a paw");
}

static void edgeTrips() {
    const SCDisplay home{-1540, -130, 1540, 940}, other{0, 40, 1680, 1152};
    const SCPoint left{-1538, 345}, right{-1, 200}, bottom{-500, 809};
    check(!ScreenEdge::find(right, 108, home, {home, other}, true, 8), "monitor seam is not an edge");
    check(ScreenEdge::find(right, 108, home, {home}, true, 8)->side == ScreenEdge::Right, "exposed edge");
    check(!ScreenEdge::find({-1539, -113}, 108, home, {}, true, 9), "no top corners");
    check(!ScreenEdge::find(bottom, 92, home, {}, false, 9), "skip the bottom");
    check(!ScreenEdge::find(bottom, 92, home, {{-560, 810, 500, 800}}, true, 9), "stacked monitors");
    for (auto &file : CatFile::all()) {
        auto pet = file.open();
        check(bool(pet), "open a packed pet");
        visit(*pet, home, left, 30, .5, false);
        visit(*pet, home, right, 60, 1, false);
        visit(*pet, home, bottom, 120, 2, false);
        for (const auto p : {left, right, bottom})
            visit(*pet, home, p, 60, 1, true);
    }
    std::printf("%zu edge visits completed\n", CatFile::all().size() * 6);
    for (double dpi : {1.25, 1.5, 2.})
        visit(*CatFile::all().front().open(), home, right, 144, 1, false, dpi);
    std::mt19937 rng(111);
    ZoomSettings zoom;
    Landing previous = Landing::Mix;
    int selected = 0;
    for (int i = 0; i < 300; i++) {
        zoom.spare = false;
        check(!zoom.draw(rng, previous, true, false) && !zoom.draw(rng, previous, false, true), "never run over crosshair or disabled spare screen");
        if (auto plan = zoom.draw(rng, previous, false, false)) {
            check(plan->end != previous && plan->seconds >= 5.4 && plan->seconds <= 60, "varied duration and new landing");
            previous = plan->end;
            selected++;
        }
    }
    check(selected > 35 && selected < 95, "frequency in range");
    for (const auto end : {Landing::Skid, Landing::Flop, Landing::Bounce}) {
        for (double duration : {5.4, 30., 60.}) {
            const VerticalRun run{{duration, end}, home, -900, 108, 1};
            const auto last = run.sample(duration);
            bool continuous = true, top = false, bottom = false;
            auto prior = run.sample(0);
            for (double t = 1. / 240; t < duration; t += 1. / 240) {
                const auto f = run.sample(t);
                continuous &= f.phase >= 0 && f.phase < 1 && f.distance >= prior.distance && f.distance - prior.distance < home.height * .02;
                if (std::abs(f.anchor.y - prior.anchor.y) > home.height / 2)
                    continuous &= std::abs(f.anchor.y - (prior.anchor.y + prior.repeatY)) < home.height * .02;
                top |= f.repeatY > 0;
                bottom |= f.repeatY < 0;
                prior = f;
            }
            check(continuous && top && bottom && last.end == int(end) && last.repeatY == 0 && last.endPhase > .999, "continuous sprint through both edges and landing");
        }
    }
}
static void naps() {
    std::mt19937 rng(154);
    DreamPicker picker;
    const std::set<Dream> pool[] = {{Dream::Fish, Dream::Yarn, Dream::Mouse, Dream::Butterfly},
                                    {Dream::Bone, Dream::Ball, Dream::Disc, Dream::Butterfly},
                                    {Dream::Berry, Dream::Mouse, Dream::Ball, Dream::Butterfly},
                                    {Dream::Carrot, Dream::Butterfly, Dream::Yarn, Dream::Ball},
                                    {Dream::Bamboo, Dream::Butterfly, Dream::Ball, Dream::Mouse},
                                    {Dream::Apple, Dream::Yarn, Dream::Disc, Dream::Ball},
                                    {Dream::Fish, Dream::Ball, Dream::Butterfly, Dream::Disc},
                                    {Dream::Mouse, Dream::Yarn, Dream::Disc, Dream::Butterfly},
                                    {Dream::Apple, Dream::Butterfly, Dream::Ball, Dream::Yarn},
                                    {Dream::Butterfly, Dream::Apple, Dream::Yarn, Dream::Disc},
                                    {Dream::Apple, Dream::Ball, Dream::Yarn, Dream::Disc},
                                    {Dream::Carrot, Dream::Apple, Dream::Butterfly, Dream::Ball},
                                    {Dream::Disc, Dream::Ball, Dream::Mouse, Dream::Fish},
                                    {Dream::Fish, Dream::Apple, Dream::Butterfly, Dream::Ball}};
    static_assert(std::size(pool) == std::size(families));
    for (auto family : families) {
        std::optional<Dream> prev;
        for (int n = 0; n < 25; n++) {
            std::set<Dream> bag;
            for (int i = 0; i < 4; i++) {
                const auto next = picker.next(family, rng);
                check(next != prev && pool[family].count(next), "no repeated or wrong-species dreams");
                bag.insert(next);
                prev = next;
            }
            check(bag.size() == 4, "all four subjects visited");
        }
    }
    for (double size : {38., 62., 108., 132.}) {
        const double tile = 1.54 * size;
        for (double x : {.27 * tile, 190., 380 - .27 * tile})
            for (double y : {tile * .18, 124., 260 - tile * .38}) {
                const SCPoint root{x, 260 - y}, head{x - tile * .135, root.y - tile * .14};
                auto l = DreamLayout::fit(head, root, tile, {0, 0, 380, 260}, 1);
                check(l.has_value(), "room for a dream beside each edge");
                const SCPoint m{head.x + l->center.x, head.y - l->center.y};
                const double dx = l->unit * 60, dy = l->unit * 48;
                check(m.x >= dx && m.x + dx <= 380 && m.y >= dy && m.y + dy <= 260 &&
                      (std::abs(l->center.x) > dx || std::abs(l->center.y) > dy), "dream onscreen without covering face");
            }
    }
    for (int i = 0; i <= int(Dream::Apple); i++) {
        const Dream kind = Dream(i);
        const int n = kind == Dream::Fish || kind == Dream::Butterfly ? 6 : 1;
        std::set<int> frames;
        for (int j = 0; j <= 600; j++)
            frames.insert(Dreams::frame(kind, j / 600.));
        check(int(frames.size()) == n && *frames.begin() == 0 && *frames.rbegin() == n - 1, "every frame within pack");
    }
    for (const auto &file : CatFile::all()) {
        const auto pet = file.open();
        Dreams sleep(104);
        SCOutput f{};
        f.anchor = {216, 170};
        f.clip = SCSleep;
        f.breath = 1;
        const SCDisplay screen{0, 0, 432, 256};
        SCPortrait p{};
        const auto step = [&](double now, double phase, bool away, bool enabled) {
            sc_model_portrait(pet->model, SCSleep, phase, away ? pi : -.785, 108, &p);
            sleep.update(*pet, p, f, screen, 1, now, enabled);
        };
        step(0, 0, false, true);
        check(!sleep.active() && sleep.due() >= 7 && sleep.due() <= 15, "first dream after settling");
        const double first = sleep.due();
        double at = first;
        std::set<Dream> visited;
        for (int i = 0; i < 4; i++) {
            step(at, 0, false, true);
            check(sleep.active(), "dream started");
            const auto kind = *sleep.kind();
            visited.insert(kind);
            const auto end = sleep.until();
            check(end - at >= 6.2 && end - at <= 8.6 && sleep.due() - end >= 20 && sleep.due() - end <= 42, "timed dream and snores");
            for (int phase = 0; phase < 4; phase++) {
                step(at + 2 + phase * .1, phase / 4., false, true);
                const auto lip = sleep.droplet();
                check(bool(lip) == food(kind), "droplet only for food");
                if (lip) {
                    const double x = lip->x - f.anchor.x - p.head.x, y = lip->y - f.anchor.y - p.head.y;
                    check(y > 0 && std::hypot(x, y) < 1.1 * p.span, "droplet follows jaw");
                }
                for (int j = 0; j < p.markCount; j++)
                    if (p.marks[j].kind == SCMarkSnooze)
                        check(!p.marks[j].alpha, "Zs have faded out");
            }
            step(at + 3, .6, true, true);
            check(!sleep.droplet(), "no droplet through back of head");
            step(end + .1, .7, false, true);
            check(!sleep.active(), "clean end of dream");
            at = sleep.due();
        }
        check(visited.size() == 4, "each member of the species rotation");
        step(at, .5, false, true);
        step(at + .5, .5, false, false);
        check(!sleep.active(), "little tricks or reduced motion cancels dream");
        step(at + 1, .5, false, true);
        step(sleep.due(), .5, false, true);
        check(sleep.active(), "return to sleep");
        f.clip = SCWalk;
        step(at + 20, 0, false, true);
        check(!sleep.active(), "waking clears the dream immediately");
    }
}

// Advance the real engine with a stationary hand. Unlike the pose sampling above, settling,
// snores, sleep and waking must all be produced by sc_step itself.
static void settledNaps() {
    for (const auto &file : CatFile::all()) {
        const auto pet = file.open();
        std::unique_ptr<SCCompanion, decltype(&sc_destroy)> owner(sc_create(74), sc_destroy);
        auto *engine = owner.get();
        sc_use_model(engine, pet->model);
        sc_cursor_mode(engine, 2);
        sc_nap_after(engine, 10);
        sc_tell(engine, {}); // leave the body undisturbed so that three visits fit in one nap
        SCInput in{};
        in.screen = {-500, -80, 800, 520};
        in.pointer = {-180, 230};
        in.scale = 1;
        SCOptions o = sc_defaults();
        o.size = 108;
        o.idleDelay = 1;
        Dreams dream(74);
        double asleep = -1, lastEnd = -1, start = -1;
        std::optional<Dream> previous;
        uint32_t visits = 0;
        bool stable = true;
        for (int i = 0; i < 2400 && visits < 3; i++) {
            in.now = 100 + i * .1;
            auto f = sc_step(engine, o, in);
            SCPortrait p{};
            sc_portrait(engine, &p);
            const bool was = dream.active();
            dream.update(*pet, p, f, in.screen, in.scale, in.now, true);
            if (asleep < 0 && f.clip == SCSleep && f.breath > 0)
                asleep = in.now;
            stable &= f.hotspot.x == in.pointer.x && f.hotspot.y == in.pointer.y;
            if (dream.active() && !was) {
                if (visits == 0)
                    check(asleep >= 0 && in.now - asleep >= 7 && in.now - asleep < 15.11, "natural sleep to first dream");
                else
                    check(in.now - lastEnd >= 19.89 && in.now - lastEnd < 42.11, "quiet time between dreams");
                check(dream.kind() != previous, "successive dreams differ");
                previous = dream.kind();
                start = in.now;
                visits++;
            } else if (was && !dream.active()) {
                check(in.now - start >= 6.19 && in.now - start < 8.71, "dream duration in a real nap");
                lastEnd = in.now;
            }
        }
        check(stable && visits == 3 && dream.active(), "three visits in a settled nap");
        in.pointer.x += 100;
        in.now += .03;
        const auto f = sc_step(engine, o, in);
        SCPortrait pose{};
        sc_portrait(engine, &pose);
        dream.update(*pet, pose, f, in.screen, 1, in.now, true);
        check(!dream.active() && !dream.droplet(), "moving the real engine wakes the pet immediately");
    }
    std::printf("%zu pets slept, dreamed three times and woke on movement\n", CatFile::all().size());
}

// Isolate the process's registry under a new, unique key. Never touch the owner’s real profile.
class ScratchSettings {
    HKEY root = nullptr;
    wstring name = L"Software\\ShadowTests-" + Prefs::newId();
  public:
    ScratchSettings() {
        DWORD created = 0;
        check(RegCreateKeyExW(HKEY_CURRENT_USER, name.c_str(), 0, nullptr, 0, KEY_ALL_ACCESS, nullptr, &root, &created) == ERROR_SUCCESS
              && created == REG_CREATED_NEW_KEY, "create a fresh test registry");
        check(RegOverridePredefKey(HKEY_CURRENT_USER, root) == ERROR_SUCCESS, "redirect test process registry");
    }
    ~ScratchSettings() {
        if (RegOverridePredefKey(HKEY_CURRENT_USER, nullptr) == ERROR_SUCCESS) {
            RegCloseKey(root);
            RegDeleteTreeW(HKEY_CURRENT_USER, name.c_str());
        }
    }
};
static void updatePreferences() {
    using namespace updates;
    bool quit = false;
    {
        Manager manual;
        check(manual.view().daily && manual.view().checked == L"Never" && manual.wait() > 35 &&
                  manual.wait() <= 45,
              "daily checks start enabled after a delay on a clean profile");
        manual.tick(true, true, quit);
        check(!quit && !manual.view().busy(), "opening Shadow never starts a first-run lookup");
        manual.perform(Action::Install);
        manual.perform(Action::Download);
        check(!manual.view().busy(), "no download or restart without a verified update");
        manual.perform(Action::Daily);
        check(!manual.view().daily && !Manager{}.view().daily, "explicit off survives reopening");
        manual.perform(Action::Daily);
        check(manual.view().daily && manual.wait() > 35 && manual.wait() <= 45, "opt in with a startup delay");
    }
    Manager second;
    check(second.view().daily, "keep the daily choice");
    second.perform(Action::Daily);
    check(!second.view().daily && second.wait() > 1000, "opt out cancels schedule");
    second.perform(Action::Local, L"missing");
    second.perform(Action::Cancel);
    const double limit = now() + 5;
    while (second.view().busy() && now() < limit) {
        second.tick(true, true, quit);
        Sleep(1);
    }
    check(!quit && !second.view().busy() && !second.view().badge() && second.view().checked == L"Never", "cancelled local check");
    check(!Manager{}.view().daily, "opt out persists");
    std::puts("Updater defaults, opt in, cancellation and restart guards passed");
}
#include "SetRules.hpp"

static void settings() {
    ScratchSettings isolated;
    updatePreferences();
    constexpr auto key = L"Software\\ShadowCat\\Companion";
    const DWORD outer = 0x203b65, radius = 17;
    RegSetKeyValueW(HKEY_CURRENT_USER, key, L"DotOuter", REG_DWORD, &outer, sizeof outer);
    RegSetKeyValueW(HKEY_CURRENT_USER, key, L"DotSize", REG_DWORD, &radius, sizeof radius);
    Prefs p = Prefs::load();
    check(p.dot.outer == outer && p.dot.diameter == radius && p.dot.text.kind == TextPointer::Dot, "3.2 settings load with the default text dot");
    check(p.dot.arrows == ArrowStyle{}, "older profiles gain directional arrows and move handles");
    check(p.edges.enabled && !p.sight.enabled && !p.sound && p.pets.empty(), "new controls have safe defaults");
    check(!p.rhythm.player, "existing users have no automatic music player");
    {
        const auto player = Program::fileId(L"C:\\Music\\Browser.exe");
        p.rhythm.player = MusicPlayer{player, {L"Browser", 171, true}};
        check(p.rhythm.add(player, L"Game"), "same app may have an independent game rule");
        p.save();
        check(Prefs::load().rhythm == p.rhythm,
              "player identity, tempo and approval restored independently");
        p.rhythm.player.reset();
        p.save();
        const auto gameOnly = Prefs::load().rhythm;
        check(!gameOnly.player && gameOnly.rules == p.rhythm.rules,
              "player reset clears just its own permission");
        p.rhythm.rules.clear();
        p.save();
    }
    check(p.sight.roam == RoamSettings{} && p.sight.roam.enabled && p.sight.roam.memes,
          "old profiles default to enabled roaming acts");
    const DWORD off = 0, on = 1;
    RegSetKeyValueW(HKEY_CURRENT_USER, key, L"Games", REG_DWORD, &off, sizeof off);
    for (const auto cursor : {off, on}) {
        RegSetKeyValueW(HKEY_CURRENT_USER, key, L"CatCursor", REG_DWORD, &cursor, sizeof cursor);
        const auto old = Prefs::load();
        check(old.sight.mode() == GameMode::Away && old.followed.empty(),
              "legacy global follow has no application identity");
        RegSetKeyValueW(HKEY_CURRENT_USER, key, L"GamePointer", REG_DWORD, &on, sizeof on);
        RegSetKeyValueW(HKEY_CURRENT_USER, key, L"FollowCustom", REG_DWORD, &on, sizeof on);
        check(Prefs::load().followed.empty(), "never infer an opt-in from the old game pointer");
    }
    {
        const auto id = Prefs::newId();
        Profile model;
        model.base = L"Jun";
        model.movement = SCSpeciesRaccoon;
        model.fit = ModelFit{SCBindAuto, 3, .82, true};
        model.nickname = L"Acorn";
        model.face = {1, 2, 3, 4};
        model.motion = curious;
        p.keep(id, model);
        p.choose(id);
        p.save();
        const auto reopened = Prefs::load();
        check(reopened.profile() == model && reopened.profile().face == model.face && reopened.family() == SCSpeciesRedPanda &&
              reopened.movement() == SCSpeciesRaccoon, "model metadata, motion and thumbnail survive reload");
        p.remove(id);
        p.choose(L"Shadow");
    }
    std::mt19937 random(14);
    const auto dye = [&]() -> Finish::Dye { return random() % 2 ? std::optional<uint32_t>(random() & 0xffffff) : std::nullopt; };
    for (int trial = 0; trial < 40; trial++) {
        p.pets.clear();
        p.dot.text = {TextPointer::Kind(trial % 5), dye(), 14. + trial % 19, 1. + (trial % 5) * .5};
        p.dot.arrows = {20. + trial % 9, bool(trial & 1), bool(trial & 2)};
        p.sight = {};
        p.sight.enabled = trial % 2;
        p.sight.roam = {bool(trial & 1), bool(trial & 2), bool(trial & 4), bool(trial & 8)};
        p.sight.roam.fullscreen = trial % 4 != 0;
        p.sight.roam.memes = trial % 3 != 1;
        p.playScene = trial % 3;
        p.independentPlay = trial % 2;
        p.playInverted = trial % 4 == 1;
        p.followed.clear();
        if (trial % 4)
            p.follow(L"file:c:\\games\\demo.exe", L"Demo");
        if (trial % 3)
            p.followed[L"app:test_app!studio"] = {L"Studio", GameMode::Dot};
        p.sight.right = trial % 3;
        p.sight.color = dye();
        p.sight.opacity = 25 + 5 * (trial % 16);
        p.sight.size = 14 + trial;
        p.sight.shape = GameSight::Kind(trial % 5);
        p.sight.place((trial * 2013) / 1e6, 1. - trial / 100.);
        if (trial % 2)
            p.sight.games.emplace(L"trial.exe", L"Windowed game");
        p.edges = {bool(trial % 3), bool(trial % 2), EdgeHabits::Game(trial % 4), Greeting(trial % 10),
                   double(4 + trial % 22) / 10, {ZoomSettings::Frequency(trial % 4), ZoomSettings::Duration(trial % 3),
                   Landing(trial % 4), bool(trial % 2)}};
        for (int i = 0; i < 12; i++) {
            Profile q;
            q.base = CatFile::all()[(trial + i) % CatFile::all().size()].name;
            q.made = i + 1;
            q.nickname = L"New pet " + std::to_wstring(i);
            q.favorite = welcome[size_t(i) % std::size(welcome)];
            auto &f = q.finish;
            f.hat = Hat(random() % std::size(racks::hats));
            f.clothes = Clothes(random() % std::size(racks::clothes));
            f.glasses = Eyewear(random() % std::size(racks::glasses));
            f.back = Back(random() % std::size(racks::backs));
            f.coat = dye(), f.eyes = dye(), f.otherEye = dye(), f.beans = dye(), f.hatDye = dye();
            f.glint = Finish::Glint(random() % 4), f.tip = Finish::TailInk(random() % 4);
            f.glintColor = dye(), f.tipColor = dye();
            if ((trial + i) % 2 && !PetDesign::all().empty()) {
                const auto &design = PetDesign::all()[size_t(trial * 12 + i) % PetDesign::all().size()];
                const auto *file = CatFile::named(design.base);
                if (file && file->name == design.base) {
                    q.base = design.base;
                    f.selectLook(&design);
                }
            }
            if (const auto *file = CatFile::named(q.base); file && (i + trial) % 3) {
                vector<const Costume *> looks;
                for (const auto &style : costumes)
                    if (style.family == file->family)
                        looks.push_back(&style);
                f.wearMeme(looks[(i + trial) % looks.size()]);
                f.ownMemeCoat = bool(i % 2);
                f.regularReaction = bool(trial % 2);
            }
            if (!f.plain())
                q.face = {1, 3, 8, uint8_t(random())};
            p.keep(Prefs::newId(), q);
        }
        p.choose(p.made().at(trial % 12));
        p.save();
        Prefs copy = Prefs::load();
        check(copy.cat == p.cat && copy.dot == p.dot && copy.edges == p.edges, "text settings, edges and selected pet round trip");
        check(std::abs(copy.sight.x - p.sight.x) < 1e-6 && std::abs(copy.sight.y - p.sight.y) < 1e-6, "crosshair placement precision");
        copy.sight.x = p.sight.x, copy.sight.y = p.sight.y;
        check(copy.sight.roam.memes == p.sight.roam.memes, "roaming performances survive an unrelated opt-out");
        check(copy.followed == p.followed,
              "per-app additions, cursor choices and removals survive reopening");
        check(copy.playScene == p.playScene && copy.playInverted == p.playInverted &&
                  copy.independentPlay == p.independentPlay,
              "play settings survive reopening");
        check(copy.sight == p.sight && copy.made() == p.made(), "crosshair style and pet order round trip");
        for (const auto &[id, profile] : p.pets) {
            const auto &saved = copy.profile(id);
            check(profile == saved && saved.face == profile.face, "saved pet, reaction, paint, wardrobe and face");
        }
    }
    std::puts("480 custom profiles saved and restored");
    p.pets.clear();
    for (const auto &d : PetDesign::all()) {
        const auto *file = CatFile::named(d.base);
        if (!file || file->name != d.base)
            continue;
        Profile made;
        made.base = d.base;
        made.made = d.index;
        made.finish.selectLook(&d);
        made.finish = made.finish.in(freshSets[(d.index - 1) % 6].outfit());
        made.finish.otherEye = 0x4a3723;
        made.finish.eyes = 0x5e9b40;
        made.finish.hatDye = 0x550011;
        made.finish.backDye = 0x09a3b5;
        p.keep(Prefs::newId(), made);
    }
    p.save();
    const auto savedCoats = Prefs::load();
    for (const auto &[id, profile] : p.pets)
        check(profile == savedCoats.profile(id), "new and classic coat keys, dyes and all four outfit slots reopen");
    std::printf("%zu saved coats reopened with the fresh sets\n", p.pets.size());

    // 3.4 stored a base and a reaction without a design key. An unfamiliar key must
    // fall back to that same base without showing the missing style's old thumbnail.
    p.pets.clear();
    Profile old;
    old.nickname = L"Pocket";
    old.base = L"Biscuit";
    old.made = 147;
    old.favorite = Greeting::Nuzzle;
    old.finish.hat = Hat::crown;
    old.finish.eyes = 0x77bcaa;
    old.face = {1, 2, 3};
    old.motion = curious;
    const auto id = Prefs::newId();
    p.keep(id, old);
    p.choose(id);
    p.edges.greeting = Greeting::Run;
    p.save();
    const auto restored = Prefs::load();
    check(restored.cat == id && restored.profile() == old && restored.profile().face == old.face &&
          restored.edges.greeting == Greeting::Run, "a saved 3.4 dog and the old Run setting are unchanged");
    const auto path = wstring(key) + L"\\Pets\\" + id;
    for (const auto *unknown : {L"unknown-design", L"tortie"}) {
        const auto bytes = DWORD((std::wcslen(unknown) + 1) * sizeof(wchar_t));
        check(RegSetKeyValueW(HKEY_CURRENT_USER, path.c_str(), L"Design", REG_SZ, unknown, bytes) == ERROR_SUCCESS,
              "stage a missing or incompatible saved design");
        auto loaded = Prefs::load();
        check(loaded.cat == id && loaded.profile() == old && loaded.profile().face.empty(),
              "fall back to original, preserve dyes and discard stale thumbnail");
    }
    std::puts("3.4 profile compatibility and unavailable designs passed");
    for (const auto &style : costumes) {
        Profile worn;
        worn.base = style.family == SCSpeciesDog ? L"Koda" : style.family == SCSpeciesCat ? L"Latte" : speciesInfo(style.family).favorite;
        worn.nickname = L"Comet";
        worn.made = 5757;
        worn.favorite = Greeting::Kiss;
        if (style.family == SCSpeciesDog || style.family == SCSpeciesCat)
            worn.finish.selectLook(PetDesign::find(style.family == SCSpeciesDog ? L"shiba" : L"snowshoe"));
        worn.finish.coat = 0x4c81ca;
        worn.finish.hat = Hat::crown;
        worn.finish.eyes = 0x226789;
        worn.finish.glint = Finish::Heart;
        worn.face = {11, 23, 71};
        p.pets.clear();
        const auto regular = worn;
        worn.finish.wearMeme(&style);
        worn.finish.ownMemeCoat = true;
        worn.finish.regularReaction = true;
        p.keep(id, worn);
        p.choose(id);
        p.save();
        auto saved = Prefs::load();
        check(saved.profile() == worn && saved.profile().face == worn.face, "custom costume round trip");
        const auto outfit = style.kind >= SCFlourishScholar ? wstring(key) + L"\\Grove.v1\\" + id : path;
        wchar_t keyName[48]{};
        DWORD length = sizeof keyName;
        check(RegGetValueW(HKEY_CURRENT_USER, outfit.c_str(), L"Meme", RRF_RT_REG_SZ, nullptr, keyName, &length) == ERROR_SUCCESS
              && wstring(keyName) == style.key, "costume uses its stable key");
        for (const auto *unknown : {L"unavailable", style.family == SCSpeciesCat ? L"snoop" : L"gnarp"}) {
            const DWORD bytes = DWORD((std::wcslen(unknown) + 1) * sizeof(wchar_t));
            check(RegSetKeyValueW(HKEY_CURRENT_USER, outfit.c_str(), L"Meme", REG_SZ, unknown, bytes) == ERROR_SUCCESS,
                  "stage unavailable or wrong species costume");
            const auto fallback = Prefs::load();
            check(fallback.profile() == regular && fallback.profile().face.empty(), "unknown costume restores the regular look and drops old face");
        }
        saved.keep(id, worn);
        saved.save();
        auto removed = Prefs::load().profile();
        removed.finish.wearMeme(nullptr);
        removed.face = {};
        p.keep(id, removed);
        p.save();
        check(Prefs::load().profile() == regular && RegGetValueW(HKEY_CURRENT_USER, outfit.c_str(), L"Meme",
              RRF_RT_REG_SZ, nullptr, nullptr, &length) == ERROR_FILE_NOT_FOUND, "taking off clears the key after relaunch");
    }
    std::puts("54 saved costumes, unavailable keys, species mismatch and removal passed");
    setStorage(p, id, path);
    outfitRecovery(p, id, path);
}

static void comparisonLimits() {
    vector<uint8_t> original(128 * 128 * 4, 0);
    auto changed = original;
    changed[0] = 1;
    check(ThumbnailDifference(original, changed).matches() && !ThumbnailDifference(original, changed).recoloured(),
          "rounding alone never counts as applying a dye");
    check(!ThumbnailDifference(original, changed).matches(true), "software draws must match byte for byte");
    changed[3] = 1;
    check(!ThumbnailDifference(original, changed).matches(), "reject any change in coverage");
    changed[3] = 0;
    changed[0] = 21;
    check(!ThumbnailDifference(original, changed).matches(), "reject a single large error");
    for (int i = 0; i < 11; i++)
        changed[4 * i] = 2;
    check(!ThumbnailDifference(original, changed).matches(), "reject too many outliers");
    for (int i = 0; i < 129; i++)
        changed[4 * i] = 1;
    check(!ThumbnailDifference(original, changed).matches(), "reject a widespread shift by one");
    for (int i = 0; i < 164; i++)
        changed[4 * i] = 25;
    check(!ThumbnailDifference(original, changed).matches() && ThumbnailDifference(original, changed).recoloured(),
          "distinguish a real change of coat");
    CoatDraws draws;
    draws.fill(original);
    draws[0] = changed;
    check(steadyCoat(draws).empty(), "reject even a single frame with a different dye");
    draws[0] = original;
    draws[0][3] = 1;
    check(steadyCoat(draws).empty(), "never filter a change in coverage");
    draws[0][3] = 0;
    draws[0][0] = draws[1][0] = draws[2][0] = 44;
    check(steadyCoat(draws) == original, "isolate transient colour variation on the same geometry");
    draws[3][0] = 44;
    check(!ThumbnailDifference(original, steadyCoat(draws)).matches(), "reject a persistent one-pixel error");
}

// A profile view catches the prints on the fabric. From behind, the bag is no longer
// obscured by the head. Check that each of the 24 pieces takes its own dye on the GPU.
static void renderOutfits(Studio &studio, const wstring &out) {
    check(CatFile::all().size() == 118, "complete catalog for outfit renders");
    constexpr int side = 320;
    constexpr double angles[] = {-.3, 1.45, -2.75};
    constexpr const wchar_t *models[] = {L"Shadow", L"Biscuit", L"Ember", L"Clover", L"Jun", L"Bandit"};
    static_assert(std::size(models) == std::size(freshSets));
    constexpr int width = int(std::size(angles)) * side, height = int(std::size(models)) * side;
    vector<uint8_t> sheet(width * height * 4);
    for (int row = 0; row < int(std::size(models)); ++row) {
        const auto *file = CatFile::named(models[row]);
        check(file && file->name == models[row], "outfit model");
        const auto base = file->open();
        const auto outfit = freshSets[row].outfit();
        const auto draw = [&](const Finish &finish, int col) {
            const auto pet = dressed(base, finish);
            auto tile = studio.still(*pet, SCIdle, .2, angles[col], side);
            vector<uint8_t> pixels(side * side * 4);
            check(tile && studio.read(*tile, tile->size, pixels.data(), side * 4), "read back outfit");
            return pixels;
        };
        Finish::Dye Finish::*const dyes[] = {&Finish::hatDye, &Finish::clothDye, &Finish::glassDye, &Finish::backDye};
        for (int col = 0; col < int(std::size(angles)); ++col) {
            const auto original = draw(outfit, col);
            for (int y = 0; y < side; ++y)
                std::memcpy(sheet.data() + ((row * side + y) * width + col * side) * 4, original.data() + y * side * 4, side * 4);
            for (int part = 0; part < 4; ++part) {
                constexpr int bestView[] = {0, 1, 0, 2};
                if (bestView[part] != col)
                    continue;
                auto recoloured = outfit;
                recoloured.*dyes[part] = 0x04ff85;
                const ThumbnailDifference diff(original, draw(recoloured, col), side);
                check(!diff.alpha && diff.distinct > 32, "each piece accepts a dye without changing shape");
            }
        }
    }
    check(encode(out + L"\\Outfits.png", sheet.data(), width, height), "save all six sets from three sides");
    std::puts("All 24 pieces changed colour independently on six models");
}

// Direct3D and Direct2D share the real render target. No screen is captured or touched.
static void render(const wstring &out, bool warp) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    auto studio = Studio::open(warp);
    check(bool(studio), "Direct3D and Direct2D");
    renderOutfits(*studio, out);
    // Check real run-pose compositing and cache reuse with every family.
    {
        constexpr int side = 176, cols = 6;
        auto tile = studio->canvas({side, side});
        check(bool(tile), "loading surface");
        vector<uint8_t> pixels(side * side * 4), sheet(pixels.size() * cols * std::size(families));
        LoadingArt art;
        for (auto family : families) {
            const auto pet = CatFile::named(speciesInfo(family).favorite)->open();
            SCPortrait p{};
            sc_model_portrait(pet->model, SCSit, .1, -.2, 100, &p);
            p.markCount = 0;
            LoadingChase chase;
            int cell = 0;
            for (int i = 0; i <= 112; ++i) {
                chase.advance(1. / 60, i < 76, 1);
                if (i == 75)
                    check(art.cached() == 16, "only sixteen shared run poses");
                if (!chase.active()) {
                    art.clear();
                    continue;
                }
                studio->clear(*tile);
                check(art.draw(*studio, *tile, *pet, p, {88, 117}, chase), "render split or merge");
                check(art.liquid() == (chase.spread < .99), "GPU split active only during the transition");
                if (i != 1 && i != 10 && i != 19 && i != 32 && i != 64 && i != 91)
                    continue;
                check(studio->read(*tile, tile->size, pixels.data(), side * 4), "read split or merge");
                int ink = 0;
                for (size_t n = 3; n < pixels.size(); n += 4)
                    ink += pixels[n] > 90;
                check(ink > 65, "visible pet throughout split");
                for (int y = 0; y < side; ++y)
                    std::memcpy(sheet.data() + ((int(family) * side + y) * cols * side + cell * side) * 4,
                                pixels.data() + y * side * 4, 4 * side);
                ++cell;
            }
            check(cell == cols && !art.cached() && !chase.active(), "all loading frames and cleanup");
        }
        check(encode(out + L"\\loading.png", sheet.data(), side * cols, side * int(std::size(families))), "loading sample sheet");
    }
    constexpr int thumb = 128;
    const int across = 4 * thumb, down = (sc_look_count() + 3) / 4 * thumb;
    vector<uint8_t> faces(size_t(across) * down * 4);
    for (const auto &d : PetDesign::all()) {
        const auto *file = CatFile::named(d.base);
        if (!file || file->name != d.base)
            continue;
        const auto base = file->open();
        const auto read = [&](const Finish &f) {
            const auto pet = dressed(base, f);
            CoatDraws draws;
            for (auto &frame : draws) {
                const auto bust = studio->bust(*pet, file->brow, thumb);
                frame.resize(thumb * thumb * 4);
                if (!bust || !studio->read(*bust, bust->size, frame.data(), thumb * 4))
                    throw std::runtime_error("read a design face");
                if (warp)
                    break;
            }
            if (!warp)
                check(std::all_of(draws.begin() + 1, draws.end(), [&](const auto &frame) { return frame == draws.front(); }),
                      "cached portraits are pixel-identical across all seven draws");
            auto pixels = warp ? std::move(draws.front()) : steadyCoat(draws);
            check(!pixels.empty(), "stable colour and coverage on identical draws");
            return pixels;
        };
        Finish f;
        const auto original = read(f);
        f.selectLook(&d);
        const auto exact = read(f);
        check(ThumbnailDifference(original, exact).recoloured(), "the chosen design visibly replaces its base mesh");
        const auto selected = f;
        f.coat = 0x244ace;
        check(ThumbnailDifference(read(f), exact).recoloured(), "recolour the designed coat");
        const auto restored = [&](const vector<uint8_t> &reference, const char *message) {
            const ThumbnailDifference diff(read(f), reference);
            if (!diff.matches(warp))
                std::fprintf(stderr, "%s %s: alpha %d, peak %d, total %d, over one %d\n",
                             narrow(d.key).c_str(), message, diff.alpha, diff.peak, diff.total, diff.aboveOne);
            check(diff.matches(warp), message);
        };
        f.coat.reset();
        check(f == selected, "restore the exact design and all saved dyes");
        restored(exact, "restore the designed coat");
        f.selectLook(nullptr);
        check(f == Finish{}, "the original has no custom settings");
        restored(original, "the original mesh returns intact");
        const int x = (d.index - 1) % 4 * thumb, y = (d.index - 1) / 4 * thumb;
        for (int j = 0; j < thumb; j++)
            std::memcpy(faces.data() + ((y + j) * across + x) * 4, exact.data() + j * thumb * 4, thumb * 4);
    }
    std::puts(warp ? "Coat restoration matched byte for byte on WARP" : "Every fixed-pose portrait repeated exactly over seven draws per state");
    const auto png = encode(faces.data(), across, down);
    const auto name = out + L"\\Looks.png";
    FILE *output = _wfopen(name.c_str(), L"wb");
    check(output && !png.empty(), "open the design test sheet");
    const auto written = std::fwrite(png.data(), 1, png.size(), output);
    check(std::fclose(output) == 0 && written == png.size(), "save the test sheet of all designs");
    SightArt art;
    GameSight s;
    int sights = 0;
    for (const auto &file : CatFile::all()) {
        auto pet = file.open();
        for (int shape = 0; shape < 5; shape++)
            for (bool right : {true, false}) {
                s.shape = GameSight::Kind(shape);
                s.right = right;
                auto page = art.picture(*studio, *pet, s, 2);
                check(page && page->size.wide == int(s.radius() * 4) && page->size.wide == page->size.high, "crosshair dimensions");
                const int side = page->size.wide;
                vector<uint8_t> px(size_t(side * side * 4));
                check(studio->read(*page, page->size, px.data(), side * 4), "read crosshair");
                const auto *center = px.data() + (side / 2 * side + side / 2) * 4;
                check(center[1] > 230 && center[2] < 110 && center[3] > 240, "center dot at game target");
                s.x = .23;
                s.opacity = 40;
                check(art.picture(*studio, *pet, s, 2) == page, "motion reuses the same texture");
                sights++;
            }
    }
    std::printf("%d crosshair renders read back\n", sights);
    constexpr int side = 264, columns = 5, rows = int(Dream::Apple) + 1;
    auto page = studio->canvas({side, side});
    check(bool(page), "dream canvas");
    vector<uint8_t> sheet(side * side * rows * columns * 4, 0);
    vector<uint8_t> px(side * side * 4);
    std::set<Dream> all;
    for (const auto *name : {L"Shadow", L"Biscuit", L"Ember", L"Clover", L"Jun", L"Bandit"}) {
        auto pet = CatFile::named(name)->open();
        Dreams dream(88);
        SCOutput f{};
        f.anchor = {side * .56, side * .79};
        f.clip = SCSleep;
        f.breath = 1;
        const SCDisplay screen{0, 0, side, side};
        SCPortrait p{};
        const auto step = [&](double now, double phase) {
            sc_model_portrait(pet->model, SCSleep, phase, -.55, 132, &p);
            dream.update(*pet, p, f, screen, 1, now, true);
        };
        step(0, 0);
        for (int round = 0; round < 4; round++) {
            const double start = dream.due();
            step(start, 0);
            check(dream.active(), "scheduled dream");
            const auto kind = *dream.kind();
            const int row = int(kind);
            all.insert(kind);
            for (int i = 0; i < columns; i++) {
                const double phases[] = {.103, .25, .48, .63, .9};
                step(mix(start, dream.until(), phases[i]), i / 5.);
                studio->clear(*page, {.19f, .17f, .25f, 1});
                check(studio->draw(*pet, p, *page, f.anchor.x, f.anchor.y), "draw sleeper");
                auto *pen = studio->pen();
                pen->SetTarget(page->page.get());
                pen->BeginDraw();
                dream.draw(*studio, {});
                const HRESULT result = pen->EndDraw();
                pen->SetTarget(nullptr);
                check(SUCCEEDED(result), "draw dream");
                check(studio->read(*page, page->size, px.data(), side * 4), "read back dream");
                int white = 0;
                for (int y = 0; y < side; y++) {
                    auto *to = sheet.data() + ((row * side + y) * columns * side + i * side) * 4;
                    std::memcpy(to, px.data() + y * side * 4, side * 4);
                    for (int x = 0; x < side; x++)
                        white += to[x * 4] > 230 && to[x * 4 + 1] > 230 && to[x * 4 + 2] > 230;
                }
                if (i > 0 && i < 4)
                    check(white > 130, "cloud visible");
            }
            step(dream.until() + .05, 0);
        }
    }
    check(all.size() == rows, "all dream subjects drawn");
    check(encode(out + L"\\dreams.png", sheet.data(), columns * side, rows * side), "write render sheet");
}
int wmain(int argc, wchar_t **argv) {
    try {
        if (argc == 3 && !std::wcscmp(argv[1], L"--turns")) {
            spinFrames(argv[2]);
            return 0;
        }
        tapChecks();
        cursorOnly();
        gameOptions();
        snipping();
        movies();
        if (argc > 1 && !std::wcscmp(argv[1], L"--routes")) {
            std::printf("PASS %d routing checks\n", checked);
            return 0;
        }
        riverside();
        if (argc > 1 && !std::wcscmp(argv[1], L"--riverside")) {
            std::printf("PASS %d Riverside and routing checks\n", checked);
            return 0;
        }
        loading();
        watchingDisplay();
        textCursors();
        comparisonLimits();
        tallTextCursors();
        designs();
        creatorDesigns();
        noseTaps();
        cues();
        costumesAndActions();
        setRules();
        crosshair();
        edgeTrips();
        naps();
        settledNaps();
        if (argc > 1 && !std::wcscmp(argv[1], L"--settings"))
            settings();
        else if (argc > 1 && !std::wcscmp(argv[1], L"--warp")) {
            if (argc != 3)
                throw std::runtime_error("use Features.exe --warp output-directory");
            render(argv[2], true);
        } else if (argc > 1)
            render(argv[1], false);
        std::printf("PASS %d feature checks\n", checked);
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED after %d checks: %s\n", checked, e.what());
        return 1;
    }
}
