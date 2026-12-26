#include "Prefs.hpp"
#include <objbase.h>

namespace win {
namespace {
constexpr auto home = L"Software\\ShadowCat\\Companion", apart = L"Software\\ShadowCat\\Companion\\MakeWay",
               games = L"Software\\ShadowCat\\Companion\\SightGames",
               pound = L"Software\\ShadowCat\\Companion\\Pets";
std::optional<uint32_t> ask(const wstring &key, const wchar_t *name) {
    DWORD v = 0, size = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_DWORD, nullptr, &v, &size) != ERROR_SUCCESS)
        return {};
    return v;
}
DWORD read(const wchar_t *name, DWORD fallback) { return ask(home, name).value_or(fallback); }
wstring words(const wstring &key, const wchar_t *name, const wstring &fallback) {
    wchar_t s[80] = {};
    DWORD size = sizeof s;
    return RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_SZ, nullptr, s, &size) == ERROR_SUCCESS ? wstring(s) : fallback;
}
void write(const wstring &key, const wchar_t *name, uint32_t v) {
    const DWORD d = v;
    RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_DWORD, &d, sizeof d);
}
void write(const wchar_t *name, double v) { write(home, name, uint32_t(std::max(0l, std::lround(v)))); }
void write(const wstring &key, const wchar_t *name, const wstring &v) {
    RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), name, REG_SZ, v.c_str(), DWORD((v.size() + 1) * sizeof(wchar_t)));
}
void write(const wstring &key, const Motion &m) {
    write(key, L"Speed", uint32_t(std::lround(m.speed * 100)));
    write(key, L"Sensitivity", uint32_t(std::lround(m.sensitivity * 100)));
    write(key, L"SitAfter", uint32_t(std::lround(m.sit)));
    write(key, L"SleepAfter", uint32_t(std::lround(m.sleep)));
}
/// Every key there is under this one.
vector<wstring> within(const wchar_t *key) {
    vector<wstring> all;
    HKEY k{};
    if (RegOpenKeyExW(HKEY_CURRENT_USER, key, 0, KEY_READ, &k) != ERROR_SUCCESS)
        return all;
    for (DWORD i = 0; i < 200; i++) {
        wchar_t name[256] = {};
        DWORD n = 256;
        if (RegEnumKeyExW(k, i, name, &n, nullptr, nullptr, nullptr, nullptr) != ERROR_SUCCESS)
            break;
        all.push_back(name);
    }
    RegCloseKey(k);
    return all;
}
Profile profile(const wstring &key, const wstring &id) {
    Profile p;
    const auto dye = [&](const wchar_t *name) -> Finish::Dye {
        const auto v = ask(key, name);
        return v ? Finish::Dye(*v & 0xffffff) : std::nullopt;
    };
    const auto one = [&](const wchar_t *name, uint32_t many, uint32_t fallback) {
        const uint32_t v = ask(key, name).value_or(fallback);
        return v < many ? v : fallback;
    };
    p.nickname = words(key, L"Name", {});
    p.finish.coat = dye(L"Coat"), p.finish.eyes = dye(L"Eyes"), p.finish.otherEye = dye(L"RightEye"), p.finish.beans = dye(L"Beans");
    p.finish.wear = Wear(one(L"Wear", std::size(racks::wears), 0)), p.finish.pattern = Pattern(one(L"Pattern", std::size(racks::patterns), uint32_t(Pattern::edge)));
    p.finish.charm = Charm(one(L"Tag", std::size(racks::charms), 0)), p.finish.fabric = dye(L"Fabric").value_or(Finish::red);
    // By their names, as another version may have them in another order.
    const auto piece = [&](const wchar_t *name, const auto &all) {
        const wstring said = words(key, name, {});
        const auto found = std::find_if(std::begin(all), std::end(all), [&](const racks::Piece &p) { return said == p.name; });
        return found == std::end(all) ? 0u : uint32_t(found - std::begin(all));
    };
    p.finish.hat = Hat(piece(L"Hat", racks::hats)), p.finish.hatDye = dye(L"HatColor");
    p.finish.clothes = Clothes(piece(L"Clothes", racks::clothes)), p.finish.clothDye = dye(L"ClothesColor");
    p.finish.glasses = Eyewear(piece(L"Glasses", racks::glasses)), p.finish.glassDye = dye(L"GlassesColor");
    p.finish.back = Back(piece(L"Back", racks::backs)), p.finish.backDye = dye(L"BackColor");
    p.finish.ears = Finish::Ears(one(L"Ears", 4, 0)), p.finish.tail = Finish::Tail(one(L"Tail", 4, 0)), p.finish.face = Finish::Face(one(L"Head", 3, 0));
    p.finish.marks = Finish::Marks(one(L"Markings", 4, 0)), p.finish.markDye = dye(L"MarkingsColor");
    p.finish.glint = Finish::Glint(one(L"Glint", 4, 0)), p.finish.tip = Finish::TailInk(one(L"TailInk", 4, 0));
    p.finish.glintColor = dye(L"GlintColor"), p.finish.tipColor = dye(L"TipColor");
    p.favorite = Greeting(one(L"DoubleClick", uint32_t(Greeting::Show) + 1, 0));
    if (p.favorite == Greeting::Run)
        p.favorite = Greeting::Surprise;
    p.base = words(key, L"Base", {}), p.made = ask(key, L"Made").value_or(0);
    p.finish.lookKey = p.isMade() ? words(key, L"Design", {}) : wstring{};
    const bool missing = !p.finish.lookKey.empty() && !p.finish.design(p.base);
    if (missing)
        p.finish.lookKey.clear();
    const auto saved = words(key, L"Meme", {});
    const auto *style = costume(saved);
    if (style) {
        p.finish.wearMeme(style);
        p.finish.ownMemeCoat = one(L"MyColors", 2, 0) != 0;
        p.finish.regularReaction = one(L"RegularReaction", 2, 0) != 0;
    }
    p.page = dye(L"Page");
    if (const auto speed = ask(key, L"Speed"))
        p.motion = Motion{*speed / 100., ask(key, L"Sensitivity").value_or(100) / 100., double(ask(key, L"SitAfter").value_or(15)),
                          double(ask(key, L"SleepAfter").value_or(60))};
    DWORD size = 0;
    if (!missing && (saved.empty() || style) && !p.finish.plain() && RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Face", RRF_RT_REG_BINARY, nullptr, nullptr, &size) == ERROR_SUCCESS &&
        size > 0 && size < 1u << 20) {
        p.face.resize(size);
        if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Face", RRF_RT_REG_BINARY, nullptr, p.face.data(), &size) != ERROR_SUCCESS)
            p.face.clear();
    }
    return p.clean(id);
}
void write(const wstring &key, const Profile &p) {
    const auto dye = [&](const wchar_t *name, const Finish::Dye &d) {
        if (d)
            write(key, name, *d);
    };
    write(key, L"Name", p.nickname); // also makes the key
    dye(L"Coat", p.finish.coat), dye(L"Eyes", p.finish.eyes), dye(L"RightEye", p.finish.otherEye), dye(L"Beans", p.finish.beans);
    if (p.isMade() && p.finish.design(p.base))
        write(key, L"Design", p.finish.lookKey);
    dye(L"Page", p.page);
    write(key, L"Wear", uint32_t(p.finish.wear)), write(key, L"Pattern", uint32_t(p.finish.pattern));
    write(key, L"Tag", uint32_t(p.finish.charm)), write(key, L"Fabric", p.finish.fabric);
    // Most of them have none of this.
    const auto some = [&](const wchar_t *name, uint32_t v) {
        if (v)
            write(key, name, v);
    };
    const auto piece = [&](const wchar_t *name, const auto &all, auto worn, const wchar_t *colour, const Finish::Dye &d) {
        if (size_t(worn) > 0)
            write(key, name, wstring(all[size_t(worn)].name));
        dye(colour, d);
    };
    piece(L"Hat", racks::hats, p.finish.hat, L"HatColor", p.finish.hatDye);
    piece(L"Clothes", racks::clothes, p.finish.clothes, L"ClothesColor", p.finish.clothDye);
    piece(L"Glasses", racks::glasses, p.finish.glasses, L"GlassesColor", p.finish.glassDye);
    piece(L"Back", racks::backs, p.finish.back, L"BackColor", p.finish.backDye);
    some(L"Ears", p.finish.ears), some(L"Tail", p.finish.tail), some(L"Head", p.finish.face);
    some(L"Markings", p.finish.marks), dye(L"MarkingsColor", p.finish.markDye);
    some(L"Glint", p.finish.glint), some(L"TailInk", p.finish.tip);
    dye(L"GlintColor", p.finish.glintColor), dye(L"TipColor", p.finish.tipColor);
    some(L"DoubleClick", uint32_t(p.favorite));
    if (const auto *style = costume(p.finish.meme)) {
        write(key, L"Meme", wstring(style->key));
        some(L"MyColors", p.finish.ownMemeCoat);
        some(L"RegularReaction", p.finish.regularReaction);
    }
    if (p.isMade())
        write(key, L"Base", p.base), write(key, L"Made", uint32_t(p.made));
    if (p.motion)
        write(key, *p.motion);
    if (!p.finish.plain() && !p.face.empty())
        RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), L"Face", REG_BINARY, p.face.data(), DWORD(p.face.size()));
}
/// What there is in the registry now, so that only what has changed is written again.
struct {
    bool known = false;
    std::map<wstring, Profile> pets;
    std::map<wstring, wstring> excluded, marked;
} kept;
} // namespace

