#include "ProfileRoot.hpp"
#include "NewPets.hpp"
#include "Prefs.hpp"
#include "PetSupply.hpp"
#include <objbase.h>

namespace win {
namespace {
constexpr auto home = SHADOW_SETTINGS, apart = SHADOW_SETTINGS L"\\MakeWay",
               games = SHADOW_SETTINGS L"\\SightGames", following = SHADOW_SETTINGS L"\\FollowApps",
               drawingApps = SHADOW_SETTINGS L"\\DrawingApps.v1",
               rhythmApps = SHADOW_SETTINGS L"\\RhythmApps.v1",
               pound = SHADOW_SETTINGS L"\\Pets", grove = SHADOW_SETTINGS L"\\Grove.v1",
               hearts = SHADOW_SETTINGS L"\\FavoritePets.v1",
               looks = SHADOW_SETTINGS L"\\Lookbook.v1",
               gala = SHADOW_SETTINGS L"\\Gala.v1",
               outfits = SHADOW_SETTINGS L"\\MixedOutfits.v1";
std::optional<uint32_t> ask(const wstring &key, const wchar_t *name) {
    DWORD v = 0, size = sizeof v;
    if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_REG_DWORD, nullptr, &v, &size) != ERROR_SUCCESS)
        return {};
    return v;
}
DWORD read(const wchar_t *name, DWORD fallback) { return ask(home, name).value_or(fallback); }
wstring words(const wstring &key, const wchar_t *name, const wstring &fallback) {
    wchar_t s[letters::byteLimit + 1] = {};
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
// Keep large drawings in bounded pieces. A valid byte count is written
// last, so a partial save can never be mistaken for a shorter timeline.
constexpr DWORD faceBlock = 128 * 1024;
wstring blockName(DWORD offset) { return L"Creator.v3." + std::to_wstring(offset / faceBlock); }
CreatorRef readDrawing(const wstring &key) {
    const auto length = ask(key, L"Creator.v3.Bytes");
    if (!length || !*length || *length > (24u << 20)) return {};
    std::string data(*length, '\0');
    for (DWORD at = 0; at < *length; at += faceBlock) {
        const auto expected = std::min(faceBlock, *length - at);
        DWORD got = expected;
        if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), blockName(at).c_str(), RRF_RT_REG_BINARY, nullptr,
                         data.data() + at, &got) != ERROR_SUCCESS || got != expected) return {};
    }
    auto design = exchange::decodeCreator(data);
    return design->recipeVersion() >= 3 ? design : CreatorRef();
}
bool saveDrawing(const wstring &key, const std::string &data) {
    if (data.empty() || data.size() > (24u << 20)) return false;
    const DWORD n = DWORD(data.size());
    RegDeleteKeyValueW(HKEY_CURRENT_USER, key.c_str(), L"Creator.v3.Bytes");
    for (DWORD at = 0; at < n; at += faceBlock)
        if (RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), blockName(at).c_str(), REG_BINARY,
                            data.data() + at, std::min(faceBlock, n - at)) != ERROR_SUCCESS)
            return false;
    return RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), L"Creator.v3.Bytes", REG_DWORD, &n, sizeof n) == ERROR_SUCCESS;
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
    auto &groom = p.finish.groom;
    groom.head = int(one(L"Groom.Head", 5, 0));
    groom.tail = int(one(L"Groom.Tail", 5, 0));
    groom.pattern = int(one(L"Groom.Pattern", 7, 0));
    groom.fluff = int(one(L"Groom.Fluff", 101, 0));
    if (const auto v = ask(key, L"Groom.Pigment"); v && *v <= 0xffffff)
        groom.pigment = *v;
    p.finish.coat = dye(L"Coat"), p.finish.eyes = dye(L"Eyes"), p.finish.otherEye = dye(L"RightEye"), p.finish.beans = dye(L"Beans");
    for (size_t i = 0; i < FurColors::keys.size(); ++i) {
        const auto v = ask(key, (L"Fur." + wide(FurColors::keys[i])).c_str());
        if (v && *v <= 0xffffff)
            p.finish.regions[i] = *v;
    }
    for (size_t i = 0; i < BodyShape::keys.size(); ++i) {
        // Offset signed adjustments into a bounded, unsigned REG_DWORD.
        const auto v = ask(key, (L"Body." + wide(BodyShape::keys[i])).c_str());
        if (v && *v <= 200)
            p.finish.proportions[i] = int(*v) - 100;
    }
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
    if (const auto actor = ask(key, L"Movement"); actor && *actor < std::size(families))
        p.movement = SCSpecies(*actor);
    if (const auto fit = ask(key, L"ModelFit"); p.isMade() && fit && *fit <= SCBindSolid) {
        ModelFit f{SCBindMode(*fit), int(one(L"Turns", 4, 0)), ask(key, L"Scale").value_or(1000000) / 1e6, one(L"ZUp", 2, 0) != 0};
        if (f.valid())
            p.fit = f;
    }
    p.finish.lookKey = p.isMade() ? words(key, L"Design", {}) : wstring{};
    const bool missing = !p.finish.lookKey.empty() && !p.finish.design(p.base);
    if (missing)
        p.finish.lookKey.clear();
    const auto saved = words(key, L"Meme", {});
    const auto *style = costume(saved);
    bool setOK = saved.empty() || style;
    if (style)
        p.finish.wearMeme(style);
    for (size_t i = 0; i < std::size(pieceSlots); ++i) {
        const auto name = words(key, pieceSlots[i].preference, {});
        if (name.empty())
            continue;
        const auto *piece = costume(name);
        if (!saved.empty() || !piece || !p.finish.equip(int(i), piece))
            setOK = false;
    }
    if (!setOK)
        p.finish.wearMeme(nullptr);
    if (p.finish.hasSet()) {
        p.finish.ownMemeCoat = one(L"MyColors", 2, 0) != 0;
        p.finish.regularReaction = one(L"RegularReaction", 2, 0) != 0;
    }
    p.page = dye(L"Page");
    DWORD creatorSize = 0;
    if (!p.fit && ask(key, L"Creator.v3.Bytes")) {
        try { p.finish.creator = readDrawing(key); }
        catch (const std::exception &) { note("Ignoring invalid face artwork"); }
    } else if (!p.fit && RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Creator.v2", RRF_RT_REG_BINARY,
                               nullptr, nullptr, &creatorSize) == ERROR_SUCCESS && creatorSize && creatorSize <= (2u << 20)) {
        std::string data(creatorSize, '\0');
        if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Creator.v2", RRF_RT_REG_BINARY, nullptr,
                         data.data(), &creatorSize) == ERROR_SUCCESS && creatorSize == data.size()) {
            try { p.finish.creator = exchange::decodeCreator(data); }
            catch (const std::exception &) { note("Ignoring an invalid creator design"); }
        }
    }
    if (const auto speed = ask(key, L"Speed"))
        p.motion = Motion{*speed / 100., ask(key, L"Sensitivity").value_or(100) / 100., double(ask(key, L"SitAfter").value_or(15)),
                          double(ask(key, L"SleepAfter").value_or(60))};
    DWORD size = 0;
    if (!missing && setOK && (p.fit || !p.finish.plain()) && RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Face", RRF_RT_REG_BINARY, nullptr, nullptr, &size) == ERROR_SUCCESS &&
        size > 0 && size < 1u << 20) {
        p.face.resize(size);
        if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Face", RRF_RT_REG_BINARY, nullptr, p.face.data(), &size) != ERROR_SUCCESS)
            p.face.clear();
    }
    return p.clean(id);
}
void writeOutfit(const wstring &key, const Finish &f) {
    if (const auto *style = costume(f.meme))
        write(key, L"Meme", wstring(style->key));
    else
        for (size_t i = 0; i < f.pieces.size(); ++i)
            if (const auto *piece = costume(f.pieces[i]))
                write(key, pieceSlots[i].preference, wstring(piece->key));
    if (f.hasSet() && f.ownMemeCoat)
        write(key, L"MyColors", 1u);
    if (f.hasSet() && f.regularReaction)
        write(key, L"RegularReaction", 1u);
}
void writePortrait(const wstring &key, const Profile &p) {
    if ((p.fit || !p.finish.plain()) && !p.face.empty())
        RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), L"Face", REG_BINARY, p.face.data(), DWORD(p.face.size()));
}
void write(const wstring &key, const Profile &p) {
    const auto dye = [&](const wchar_t *name, const Finish::Dye &d) {
        if (d)
            write(key, name, *d);
    };
    write(key, L"Name", p.nickname); // also makes the key
    if (!p.fit && p.finish.creator) {
        const auto data = exchange::encodeCreator(p.finish.creator.get());
        const bool ok = p.finish.creator->recipeVersion() >= 3 ? saveDrawing(key, data)
            : RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), L"Creator.v2", REG_BINARY,
                              data.data(), DWORD(data.size())) == ERROR_SUCCESS;
        if (!ok)
            note("Could not save the creator design");
    }
    const auto &groom = p.finish.groom;
    if (groom.head) write(key, L"Groom.Head", uint32_t(groom.head));
    if (groom.tail) write(key, L"Groom.Tail", uint32_t(groom.tail));
    if (groom.pattern) write(key, L"Groom.Pattern", uint32_t(groom.pattern));
    if (groom.fluff) write(key, L"Groom.Fluff", uint32_t(groom.fluff));
    dye(L"Groom.Pigment", groom.pigment);
    dye(L"Coat", p.finish.coat), dye(L"Eyes", p.finish.eyes), dye(L"RightEye", p.finish.otherEye), dye(L"Beans", p.finish.beans);
    for (size_t i = 0; i < FurColors::keys.size(); ++i)
        dye((L"Fur." + wide(FurColors::keys[i])).c_str(), p.finish.regions[i]);
    for (size_t i = 0; i < BodyShape::keys.size(); ++i)
        if (int n = p.finish.proportions[i]; n && n >= -100 && n <= 100)
            write(key, (L"Body." + wide(BodyShape::keys[i])).c_str(), uint32_t(n + 100));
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
    writeOutfit(key, p.finish);
    if (p.isMade())
        write(key, L"Base", p.base), write(key, L"Made", uint32_t(p.made));
    if (p.motion)
        write(key, *p.motion);
    if (p.movement)
        write(key, L"Movement", uint32_t(*p.movement));
    if (p.fit) {
        write(key, L"ModelFit", uint32_t(p.fit->mode));
        write(key, L"Turns", uint32_t(p.fit->turns));
        write(key, L"Scale", uint32_t(std::lround(p.fit->scale * 1e6)));
        write(key, L"ZUp", uint32_t(p.fit->zUp));
    }
    writePortrait(key, p);
}

// Save just appearance and a title. Numbered slots keep user-written names
// (including separators and emoji) out of registry paths. Flip between two
// copies so an interrupted save leaves the previous shelf readable.
wstring shelfKey(const wstring &id, DWORD side) {
    return wstring(looks) + L"\\" + id + (side ? L"\\B" : L"\\A");
}
bool shelfID(const wstring &id) {
    return !id.empty() && id.size() < 128 && id.find_first_of(L"\\/") == wstring::npos;
}
std::optional<Lookbook::Shelf> readShelf(const wstring &id, DWORD side) {
    const auto key = shelfKey(id, side);
    const auto count = ask(key, L"Count");
    if (!count || *count > Lookbook::limit)
        return {};
    Lookbook::Shelf items;
    for (DWORD i = 0; i < *count; ++i) {
        const auto slot = key + L"\\" + std::to_wstring(i);
        const auto title = letters::clean(words(slot, L"Title", {}));
        const auto saved = profile(slot, id);
        const auto *file = CatFile::named(saved.base);
        if (title.empty() || !file || saved.base != file->name || saved.fit)
            return {};
        items.push_back({title, saved.base, saved.finish, saved.page});
    }
    return items;
}
void readLooks(Prefs &p) {
    for (const auto &id : within(looks)) {
        const auto *file = p.file(id);
        if (!shelfID(id) || !file || file->name != p.base(id))
            continue;
        const auto side = ask(wstring(looks) + L"\\" + id, L"Active");
        if (!side || *side > 1)
            continue;
        auto items = readShelf(id, *side);
        if (!items)
            items = readShelf(id, 1 - *side);
        if (items && !items->empty())
            p.lookbook.shelves[id] = std::move(*items);
    }
}
bool writeShelf(const wstring &id, const Lookbook::Shelf &items) {
    if (!shelfID(id) || items.size() > Lookbook::limit)
        return false;
    const auto parent = wstring(looks) + L"\\" + id;
    const DWORD side = ask(parent, L"Active").value_or(0) == 1 ? 0 : 1;
    const auto key = shelfKey(id, side);
    const auto status = RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
    if (status != ERROR_SUCCESS && status != ERROR_FILE_NOT_FOUND && status != ERROR_PATH_NOT_FOUND)
        return false;
    for (size_t i = 0; i < items.size(); ++i) {
        const auto slot = key + L"\\" + std::to_wstring(i);
        Profile saved;
        saved.base = items[i].body;
        saved.finish = items[i].finish;
        saved.page = items[i].page;
        write(slot, saved);
        write(slot, L"Title", items[i].title);
    }
    write(key, L"Count", uint32_t(items.size()));
    if (readShelf(id, side) != items)
        return false;
    write(parent, L"Active", uint32_t(side));
    return ask(parent, L"Active") == side;
}