Motion Motion::safe() const {
    const SCOptions o = sc_sanitize({sc_defaults().size, speed, sensitivity, sit});
    const double from = std::max(1., o.idleDelay);
    return {o.speed, o.sensitivity, from, std::clamp(std::isfinite(sleep) ? sleep : 60., soonest(from), latest)};
}
Profile Profile::clean(const wstring &id) const {
    Profile p = *this;
    for (auto &c : p.nickname)
        if (iswcntrl(c))
            c = L' ';
    const auto first = p.nickname.find_first_not_of(L" \t\x00a0"), last = p.nickname.find_last_not_of(L" \t\x00a0");
    p.nickname = first == wstring::npos ? L"" : p.nickname.substr(first, last - first + 1);
    if (p.nickname.size() > longest)
        p.nickname.resize(IS_HIGH_SURROGATE(p.nickname[longest - 1]) ? longest - 1 : longest); // never half a letter
    if (p.nickname == id)
        p.nickname.clear();
    if (p.motion)
        p.motion = p.motion->safe();
    if (p.finish.meme) {
        const auto &original = p.isMade() ? p.base : id;
        const auto *file = CatFile::named(original);
        if (!file || file->name != original || !costume(p.finish.meme, file->dog)) {
            p.finish.wearMeme(nullptr);
            p.face.clear();
        }
    } else
        p.finish.wearMeme(nullptr);
    if (p.finish.plain())
        p.face.clear();
    return p;
}