// Old readers replace the edited pet's key. They can preserve its regular
// clothes and name but do not know the individual set pieces. Keep one
// versioned copy outside that key, using the same validated registry format.
wstring outfitKey(const wstring &id) { return wstring(outfits) + L"\\" + id; }
DWORD outfitMask(const Finish &f) {
    DWORD mask = 0;
    for (size_t i = 0; i < f.pieces.size(); ++i)
        if (f.pieces[i]) mask |= 1u << i;
    return mask;
}
void rememberOutfit(const wstring &id, const Profile &p) {
    const auto key = outfitKey(id);
    const auto deleted = RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
    if (deleted != ERROR_SUCCESS && deleted != ERROR_FILE_NOT_FOUND)
        return;
    const DWORD mask = outfitMask(p.finish);
    if (!mask || p.fit || p.finish.meme)
        return;
    write(key, p);
    // Commit last. A partial write must never become a replacement outfit.
    const auto saved = profile(key, id);
    if (saved == p && saved.face == p.face)
        write(key, L"Complete", mask);
}
void readOutfit(const wstring &key, const wstring &id, Profile &p) {
    const auto copy = outfitKey(id);
    const DWORD mask = ask(copy, L"Complete").value_or(0);
    if (!mask && !outfitMask(p.finish))
        return;
    auto prior = mask ? profile(copy, id) : Profile{};
    if (outfitMask(p.finish)) {
        // Opening a build 54 profile once protects it, even before an edit.
        if (mask != outfitMask(p.finish) || prior != p || prior.face != p.face)
            rememberOutfit(id, p);
        return;
    }
    const auto missing = [&](const wchar_t *name) {
        DWORD size = 0;
        return RegGetValueW(HKEY_CURRENT_USER, key.c_str(), name, RRF_RT_ANY, nullptr, nullptr, &size) == ERROR_FILE_NOT_FOUND;
    };
    const auto mixed = prior.finish;
    prior.finish.wearMeme(nullptr);
    // Only an independent edit (name, movement, greeting, pace or page)
    // explains a legacy rewrite. Removing just the pieces in 54 is deliberate.
    // A present but invalid slot is not an invitation to restore older data.
    if (outfitMask(mixed) == mask && !p.fit && !prior.fit && p.base == prior.base && p.made == prior.made &&
        p.finish == prior.finish && p != prior && !(p == Profile{}) && missing(L"Meme") && missing(L"ModelFit") &&
        std::all_of(std::begin(pieceSlots), std::end(pieceSlots), [&](const auto &s) { return missing(s.preference); })) {
        p.finish = mixed;
        writeOutfit(key, mixed);
        if (p.movement == prior.movement) {
            p.face = std::move(prior.face);
            if (p.face.empty())
                RegDeleteKeyValueW(HKEY_CURRENT_USER, key.c_str(), L"Face");
            else
                writePortrait(key, p);
        }
    }
    // Retire a discarded mix, or record the new baseline for another rollback.
    rememberOutfit(id, p);
}
// 0.4.2 rewrites an edited pet's whole key. Give it a compatible outfit
// and keep new pieces, movement guides and keyframes independently. The
// template and creation stamp prevent a recycled ID inheriting old edits.
wstring groveKey(const wstring &id) { return wstring(grove) + L"\\" + id; }
bool newSet(const Finish &f) {
    return f.meme >= SCFlourishScholar || std::any_of(f.pieces.begin(), f.pieces.end(),
                                                      [](int k) { return k >= SCFlourishScholar; });
}
Profile compatible(Profile p) {
    p.animations.reset();
    if (p.movement && *p.movement >= SCSpeciesSquirrel) p.movement.reset();
    if (newSet(p.finish)) {
        p.finish.wearMeme(nullptr);
        p.face.clear();
    }
    return p;
}
void saveGrove(const wstring &id, const Profile &p) {
    const auto key = groveKey(id);
    const auto removed = RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
    if (removed != ERROR_SUCCESS && removed != ERROR_FILE_NOT_FOUND) return;
    if (!p.animations && !newSet(p.finish) && (!p.movement || *p.movement < SCSpeciesSquirrel)) return;
    write(key, p);
    if (p.animations) {
        const auto bytes = encodeActions(p.animations);
        if (RegSetKeyValueW(HKEY_CURRENT_USER, key.c_str(), L"Animations", REG_BINARY,
                            bytes.data(), DWORD(bytes.size())) != ERROR_SUCCESS) return;
    }
    write(key, L"Complete", 1u);
}
void readGrove(const wstring &id, Profile &p) {
    const auto key = groveKey(id);
    if (ask(key, L"Complete") != 1) return;
    auto from = profile(key, id);
    if (from.base != p.base || from.made != p.made || bool(p.fit) != bool(from.fit)) return;
    if (!p.movement && from.movement && *from.movement >= SCSpeciesSquirrel) p.movement = from.movement;
    if (newSet(from.finish) && p.finish == compatible(from).finish) {
        p.finish = from.finish;
        if (p.movement == from.movement) p.face = std::move(from.face);
    }
    DWORD length = 0;
    if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Animations", RRF_RT_REG_BINARY, nullptr,
                     nullptr, &length) == ERROR_SUCCESS && length && length <= (5u << 20)) {
        std::string data(length, '\0');
        if (RegGetValueW(HKEY_CURRENT_USER, key.c_str(), L"Animations", RRF_RT_REG_BINARY,
                         nullptr, data.data(), &length) == ERROR_SUCCESS && length == data.size()) {
            try { p.animations = decodeActions(data); }
            catch (const std::exception &) { note("Ignoring an invalid saved animation"); }
        }
    }
}
// Older releases rewrite edited profiles, so keep just the new accessories
// separately and show ordinary empty slots there. A deliberate replacement
// on the older client wins for that slot without removing other Gala pieces.
wstring galaKey(const wstring &id) { return wstring(gala) + L"\\" + id; }
uint32_t galaMask(const Finish &f) {
    return (f.hat == Hat::fireworks || f.hat == Hat::sparkler ? 1u : 0u) |
           (f.clothes == Clothes::gala ? 2u : 0u) | (f.glasses == Eyewear::year ? 4u : 0u) |
           (f.back == Back::confetti || f.back == Back::firework ? 8u : 0u) |
           (f.charm == Charm::clock ? 16u : 0u);
}
void saveGala(const wstring &id, Profile &legacy) {
    auto &f = legacy.finish;
    const auto mask = galaMask(f);
    const auto key = galaKey(id);
    const auto removed = RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
    if (!mask || (removed != ERROR_SUCCESS && removed != ERROR_FILE_NOT_FOUND)) return;
    Profile keep;
    keep.base = legacy.base;
    keep.made = legacy.made;
    keep.fit = legacy.fit;
    auto &saved = keep.finish;
    if (mask & 1) saved.hat = f.hat, saved.hatDye = f.hatDye;
    if (mask & 2) saved.clothes = f.clothes, saved.clothDye = f.clothDye;
    if (mask & 4) saved.glasses = f.glasses, saved.glassDye = f.glassDye;
    if (mask & 8) saved.back = f.back, saved.backDye = f.backDye;
    if (mask & 16) saved.charm = f.charm;
    write(key, keep);
    const auto check = profile(key, id);
    if (check.finish != saved || check.base != keep.base || check.made != keep.made ||
        bool(check.fit) != bool(keep.fit)) return;
    write(key, L"Complete", mask);
    if (ask(key, L"Complete") != mask) return;
    if (mask & 1) f.hat = Hat::none, f.hatDye.reset();
    if (mask & 2) f.clothes = Clothes::none, f.clothDye.reset();
    if (mask & 4) f.glasses = Eyewear::none, f.glassDye.reset();
    if (mask & 8) f.back = Back::none, f.backDye.reset();
    if (mask & 16) f.charm = Charm::disc;
}
void readGala(const wstring &id, Profile &p) {
    const auto key = galaKey(id);
    const auto mask = ask(key, L"Complete").value_or(0);
    if (!mask || mask > 31) return;
    const auto keep = profile(key, id);
    const auto &saved = keep.finish;
    if (galaMask(saved) != mask || p.base != keep.base || p.made != keep.made ||
        bool(p.fit) != bool(keep.fit)) return;
    auto &f = p.finish;
    if ((mask & 1) && f.hat == Hat::none && !f.hatDye)
        f.hat = saved.hat, f.hatDye = saved.hatDye;
    if ((mask & 2) && f.clothes == Clothes::none && !f.clothDye)
        f.clothes = saved.clothes, f.clothDye = saved.clothDye;
    if ((mask & 4) && f.glasses == Eyewear::none && !f.glassDye)
        f.glasses = saved.glasses, f.glassDye = saved.glassDye;
    if ((mask & 8) && f.back == Back::none && !f.backDye)
        f.back = saved.back, f.backDye = saved.backDye;
    if ((mask & 16) && f.charm == Charm::disc)
        f.charm = saved.charm;
}