const Profile &Prefs::profile(const wstring &id) const {
    static const Profile none;
    const auto i = pets.find(id);
    return i == pets.end() ? none : i->second;
}
void Prefs::keep(const wstring &id, const Profile &p) {
    const Profile c = p.clean(id);
    if (c == Profile{})
        pets.erase(id);
    else
        pets[id] = c;
}
const wstring &Prefs::base(const wstring &id) const {
    const auto &p = profile(id);
    return p.isMade() ? p.base : id;
}
vector<wstring> Prefs::made() const {
    vector<std::pair<uint64_t, wstring>> all;
    for (const auto &[id, p] : pets)
        if (const auto *f = p.isMade() ? CatFile::named(p.base) : nullptr; f && f->name == p.base)
            all.push_back({p.made, id});
    std::sort(all.begin(), all.end());
    vector<wstring> ids;
    for (const auto &one : all)
        ids.push_back(one.second);
    return ids;
}
vector<wstring> Prefs::everyone(bool dogs) const {
    vector<wstring> ids;
    for (const auto *f : CatFile::kind(dogs))
        ids.push_back(f->name);
    for (auto &id : made())
        if (file(id)->dog == dogs)
            ids.push_back(std::move(id));
    return ids;
}
wstring Prefs::newId() {
    GUID g{};
    wchar_t t[40] = {};
    CoCreateGuid(&g);
    StringFromGUID2(g, t, 40);
    return L"custom-" + wstring(t + 1, 36);
}
wstring Prefs::newName() const {
    const auto all = made();
    const auto taken = [&](const wstring &name) { return std::any_of(all.begin(), all.end(), [&](const wstring &id) { return called(id) == name; }); };
    const wstring stem = isDog() ? L"My dog" : L"My cat";
    wstring name = stem;
    for (int n = 2; taken(name); n++)
        name = stem + L" " + std::to_wstring(n);
    return name;
}
void Prefs::remove(const wstring &id) {
    const Profile p = profile(id);
    if (!p.isMade())
        return;
    if (cat == id)
        choose(p.base);
    if (lastCat == id)
        lastCat = p.base;
    if (lastDog == id)
        lastDog = p.base;
    pets.erase(id);
}
bool Prefs::isDog() const {
    const auto *f = file();
    return f && f->dog;
}
wstring Prefs::called(const wstring &id) const {
    const auto &n = profile(id).nickname;
    return n.empty() ? base(id) : n;
}
wstring Prefs::label(const wstring &id) const {
    const wstring name = called(id);
    if (const auto *d = profile(id).finish.design(profile(id).base))
        return name + L" · " + d->title;
    if (profile(id).isMade())
        return name + (file(id) && file(id)->dog ? L" · Custom dog" : L" · Custom cat");
    const auto *f = CatFile::named(id);
    if (f && f->name == id && *f->breed)
        return name + L" · " + f->breed;
    return name == id ? id : name + L" · " + id;
}
void Prefs::choose(const wstring &id) {
    cat = id;
    (isDog() ? lastDog : lastCat) = id;
}
void Prefs::chooseKind(bool dogs) {
    const auto some = everyone(dogs);
    if (dogs == isDog() || some.empty())
        return;
    const auto last = std::find(some.begin(), some.end(), dogs ? lastDog : lastCat);
    choose(last == some.end() ? some.front() : *last);
}
void Prefs::motion(const Motion &m) {
    if (const auto i = pets.find(cat); i != pets.end() && i->second.motion)
        i->second.motion = m.safe();
    else
        shared = m.safe();
}
void Prefs::resetMotion() {
    size = sc_defaults().size;
    if (!profile().motion) {
        shared = {};
        return;
    }
    Profile p = profile();
    p.motion.reset();
    keep(cat, p);
}

Prefs Prefs::load() {
    Prefs p;
    const auto d = sc_defaults();
    p.size = sc_sanitize({double(read(L"Size", DWORD(d.size))), 1, 1, 1}).size;
    // He used to sit down after a second, and to sleep soon after. Whoever had chosen to wait
    // longer than that still does.
    const DWORD before = read(L"Delay", 0);
    p.shared = Motion{read(L"Speed", 100) / 100., read(L"Sensitivity", 100) / 100., double(read(L"SitAfter", before > d.idleDelay ? before : 15)),
                      double(read(L"SleepAfter", 60))}.safe();
    p.enabled = read(L"Enabled", 1), p.cursorOnly = read(L"CatCursor", 1), p.pinned = read(L"Pin", 0);
    p.games = read(L"Games", 1), p.sound = read(L"Audio", 0);
    p.tricks = read(L"Tricks", 1), p.typing = read(L"Typing", 1), p.music = read(L"Music", 1);
    p.power = read(L"Power", 1), p.gestures = read(L"Gestures", 1), p.told = read(L"Told", 0);
    const auto dye = [](const wchar_t *name) {
        const auto v = ask(home, name);
        return v ? DotStyle::Dye(*v & 0xffffff) : std::nullopt;
    };
    p.dot.outer = dye(L"DotOuter"), p.dot.outline = dye(L"DotOutline"), p.dot.inner = dye(L"DotInner");
    p.dot.diameter = std::clamp(double(read(L"DotSize", 9)), DotStyle::least, DotStyle::most);
    p.dot.innerPercent = std::clamp(double(read(L"DotInnerSize", 80)), DotStyle::leastInner, DotStyle::mostInner);
    const DWORD style = read(L"TextCursor", 0);
    p.dot.text.kind = style <= TextPointer::Ring ? TextPointer::Kind(style) : TextPointer::Dot;
    p.dot.text.color = dye(L"TextInk");
    p.dot.text.height = std::clamp(double(read(L"TextHeight", 20)), 14., 32.);
    p.dot.text.weight = std::clamp(read(L"TextWeight", 3) * .5, 1., 3.);
    auto &edges = p.edges;
    edges.enabled = read(L"EdgePlay", 1), edges.bottom = read(L"EdgeBottom", 1);
    edges.game = EdgeHabits::Game(std::min<DWORD>(read(L"EdgeGame", 0), EdgeHabits::Both));
    const auto greeting = read(L"EdgeGreeting", 0);
    edges.greeting = greeting <= DWORD(Greeting::Show) ? Greeting(greeting) : Greeting::Surprise;
    edges.delay = std::clamp(read(L"EdgeDelay", 700) / 1000., .35, 2.5);
    edges.zoom.frequency = ZoomSettings::Frequency(std::min<DWORD>(read(L"ZoomChance", 2), ZoomSettings::Often));
    edges.zoom.length = ZoomSettings::Duration(std::min<DWORD>(read(L"ZoomLength", 0), ZoomSettings::Long));
    edges.zoom.end = Landing(std::min<DWORD>(read(L"ZoomLanding", 0), DWORD(Landing::Bounce)));
    edges.zoom.spare = read(L"ZoomSpare", 1);
    auto &s = p.sight;
    s.enabled = read(L"SightEnabled", 0), s.right = read(L"SightRight", 0);
    const DWORD shape = read(L"SightShape", 0);
    s.shape = shape <= GameSight::Dot ? GameSight::Kind(shape) : GameSight::Pet;
    s.color = dye(L"SightColor");
    s.size = read(L"SightSize", 28), s.opacity = read(L"SightOpacity", 95);
    s.x = read(L"SightX", 500000) / 1e6, s.y = read(L"SightY", 500000) / 1e6;
    s.sanitize();
    p.cat = words(home, L"Cat", p.cat), p.lastCat = words(home, L"LastCat", p.lastCat), p.lastDog = words(home, L"LastDog", p.lastDog);
    for (const auto &id : within(pound))
        if (const auto one = win::profile(wstring(pound) + L"\\" + id, id); !(one == Profile{}))
            p.pets[id] = one;
    const auto apps = [](const wchar_t *path, std::map<wstring, wstring> &out) {
        HKEY key{};
        if (RegOpenKeyExW(HKEY_CURRENT_USER, path, 0, KEY_READ, &key) != ERROR_SUCCESS)
            return;
        for (DWORD i = 0; i < 200; i++) {
            wchar_t exe[300] = {}, title[300] = {};
            DWORD a = 300, b = sizeof title - sizeof(wchar_t), kind = 0;
            if (RegEnumValueW(key, i, exe, &a, nullptr, &kind, reinterpret_cast<BYTE *>(title), &b) != ERROR_SUCCESS)
                break;
            if (kind == REG_SZ)
                out[exe] = title;
        }
        RegCloseKey(key);
    };
    apps(apart, p.excluded);
    apps(win::games, s.games);
    kept.known = true, kept.pets = p.pets, kept.excluded = p.excluded, kept.marked = s.games;
    return p;
}
void Prefs::save() const {
    write(L"Size", size), write(home, shared);
    write(L"Enabled", enabled), write(L"CatCursor", cursorOnly), write(L"Pin", pinned);
    write(L"Games", games), write(L"Audio", sound), write(L"Tricks", tricks), write(L"Typing", typing);
    write(L"Music", music), write(L"Power", power), write(L"Gestures", gestures), write(L"Told", told);
    write(home, L"Cat", cat), write(home, L"LastCat", lastCat), write(home, L"LastDog", lastDog);
    for (const auto &[name, dye] : {std::pair{L"DotOuter", dot.outer}, {L"DotOutline", dot.outline}, {L"DotInner", dot.inner}, {L"TextInk", dot.text.color}, {L"SightColor", sight.color}})
        dye ? write(home, name, *dye) : void(RegDeleteKeyValueW(HKEY_CURRENT_USER, home, name));
    write(L"TextCursor", dot.text.kind), write(L"TextHeight", dot.text.length()), write(L"TextWeight", dot.text.width() * 2);
    write(L"DotSize", dot.diameter), write(L"DotInnerSize", dot.innerPercent);
    write(L"EdgePlay", edges.enabled), write(L"EdgeBottom", edges.bottom), write(L"EdgeGame", edges.game);
    write(L"EdgeGreeting", int(edges.greeting)), write(L"EdgeDelay", edges.wait() * 1000);
    write(L"ZoomChance", edges.zoom.frequency), write(L"ZoomLength", edges.zoom.length);
    write(L"ZoomLanding", int(edges.zoom.end)), write(L"ZoomSpare", edges.zoom.spare);
    write(L"SightEnabled", sight.enabled), write(L"SightRight", sight.right), write(L"SightShape", sight.shape);
    write(L"SightSize", sight.size), write(L"SightOpacity", sight.opacity);
    write(L"SightX", sight.x * 1e6), write(L"SightY", sight.y * 1e6);
    if (!kept.known || kept.marked != sight.games) {
        RegDeleteTreeW(HKEY_CURRENT_USER, win::games);
        for (const auto &[exe, title] : sight.games)
            write(win::games, exe.c_str(), title);
        kept.marked = sight.games;
    }
    if (!kept.known || kept.excluded != excluded) {
        RegDeleteTreeW(HKEY_CURRENT_USER, apart);
        for (const auto &[exe, title] : excluded)
            write(apart, exe.c_str(), title);
    }
    for (const auto &[id, was] : kept.pets)
        if (!pets.count(id))
            RegDeleteTreeW(HKEY_CURRENT_USER, (wstring(pound) + L"\\" + id).c_str());
    for (const auto &[id, p] : pets) {
        const auto was = kept.pets.find(id);
        if (kept.known && was != kept.pets.end() && was->second == p && was->second.face == p.face)
            continue;
        const wstring key = wstring(pound) + L"\\" + id;
        RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
        write(key, p);
    }
    kept.known = true, kept.pets = pets, kept.excluded = excluded;
}
} // namespace win