void forgetDeletedOutfits(const wchar_t *parent) {
    for (const auto &id : within(parent)) {
        HKEY pet{};
        const auto key = wstring(pound) + L"\\" + id;
        const auto status = RegOpenKeyExW(HKEY_CURRENT_USER, key.c_str(), 0, KEY_READ, &pet);
        if (status == ERROR_SUCCESS)
            RegCloseKey(pet);
        else if (status == ERROR_FILE_NOT_FOUND)
            RegDeleteTreeW(HKEY_CURRENT_USER, (wstring(parent) + L"\\" + id).c_str());
    }
}
/// What there is in the registry now, so that only what has changed is written again.
struct {
    bool known = false;
    Lookbook lookbook;
    std::map<wstring, Profile> pets;
    std::set<wstring> favorites;
    std::map<wstring, wstring> excluded, marked;
    FollowList followed;
    std::map<wstring, wstring> artApps;
    RhythmGames rhythm;
} kept;
} // namespace

Motion Motion::safe() const {
    const SCOptions o = sc_sanitize({sc_defaults().size, speed, sensitivity, sit});
    const double from = std::max(1., o.idleDelay);
    return {o.speed, o.sensitivity, from, std::clamp(std::isfinite(sleep) ? sleep : 60., soonest(from), latest)};
}
Profile Profile::clean(const wstring &id) const {
    Profile p = *this;
    p.nickname = letters::clean(p.nickname);
    if (p.nickname == id)
        p.nickname.clear();
    if (p.motion)
        p.motion = p.motion->safe();
    if (p.finish.hasSet()) {
        const auto &original = p.isMade() ? p.base : id;
        const auto *file = CatFile::named(original);
        if (!file || file->name != original || !p.finish.validSet(file->family)) {
            p.finish.wearMeme(nullptr);
            p.face.clear();
        }
    } else
        p.finish.wearMeme(nullptr);
    if (p.movement) {
        const auto *base = CatFile::named(p.isMade() ? p.base : id);
        if (size_t(*p.movement) >= std::size(families) || (base && *p.movement == base->family))
            p.movement.reset();
    }
    if (p.fit && (!p.fit->valid() || !p.isMade()))
        p.fit.reset();
    if (p.fit)
        p.finish = {};
    if (!p.finish.regions.valid())
        p.finish.regions = {};
    if (!p.finish.proportions.valid())
        p.finish.proportions = {};
    if (!p.finish.groom.valid())
        p.finish.groom = {};
    if (p.finish.plain() && !p.fit)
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
vector<wstring> Prefs::everyone(SCSpecies species) const {
    vector<wstring> ids;
    for (const auto *f : CatFile::kind(species))
        ids.push_back(f->name);
    for (auto &id : made())
        if (file(id)->family == species && available(id))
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
    const wstring stem = wstring(L"My ") + appearanceNoun(base(cat), speciesInfo(family()).noun);
    wstring name = stem;
    for (int n = 2; taken(name); n++)
        name = stem + L" " + std::to_wstring(n);
    return name;
}
void Prefs::remove(const wstring &id) {
    const Profile p = profile(id);
    if (!p.isMade())
        return;
    if (cat == id) choose(available(p.base) ? p.base : L"Shadow");
    if (restoreID == id) restoreID.clear();
    lookbook.shelves.erase(id);
    living.remove(id);
    favoritePets.erase(id);
    for (auto &last : lastPet)
        if (last == id)
            last = p.base;
    pets.erase(id);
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
        return name + L" · Custom " + appearanceNoun(base(id), speciesInfo(file(id) ? file(id)->family : SCSpeciesCat).noun);
    const auto *f = CatFile::named(id);
    if (f && f->name == id && *f->breed)
        return name + L" · " + f->breed;
    return name == id ? id : name + L" · " + id;
}
bool Prefs::available(const wstring &id) const {
    const auto *f = file(id);
    return f && f->name == base(id) && f->available();
}
wstring Prefs::libraryReason(const wstring &name) const {
    const auto *entry = PetSupply::shared().find(name);
    if (!entry || entry->included) return L"Included";
    if (base(cat) == name) return L"In use";
    if (living.needs(*this, name, now())) return L"Living Desktop";
    if (favoritePets.contains(name)) return L"Favorite";
    for (const auto &[id, p] : pets)
        if (p.isMade() && p.base == name) return L"Saved design";
    return {};
}
void Prefs::useInstalled(const wstring &name) {
    choose(!restoreID.empty() && base(restoreID) == name ? restoreID : name);
}
void Prefs::choose(const wstring &id) {
    if (const auto *f = file(id); f && f->name == base(id) && !f->available()) {
        restoreID = id;
        return;
    }
    living.swapPrimary(cat, id);
    cat = id;
    lastPet[family()] = cat;
    if (restoreID == cat) restoreID.clear();
}
void Prefs::chooseKind(SCSpecies next) {
    const auto some = everyone(next);
    if (next == family() || some.empty())
        return;
    const auto last = std::find(some.begin(), some.end(), lastPet[next]);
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
    p.pointerTheme.enabled = read(L"CursorOnly.v1", 0) == 1;
    if (const auto theme = read(L"PointerTheme.v1", 0); theme < std::size(PointerTheme::choices))
        p.pointerTheme.index = int(theme);
    if (const auto size = read(L"PointerSize.v1", 10); size >= 8 && size <= 14)
        p.pointerTheme.size = size;
    p.sound = read(L"Audio", 0);
    p.effectsVolume = std::min<DWORD>(read(L"EffectsVolume", 84), 100) / 100.;
#ifdef SHADOW_ROOM_PREVIEW
    // Offer paired practice on first launch only. A saved empty room is intentional.
    p.living.residents[0] = L"Biscuit";
#endif
    HKEY scores{};
    if (RegOpenKeyExW(HKEY_CURRENT_USER, home, 0, KEY_QUERY_VALUE, &scores) == ERROR_SUCCESS) {
        p.playRecords.load(scores);
        p.swatches.load(scores);
        p.living.load(scores);
        p.dot.decor.load(scores);
        RegCloseKey(scores);
    }
    p.playScene = int(std::min<DWORD>(4, read(L"PlayScene", 0)));
    auto &r = p.routines;
    r.idleTricks = read(L"Studio.IdleTricks", 0) == 1;
    r.favorite = int(read(L"Studio.Trick", SCTrickHighFive));
    r.minutes = int(read(L"Studio.Minutes", 25));
    r.every = int(read(L"Studio.Every", 0));
    r.sanitize();
    p.independentPlay = read(L"SoloPlay", 1);
    p.playInverted = read(L"PlayInverted", 0);
    p.tricks = read(L"Tricks", 1), p.typing = read(L"Typing", 1), p.music = read(L"Music", 1);
    const auto mode = read(L"DrawingMode", 0);
    p.drawing.mode = mode <= DWORD(DrawingMode::Off) ? DrawingMode(mode) : DrawingMode::Auto;
    p.power = read(L"Power", 1), p.gestures = read(L"Gestures", 1), p.told = read(L"Told", 0);
    const auto dye = [](const wchar_t *name) {
        const auto v = ask(home, name);
        return v ? DotStyle::Dye(*v & 0xffffff) : std::nullopt;
    };
    p.dot.outer = dye(L"DotOuter"), p.dot.outline = dye(L"DotOutline"), p.dot.inner = dye(L"DotInner");
    p.dot.diameter = std::clamp(double(read(L"DotSize", 9)), DotStyle::least, DotStyle::most);
    p.dot.innerPercent = std::clamp(double(read(L"DotInnerSize", 80)), DotStyle::leastInner, DotStyle::mostInner);
    p.dot.decor.shape = TipShape(std::min<DWORD>(read(L"DotShape", 0), DWORD(TipShape::Paw)));
    p.dot.decor.motion = TipMotion(std::min<DWORD>(read(L"DotMotion", 0), DWORD(TipMotion::Spin)));
    p.dot.arrows.length = std::clamp(double(read(L"ArrowLength", 24)), 20., 28.);
    p.dot.arrows.open = read(L"ArrowOpen", 0) != 0;
    p.dot.arrows.titleBars = read(L"TitleBarArrows", 1) != 0;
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
    s.roam.enabled = read(L"SpareRoam", 1);
    s.roam.windows = read(L"SpareWindows", 1);
    s.roam.play = read(L"SparePlay", 1);
    s.roam.wallpaper = read(L"SpareWallpaper", 1);
    s.roam.memes = read(L"SpareMemes", 1);
    s.roam.fullscreen = read(L"FullScreenRoam", 1);
    // The retired GamePointer and FollowCustom values carry no app
    // identity. Leave them untouched for rollback, never opt an app in.
    HKEY followKey{};
    if (RegOpenKeyExW(HKEY_CURRENT_USER, following, 0, KEY_READ, &followKey) == ERROR_SUCCESS) {
        for (DWORD i = 0; i < 1024; ++i) {
            wchar_t id[4097]{}, record[514]{};
            DWORD a = std::size(id), b = sizeof record - sizeof(wchar_t), kind = 0;
            const auto rc = RegEnumValueW(followKey, i, id, &a, nullptr, &kind,
                                          reinterpret_cast<BYTE *>(record), &b);
            if (rc == ERROR_NO_MORE_ITEMS)
                break;
            if (rc != ERROR_SUCCESS || kind != REG_SZ || !Program::validId(id) ||
                (record[0] != L'A' && record[0] != L'D') || record[1] != L'|')
                continue;
            p.follow(id, record + 2);
            p.followed.at(id).cursor = record[0] == L'D' ? GameMode::Dot : GameMode::Beside;
        }
        RegCloseKey(followKey);
    }
    s.enabled = read(L"SightEnabled", 0), s.right = read(L"SightRight", 0);
    const DWORD shape = read(L"SightShape", 0);
    s.shape = shape <= GameSight::Dot ? GameSight::Kind(shape) : GameSight::Pet;
    s.color = dye(L"SightColor");
    s.size = read(L"SightSize", 28), s.opacity = read(L"SightOpacity", 95);
    s.x = read(L"SightX", 500000) / 1e6, s.y = read(L"SightY", 500000) / 1e6;
    s.sanitize();
    p.cat = words(home, L"Cat", p.cat);
    for (auto family : families)
        p.lastPet[family] = words(home, speciesInfo(family).lastKey, speciesInfo(family).favorite);
    forgetDeletedOutfits(outfits);
    forgetDeletedOutfits(grove);
    forgetDeletedOutfits(gala);
    for (const auto &id : within(pound)) {
        const auto key = wstring(pound) + L"\\" + id;
        auto one = win::profile(key, id);
        readOutfit(key, id, one);
        readGrove(id, one);
        readGala(id, one);
        if (!(one == Profile{}))
            p.pets[id] = std::move(one);
    }
    readLooks(p);
    kept.lookbook = p.lookbook;
    for (const auto &e : PetSupply::shared().entries())
        if (ask(hearts, e.name.c_str()).value_or(0)) p.favoritePets.insert(e.name);
    kept.favorites = p.favoritePets;
    p.restoreID = words(home, L"RestorePet.v1", {});
    if (!p.restoreID.empty() && !PetSupply::shared().find(p.base(p.restoreID))) p.restoreID.clear();
    if (const auto *f = p.file(); !f || f->name != p.base(p.cat))
        p.cat = L"Shadow";
    else if (!f->available()) {
        p.restoreID = p.cat;
        p.cat = L"Shadow";
    }
    for (auto &resident : p.living.residents)
        if (resident == p.cat) resident.clear();
    p.living.resume(p, now(), p.modelDirectory);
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
    HKEY artKey{};
    if (RegOpenKeyExW(HKEY_CURRENT_USER, drawingApps, 0, KEY_READ, &artKey) == ERROR_SUCCESS) {
        for (DWORD i = 0; i < 1024 && p.drawing.extra.size() < DrawingTools::limit; ++i) {
            wchar_t id[4097]{}, label[502]{};
            DWORD a = std::size(id), b = sizeof label - sizeof(wchar_t), kind = 0;
            const auto rc = RegEnumValueW(artKey, i, id, &a, nullptr, &kind, reinterpret_cast<BYTE *>(label), &b);
            if (rc == ERROR_NO_MORE_ITEMS)
                break;
            if (rc == ERROR_SUCCESS && kind == REG_SZ && b % sizeof(wchar_t) == 0)
                p.drawing.add(id, label);
        }
        RegCloseKey(artKey);
    }
    kept.artApps = p.drawing.extra;
    HKEY beats{};
    if (RegOpenKeyExW(HKEY_CURRENT_USER, rhythmApps, 0, KEY_READ, &beats) == ERROR_SUCCESS) {
        for (DWORD i = 0; i < 1024 && p.rhythm.rules.size() < RhythmGames::limit; ++i) {
            wchar_t identity[4097]{}, value[508]{};
            DWORD a = std::size(identity), b = sizeof value, kind = 0;
            const auto rc = RegEnumValueW(beats, i, identity, &a, nullptr, &kind, reinterpret_cast<BYTE *>(value), &b);
            if (rc == ERROR_NO_MORE_ITEMS) break;
            if (rc != ERROR_SUCCESS || kind != REG_SZ || b < 2 || b % sizeof(wchar_t) ||
                value[b / sizeof(wchar_t) - 1] || !Program::validId(identity))
                continue;
            if (auto rule = GameTempo::parse(wstring(value, b / sizeof(wchar_t) - 1)))
                p.rhythm.rules.emplace(identity, *rule);
        }
        RegCloseKey(beats);
    }
    wchar_t musicRecord[4640]{};
    DWORD bytes = sizeof musicRecord;
    if (RegGetValueW(HKEY_CURRENT_USER, home, L"BeatPlayer.v1", RRF_RT_REG_SZ, nullptr, musicRecord,
                     &bytes) == ERROR_SUCCESS &&
        bytes >= sizeof(wchar_t) && bytes <= sizeof musicRecord && bytes % sizeof(wchar_t) == 0 &&
        !musicRecord[bytes / sizeof(wchar_t) - 1])
        p.rhythm.player = MusicPlayer::parse(wstring(musicRecord, bytes / sizeof(wchar_t) - 1));
    kept.rhythm = p.rhythm;
    kept.known = true, kept.pets = p.pets, kept.excluded = p.excluded, kept.marked = s.games;
    kept.followed = p.followed;
    return p;
}
void Prefs::save() const {
    write(L"Size", size), write(home, shared);
    write(L"Enabled", enabled), write(L"CatCursor", cursorOnly), write(L"Pin", pinned);
    write(L"CursorOnly.v1", pointerTheme.enabled);
    write(L"PointerTheme.v1", pointerTheme.index);
    write(L"PointerSize.v1", pointerTheme.size);
    write(L"FullScreenRoam", sight.roam.fullscreen);
    write(L"DrawingMode", DWORD(drawing.mode));
    if (!kept.known || kept.artApps != drawing.extra) {
        for (const auto &[id, name] : kept.artApps)
            if (!drawing.extra.contains(id))
                RegDeleteKeyValueW(HKEY_CURRENT_USER, drawingApps, id.c_str());
        for (const auto &[id, name] : drawing.extra)
            if (Program::validId(id))
                write(drawingApps, id.c_str(), name.substr(0, 500));
        kept.artApps = drawing.extra;
    }
    if (!kept.known || kept.rhythm != rhythm) {
        if (rhythm.player && rhythm.player->valid())
            write(home, L"BeatPlayer.v1", rhythm.player->record());
        else
            RegDeleteKeyValueW(HKEY_CURRENT_USER, home, L"BeatPlayer.v1");
        for (const auto &[id, rule] : kept.rhythm.rules)
            if (!rhythm.rules.contains(id))
                RegDeleteKeyValueW(HKEY_CURRENT_USER, rhythmApps, id.c_str());
        for (const auto &[id, rule] : rhythm.rules)
            if (Program::validId(id) && rule.valid())
                write(rhythmApps, id.c_str(), rule.record());
        kept.rhythm = rhythm;
    }
    if (!kept.known || kept.followed != followed) {
        for (const auto &[id, rule] : kept.followed)
            if (!followed.count(id))
                RegDeleteKeyValueW(HKEY_CURRENT_USER, following, id.c_str());
        for (const auto &[id, rule] : followed)
            if (Program::validId(id))
                write(following, id.c_str(),
                      (rule.cursor == GameMode::Dot ? L"D|" : L"A|") + rule.name.substr(0, 500));
        kept.followed = followed;
    }
    write(L"SpareRoam", sight.roam.enabled);
    write(L"SpareWindows", sight.roam.windows);
    write(L"SparePlay", sight.roam.play);
    write(L"SpareWallpaper", sight.roam.wallpaper);
    write(L"SpareMemes", sight.roam.memes);
    write(L"PlayScene", playScene);
    write(L"Studio.IdleTricks", routines.idleTricks);
    write(L"Studio.Trick", routines.favorite);
    write(L"Studio.Minutes", routines.minutes);
    write(L"Studio.Every", routines.every);
    for (const auto &[id, items] : lookbook.shelves)
        if (items != kept.lookbook.forPet(id) && writeShelf(id, items))
            kept.lookbook.shelves[id] = items;
    for (auto it = kept.lookbook.shelves.begin(); it != kept.lookbook.shelves.end();) {
        if (!lookbook.shelves.contains(it->first) && writeShelf(it->first, {})) {
            RegDeleteTreeW(HKEY_CURRENT_USER, (wstring(looks) + L"\\" + it->first).c_str());
            it = kept.lookbook.shelves.erase(it);
        } else
            ++it;
    }
    HKEY scores{};
    if (RegOpenKeyExW(HKEY_CURRENT_USER, home, 0, KEY_QUERY_VALUE | KEY_SET_VALUE, &scores) == ERROR_SUCCESS) {
        playRecords.save(scores);
        swatches.save(scores);
        living.save(scores);
        dot.decor.save(scores);
        RegCloseKey(scores);
    }
    write(L"SoloPlay", independentPlay);
    write(L"PlayInverted", playInverted);
    write(L"Audio", sound), write(L"Tricks", tricks), write(L"Typing", typing);
    write(L"Music", music), write(L"Power", power), write(L"Gestures", gestures), write(L"Told", told);
    write(home, L"Cat", cat);
    write(home, L"RestorePet.v1", restoreID);
    write(L"EffectsVolume", std::clamp(effectsVolume, 0., 1.) * 100);
    if (!kept.known || kept.favorites != favoritePets) {
        for (const auto &id : kept.favorites)
            if (!favoritePets.contains(id)) RegDeleteKeyValueW(HKEY_CURRENT_USER, hearts, id.c_str());
        for (const auto &id : favoritePets) write(hearts, id.c_str(), 1u);
        kept.favorites = favoritePets;
    }
    for (auto family : families)
        write(home, speciesInfo(family).lastKey, lastPet[family]);
    for (const auto &[name, dye] : {std::pair{L"DotOuter", dot.outer}, {L"DotOutline", dot.outline}, {L"DotInner", dot.inner}, {L"TextInk", dot.text.color}, {L"SightColor", sight.color}})
        dye ? write(home, name, *dye) : void(RegDeleteKeyValueW(HKEY_CURRENT_USER, home, name));
    write(L"TextCursor", dot.text.kind), write(L"TextHeight", dot.text.length()), write(L"TextWeight", dot.text.width() * 2);
    write(L"DotShape", int(dot.decor.shape)), write(L"DotMotion", int(dot.decor.motion));
    write(L"DotSize", dot.diameter), write(L"DotInnerSize", dot.innerPercent);
    write(L"ArrowLength", dot.arrows.span()), write(L"ArrowOpen", dot.arrows.open), write(L"TitleBarArrows", dot.arrows.titleBars);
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
        if (!pets.count(id)) {
            RegDeleteTreeW(HKEY_CURRENT_USER, outfitKey(id).c_str());
            RegDeleteTreeW(HKEY_CURRENT_USER, groveKey(id).c_str());
            RegDeleteTreeW(HKEY_CURRENT_USER, galaKey(id).c_str());
            RegDeleteTreeW(HKEY_CURRENT_USER, (wstring(pound) + L"\\" + id).c_str());
        }
    for (const auto &[id, p] : pets) {
        const auto was = kept.pets.find(id);
        if (kept.known && was != kept.pets.end() && was->second == p && was->second.face == p.face)
            continue;
        const wstring key = wstring(pound) + L"\\" + id;
        RegDeleteTreeW(HKEY_CURRENT_USER, key.c_str());
        Profile regular = p;
        saveGala(id, regular);
        const auto legacy = compatible(regular);
        write(key, legacy);
        saveGrove(id, regular);
        if (outfitMask(legacy.finish)) {
            // Snapshot the values as stored. For example, a free-form pace
            // is persisted to hundredths, even when the draft has more digits.
            rememberOutfit(id, win::profile(key, id));
        } else if (was != kept.pets.end() && outfitMask(was->second.finish))
            RegDeleteTreeW(HKEY_CURRENT_USER, outfitKey(id).c_str());
    }
    kept.known = true, kept.pets = pets, kept.excluded = excluded;
}
} // namespace win
