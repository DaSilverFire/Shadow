#include "PetFiles.hpp"
#include "PetJson.hpp"
#include "CreatorCodec.hpp"
#include <charconv>
#include <filesystem>
#include <wincrypt.h>

namespace win::exchange {
namespace {
constexpr const char *greetings[] = {"Surprise", "Wave", "Hop", "Nuzzle", "Play", "Run", "Sneeze", "Catch", "Kiss", "Show"};
constexpr const char *fits[] = {"auto", "named", "solid"};
constexpr const char *ears[] = {"Original", "Short", "Tall", "Tilted"};
constexpr const char *tails[] = {"Original", "Slim", "Plume", "Brush"};
constexpr const char *faces[] = {"Original", "Round", "Narrow"};
constexpr const char *marks[] = {"Original", "Socks", "Blaze", "Spots"};
constexpr const char *tip[] = {"Original", "Tip", "Rings", "Fade"};
constexpr const char *glints[] = {"Original", "Shine", "Star", "Heart"};

template <size_t n> int named(const Json &v, const char *const (&names)[n]) {
    const string text = word(v);
    const auto it = std::find(std::begin(names), std::end(names), text);
    require(it != std::end(names), profile);
    return int(it - names);
}
template <size_t n> int piece(const Json &v, const racks::Piece (&names)[n]) {
    const string text = word(v);
    for (size_t i = 0; i < n; ++i)
        if (narrow(names[i].name) == text)
            return int(i);
    throw std::runtime_error(profile);
}
Finish::Dye dye(const Json &obj, const char *key) {
    if (has(obj, key))
        return uint32_t(integer(obj.at(key), 0xffffff));
    return {};
}
uint32_t hex(const Json &v) {
    auto h = word(v, 7);
    if (h.starts_with('#'))
        h.erase(0, 1);
    unsigned color = 0;
    auto end = h.data() + h.size();
    const auto parsed = std::from_chars(h.data(), end, color, 16);
    require(h.size() == 6 && parsed.ec == std::errc{} && parsed.ptr == end, profile);
    return color;
}

Finish finishFrom(const Json &j) {
    Finish f;
    if (has(j, "creator")) f.creator = creatorFrom(j.at("creator"));
    f.wear = Wear(integer(j.at("wear"), int(std::size(racks::wears) - 1)));
    f.pattern = Pattern(integer(j.at("pattern"), int(std::size(racks::patterns) - 1)));
    f.charm = Charm(integer(j.at("charm"), int(std::size(racks::charms) - 1)));
    f.fabric = integer(j.at("fabric"), 0xffffff);
    f.coat = dye(j, "coat");
    f.eyes = dye(j, "eyes");
    f.otherEye = dye(j, "otherEye");
    f.beans = dye(j, "beans");
    if (has(j, "groom")) {
        const auto &g = j.at("groom");
        require(g.is_object(), profile);
        const auto read = [&](const char *key, int limit) {
            return g.contains(key) ? integer(g.at(key), limit) : 0;
        };
        f.groom.head = read("head", 4);
        f.groom.tail = read("tail", 4);
        f.groom.pattern = read("pattern", 6);
        f.groom.fluff = read("fluff", 100);
        if (g.contains("pigment"))
            f.groom.pigment = uint32_t(integer(g.at("pigment"), 0xffffff));
    }
    if (has(j, "regions")) {
        const auto &areas = j.at("regions");
        require(areas.is_object(), profile);
        for (size_t i = 0; i < FurColors::keys.size(); ++i)
            f.regions[i] = dye(areas, FurColors::keys[i]);
    }
    if (has(j, "proportions")) {
        const auto &body = j.at("proportions");
        require(body.is_object(), profile);
        for (size_t i = 0; i < BodyShape::keys.size(); ++i) {
            const auto *key = BodyShape::keys[i];
            if (!body.contains(key))
                continue;
            const double n = numberOf(body.at(key));
            require(n >= -100 && n <= 100 && n == std::floor(n), profile);
            f.proportions[i] = int(n);
        }
    }
    f.tipColor = dye(j, "tipColor");
    f.glintColor = dye(j, "glintColor");
    if (has(j, "lookKey"))
        f.lookKey = wide(word(j.at("lookKey")).c_str());
    // The action is never read from the file. Accept exactly one representation
    // and require a real, named piece in every supplied slot.
    if (j.contains("setPieces")) {
        const auto &items = j.at("setPieces");
        require(!j.contains("memeKey") && items.is_object() && !items.empty() && items.size() <= std::size(pieceSlots), profile);
        for (auto it = items.begin(); it != items.end(); ++it) {
            const auto slot = std::find_if(std::begin(pieceSlots), std::end(pieceSlots),
                                           [&](const PieceSlot &s) { return it.key() == s.key; });
            const auto *style = costume(wide(word(it.value(), 32).c_str()));
            require(slot != std::end(pieceSlots) && style && f.equip(int(slot - pieceSlots), style), profile);
        }
    } else if (has(j, "memeKey")) {
        const auto key = wide(word(j.at("memeKey")).c_str());
        const auto *m = costume(key);
        require(m != nullptr, profile);
        f.wearMeme(m);
    }
    if (f.hasSet()) {
        f.ownMemeCoat = j.value("keepMemeCoat", false);
        f.regularReaction = j.value("useRegularReaction", false);
    }
    if (has(j, "paintedTail"))
        f.tip = Finish::TailInk(named(j.at("paintedTail"), tip));
    if (has(j, "eyeLight"))
        f.glint = Finish::Glint(named(j.at("eyeLight"), glints));
    if (has(j, "additions")) {
        const auto &w = j.at("additions");
        f.hat = Hat(piece(w.at("hat"), racks::hats));
        f.clothes = Clothes(piece(w.at("clothes"), racks::clothes));
        f.ears = Finish::Ears(named(w.at("ears"), ears));
        f.tail = Finish::Tail(named(w.at("tail"), tails));
        f.face = Finish::Face(named(w.at("face"), faces));
        f.marks = Finish::Marks(named(w.at("mark"), marks));
        if (has(w, "spectacles"))
            f.glasses = Eyewear(piece(w.at("spectacles"), racks::glasses));
        if (has(w, "pack"))
            f.back = Back(piece(w.at("pack"), racks::backs));
        f.hatDye = dye(w, "hatTint");
        f.clothDye = dye(w, "clothTint");
        f.markDye = dye(w, "markTint");
        f.glassDye = dye(w, "eyeTint");
        f.backDye = dye(w, "backTint");
    }
    return f;
}

Json appearance(const Finish &f) {
    Json j = {{"wear", int(f.wear)}, {"pattern", int(f.pattern)}, {"charm", int(f.charm)}, {"fabric", f.fabric}};
    if (f.creator) j["creator"] = creatorJSON(f.creator.get());
    if (f.coat) j["coat"] = *f.coat;
    if (f.eyes) j["eyes"] = *f.eyes;
    if (f.otherEye) j["otherEye"] = *f.otherEye;
    if (f.beans) j["beans"] = *f.beans;
    require(f.regions.valid() && f.proportions.valid(), profile);
    require(f.groom.valid(), profile);
    if (f.groom.head) j["groom"]["head"] = f.groom.head;
    if (f.groom.tail) j["groom"]["tail"] = f.groom.tail;
    if (f.groom.pattern) j["groom"]["pattern"] = f.groom.pattern;
    if (f.groom.fluff) j["groom"]["fluff"] = f.groom.fluff;
    if (f.groom.pigment) j["groom"]["pigment"] = *f.groom.pigment;
    for (size_t i = 0; i < FurColors::keys.size(); ++i)
        if (f.regions[i])
            j["regions"][FurColors::keys[i]] = *f.regions[i];
    for (size_t i = 0; i < BodyShape::keys.size(); ++i)
        if (f.proportions[i])
            j["proportions"][BodyShape::keys[i]] = f.proportions[i];
    if (f.tipColor) j["tipColor"] = *f.tipColor;
    if (f.glintColor) j["glintColor"] = *f.glintColor;
    if (f.tip) j["paintedTail"] = tip[f.tip];
    if (f.glint) j["eyeLight"] = glints[f.glint];
    if (!f.lookKey.empty()) j["lookKey"] = narrow(f.lookKey);
    if (const auto *m = costume(f.meme))
        j["memeKey"] = narrow(m->key);
    else if (f.hasSet()) {
        Json items = Json::object();
        for (size_t i = 0; i < f.pieces.size(); ++i)
            if (const auto *style = costume(f.pieces[i]))
                items[pieceSlots[i].key] = narrow(style->key);
        j["setPieces"] = std::move(items);
    }
    if (f.hasSet()) {
        if (f.ownMemeCoat) j["keepMemeCoat"] = true;
        if (f.regularReaction) j["useRegularReaction"] = true;
    }
    if (f.hat != Hat::none || f.clothes != Clothes::none || f.glasses != Eyewear::none || f.back != Back::none ||
        f.ears || f.tail || f.face || f.marks || f.hatDye || f.clothDye || f.markDye || f.glassDye || f.backDye) {
        Json w = {{"hat", narrow(racks::hats[size_t(f.hat)].name)}, {"clothes", narrow(racks::clothes[size_t(f.clothes)].name)},
                  {"ears", ears[f.ears]}, {"tail", tails[f.tail]}, {"face", faces[f.face]}, {"mark", marks[f.marks]}};
        if (f.glasses != Eyewear::none) w["spectacles"] = narrow(racks::glasses[size_t(f.glasses)].name);
        if (f.back != Back::none) w["pack"] = narrow(racks::backs[size_t(f.back)].name);
        if (f.hatDye) w["hatTint"] = *f.hatDye;
        if (f.clothDye) w["clothTint"] = *f.clothDye;
        if (f.markDye) w["markTint"] = *f.markDye;
        if (f.glassDye) w["eyeTint"] = *f.glassDye;
        if (f.backDye) w["backTint"] = *f.backDye;
        j["additions"] = std::move(w);
    }
    return j;
}

template <class T> string base64(const vector<T> &a) {
    static_assert(std::is_trivially_copyable_v<T>);
    const size_t n = a.size() * sizeof(T);
    require(n && n <= limit, large);
    DWORD len = DWORD((n + 2) / 3 * 4 + 1);
    string text(len, '\0');
    require(CryptBinaryToStringA(reinterpret_cast<const BYTE *>(a.data()), DWORD(n), CRYPT_STRING_BASE64 | CRYPT_STRING_NOCRLF, text.data(), &len), storage);
    text.resize(len);
    return text;
}
template <class T> vector<T> bytes(const Json &v, size_t maximum) {
    static_assert(std::is_trivially_copyable_v<T>);
    const auto &text = v.get_ref<const string &>();
    require(!text.empty() && text.size() % 4 == 0 && text.size() <= limit);
    const size_t padding = text.ends_with("==") ? 2 : text.back() == '=' ? 1 : 0;
    const size_t n = text.size() / 4 * 3 - padding;
    require(n && n % sizeof(T) == 0 && n / sizeof(T) <= maximum, large);
    for (size_t i = 0; i < text.size() - padding; ++i) {
        const char c = text[i];
        require((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '+' || c == '/');
    }
    DWORD length = DWORD(n);
    vector<T> result(n / sizeof(T));
    require(CryptStringToBinaryA(text.data(), DWORD(text.size()), CRYPT_STRING_BASE64, reinterpret_cast<BYTE *>(result.data()), &length, nullptr, nullptr) && length == n);
    return result;
}

static_assert(sizeof(SCVertex) == 40 && sizeof(std::array<float, 2>) == 8);
MeshRef rawMesh(const Json &j) {
    auto data = std::make_shared<PetMesh>();
    data->vertices = bytes<SCVertex>(j.at("vertices"), PetMesh::maxVertices);
    data->triangles = bytes<uint32_t>(j.at("triangles"), PetMesh::maxIndices);
    if (has(j, "maps")) {
        const auto &m = j.at("maps");
        data->uv = bytes<std::array<float, 2>>(m.at("uv"), data->vertices.size());
        require(list(m, "images").size() <= 16 && list(m, "sections").size() <= 128, texture);
        size_t budget = PetMesh::maxPixels;
        for (const auto &img : list(m, "images")) {
            const auto w = integer(img.at("width"), 1024), h = integer(img.at("height"), 1024);
            require(w && h && size_t(w * h) <= budget, texture);
            budget -= w * h;
            data->images.push_back({w, h, bytes<uint8_t>(img.at("rgba"), w * h * 4)});
        }
        for (const auto &s : list(m, "sections"))
            data->sections.push_back({uint32_t(integer(s.at("first"))), uint32_t(integer(s.at("count"))), field(s, "image", -1),
                                      s.value("clampU", false), s.value("clampV", false)});
    }
    data->validate();
    return data;
}

Json meshData(const PetMesh &data) {
    Json j = {{"vertices", base64(data.vertices)}, {"triangles", base64(data.triangles)}};
    if (!data.uv.empty()) {
        auto &m = j["maps"];
        m["uv"] = base64(data.uv);
        auto &images = m["images"] = Json::array();
        for (const auto &img : data.images)
            images.push_back({{"width", img.width}, {"height", img.height}, {"rgba", base64(img.rgba)}});
        auto &sections = m["sections"] = Json::array();
        for (const auto &s : data.sections) {
            Json row = {{"first", s.first}, {"count", s.count}, {"clampU", s.clampU}, {"clampV", s.clampV}};
            if (s.image >= 0)
                row["image"] = s.image;
            sections.push_back(std::move(row));
        }
    }
    return j;
}

wstring extension(const wstring &path) {
    auto ext = std::filesystem::path(path).extension().wstring();
    for (auto &c : ext)
        c = wchar_t(std::towlower(c));
    return ext;
}
} // namespace

string encodeMesh(const PetMesh &m) { return meshData(m).dump(); }
MeshRef decodeMesh(const string &data) { return rawMesh(parse(data)); }
SCSpecies species(const string &name) {
    for (auto f : families)
        if (name == narrow(speciesInfo(f).noun))
            return f;
    throw std::runtime_error("Choose a movement from the 14 families listed in --pet-guide.");
}

PetDraft read(const wstring &path, SCSpecies starting, std::optional<SCSpecies> overrideMovement, bool geometryOnly) {
    try {
        const auto ext = extension(path);
        require((!geometryOnly && ext == L".shadowpet") || ext == L".glb" || ext == L".obj", format);
        const auto data = readBytes(path);
        PetDraft result;
        auto &p = result.profile;
        if (ext == L".shadowpet") {
            const auto j = parse(data);
            require(j.at("format") == "shadow.pet", format);
            const int version = integer(j.at("version"));
            require(version >= 1 && version <= 4, "This pet uses a different format version.");
            const bool creator = has(j, "finish") && j.at("finish").contains("creator");
            const bool art = creator && j.at("finish").at("creator").contains("expressions");
            const bool detail = creator && j.at("finish").at("creator").contains("detail");
            require(version == (detail ? 4 : art ? 3 : creator ? 2 : 1),
                    "Use version 4 for details, 3 for face artwork, 2 for Workshop edits or 1 for ordinary pets.");
            if (creator)
                require(has(j.at("finish"), "creator") && !has(j, "mesh") && !has(j, "fit"),
                        "Creator designs require a built-in pet.");
            // Refuse unsupported preview designs before trying their template or
            // attachments. Falling back to the template loses the saved design.
            if (has(j, "finish")) {
                const auto &finish = j.at("finish");
                require(!has(finish, "mascot") && !has(finish, "anthro"),
                        "This version of Shadow does not support this preview design. "
                        "Open it in the preview that created it. Your file is unchanged.");
            }
            const auto &name = j.at("name");
            require(name.is_string(), profile);
            auto label = name.get<string>();
            require(label.size() <= letters::byteLimit, profile);
            std::replace(label.begin(), label.end(), '\0', ' ');
            p.nickname = wide(label.c_str());
            p.base = wide(word(j.at("template")).c_str());
            if (has(j, "movement")) p.movement = species(word(j.at("movement")));
            if (has(j, "animations")) p.animations = decodeActions(j.at("animations").dump());
            p.page = dye(j, "accent");
            if (has(j, "greeting")) p.favorite = Greeting(named(j.at("greeting"), greetings));
            if (has(j, "motion")) {
                const auto &m = j.at("motion");
                p.motion = Motion{numberOf(m.at("speed")), numberOf(m.at("sensitivity")),
                                  numberOf(m.at("delay")), numberOf(m.at("napAfter"))}.safe();
            }
            if (has(j, "finish")) p.finish = finishFrom(j.at("finish"));
            if (has(j, "coat")) p.finish.coat = hex(j.at("coat"));
            if (has(j, "eyes")) p.finish.eyes = hex(j.at("eyes"));
            if (has(j, "beans")) p.finish.beans = hex(j.at("beans"));
            require(has(j, "fit") == has(j, "mesh"), profile);
            if (has(j, "mesh")) {
                if (has(j, "finish"))
                    require(!has(j.at("finish"), "regions") && !has(j.at("finish"), "proportions") &&
                            !has(j.at("finish"), "groom"), profile);
                const auto &f = j.at("fit");
                p.fit = ModelFit{SCBindMode(named(f.at("mode"), fits)), integer(f.at("turns"), 3),
                                 numberOf(f.at("scale")), f.at("zUp").get<bool>()};
                require(p.fit->valid(), rig);
                require(p.finish == Finish{}, profile);
                result.mesh = rawMesh(j.at("mesh"));
            }
        } else {
            p.base = speciesInfo(starting).favorite;
            if (const auto *body = CatFile::named(p.base); !body || !body->available())
                p.base = canine(starting) ? L"Koda" : L"Shadow";
            p.movement = starting;
            p.nickname = std::filesystem::path(path).stem().wstring();
            result.mesh = ext == L".glb" ? readGlb(data, geometryOnly ? nullptr : &p.animations) : readObj(data);
            p.fit = ModelFit{result.mesh->named ? SCBindNamed : SCBindAuto};
        }
        if (overrideMovement)
            p.movement = *overrideMovement;
        const auto *file = CatFile::named(p.base);
        require(file && file->name == p.base &&
                (p.finish.lookKey.empty() || p.finish.design(p.base)) &&
                p.finish.validSet(file->family), profile);
        p = p.clean({});
        if (p.nickname.empty())
            p.nickname = p.base;
        return complete(std::move(result));
    } catch (const Json::exception &) {
        throw std::runtime_error(profile);
    }
}

// A clip-only GLB acts on a copy of the pet the user was looking at
// when they chose the file. The validated tracks never replace its mesh.
PetDraft importPet(const wstring &path, const Prefs &prefs, bool geometryOnly) {
    try {
        return read(path,prefs.family(),{},geometryOnly);
    } catch (const ClipOnly &only) {
        PetDraft copy;
        auto &p = copy.profile;
        p = prefs.profile();
        p.base = prefs.base(prefs.cat);
        p.nickname = prefs.newName();
        p.made = 0;
        if (p.fit) copy.mesh = stored(prefs.cat,prefs.modelDirectory);
        PoseBook book;
        if (p.animations) book.takes = *p.animations;
        book.append(*only.actions);
        p.animations = checkedActions(std::move(book.takes));
        return complete(std::move(copy));
    }
}

PetDraft complete(PetDraft result) {
    const auto &p = result.profile;
    const auto *file = CatFile::named(p.base);
    require(file && file->name == p.base && p.finish.validSet(file->family), profile);
    const auto base = file->open();
    if (!base && !file->available()) throw MissingBody(std::move(result));
    if (p.finish.creator) {
        require(base && !p.fit && !result.mesh, badCreator);
        validatePaint(p.finish.creator.get(), base->model);
    }
    result.pet = customized(base, p, result.mesh);
    return result;
}

// Explicit allow-list. Desktop settings, path, timestamps, face thumbnail
// and the registry/library identifier never enter the exchange format.
void write(const wstring &path, const Profile &p, const MeshRef &mesh, bool replace) {
    require(extension(path) == L".shadowpet", format);
    const auto *f = CatFile::named(p.base);
    require(f && f->name == p.base && bool(p.fit) == bool(mesh) && p.finish.validSet(f->family) &&
                (!mesh || p.finish == Finish{}), profile);
    const auto movement = p.movement.value_or(f->family);
    require(size_t(movement) < std::size(families), profile);
    const auto name = letters::clean(p.nickname);
    const int version = p.finish.creator->recipeVersion();
    Json j = {{"format", "shadow.pet"}, {"version", version}, {"name", narrow(name.empty() ? p.base : name)},
              {"template", narrow(p.base)}, {"movement", narrow(speciesInfo(movement).noun)}};
    if (p.animations) j["animations"] = parse(encodeActions(p.animations));
    if (p.finish != Finish{})
        j["finish"] = appearance(p.finish);
    if (p.page)
        j["accent"] = *p.page;
    if (p.favorite != Greeting::Surprise)
        j["greeting"] = greetings[int(p.favorite)];
    if (p.motion) {
        const auto v = p.motion->safe();
        j["motion"] = {{"speed", v.speed}, {"sensitivity", v.sensitivity}, {"delay", v.sit}, {"napAfter", v.sleep}};
    }
    if (mesh) {
        require(p.fit->valid() && p.finish == Finish{}, profile);
        const auto &v = *p.fit;
        j["fit"] = {{"mode", fits[int(v.mode)]}, {"turns", v.turns}, {"scale", v.scale}, {"zUp", v.zUp}};
        j["mesh"] = meshData(*mesh);
    }
    // Pretty printing hundreds of thousands of points can exceed the
    // portable size limit even when the compact drawing is well within it.
    const auto output = j.dump(version >= 3 && p.finish.creator->expressions.points() > 12000 ? -1 : 2);
    saveBytes(path, output.data(), output.size(), replace);
}

string guide() {
    string text = "Create a local .shadowpet file as UTF-8 JSON. The template controls appearance and movement controls behavior.\n"
                  R"({"format":"shadow.pet","version":1,"name":"Fig","template":"Clover","movement":"fox","coat":"C78449","eyes":"4B795E","beans":"EEAA99"})" "\n\n";
    for (auto family : families) {
        text += "- " + narrow(speciesInfo(family).noun) + " — ";
        bool first = true;
        for (auto &record : CatFile::all()) {
            if (record.family != family) continue;
            const auto *item = &record;
            if (!first) text += ", ";
            text += narrow(item->name) + (item->available() ? "" : " (download)");
            first = false;
        }
        text += "\n";
    }
    text += "\nNames can have up to 18 characters. Colors take six RGB digits.\n"
                  R"(For a custom pace, include all four values, for example "motion":{"speed":1.05,"sensitivity":1.2,"delay":15,"napAfter":60}.)"
                  " Delay and napAfter count seconds since the last pointer movement.\n"
                  "To add surface paint, facial adjustments or modular accessories, open a built-in template in Customize. "
                  "Choose Colors > Paint markings, Shape > Face studio or Outfit > Make an accessory. "
                  "Choose 3D & drawn for independent eyes, nose and mouth. Draw Rest and let missing actions animate automatically. "
                  "Face > Details adjusts each eye and ear, brows, lashes, fur and hair. In Accessories choose Paint or Motion. "
                  "Use version 4 for a nonempty finish.creator.detail on a built-in pet. Left is the pet's left. "
                  "Eye shapes and pupils use 3D eyes. Decals stay with their accessory slot. Saved palettes stay on this PC.\n"
                  "Without detail, files with finish.creator.expressions use version 3. Keep hidden frames when changing styles. "
                  "Other nonempty finish.creator designs use version 2. "
                  "Preserve the template, 16-digit topology and triangle coordinates of every painted point. "
                  "Use version 1 for ordinary designs and imported meshes. Keep each result under 24 MiB.\n"
                  "In Customize > Outfit, choose Pieces to mix accessories. Only a complete set unlocks its reaction. "
                  "Use one lowercase key per slot for your template family. Omit empty slots. "
                  "Changing movement families suspends the pieces. Free Roam acts are independent.\n"
                  R"({"format":"shadow.pet","version":1,"name":"Pep","template":"Shadow","movement":"cat","finish":{"wear":0,"pattern":0,"charm":0,"fabric":15222864,"setPieces":{"head":"cheer","clothes":"bongo"}}})" "\n"
                  "For Happy Claps, change the clothes key from bongo to cheer.\n";
    for (const auto &style : costumes) {
        text += "- " + narrow(speciesInfo(style.family).noun) + " / " + narrow(style.key) + " — " + narrow(style.title) + " — ";
        bool first = true;
        for (int i = SCSetHead; i <= SCSetNeck; ++i)
            if (const auto *piece = sc_set_piece_name(style.kind, i)) {
                if (!first) text += ", ";
                text += string(pieceSlots[i].key) + " (" + piece + ")";
                first = false;
            }
        text += "\n";
    }
    text += "\nUse 0.4.3 or later for animations. Choose Pets > Pet library to add a missing body. "
            "All movement choices work offline. Customize > Animate > Import clips accepts a local .glb or .shadowpet.\n"
            R"({"format":"shadow.pet","version":1,"name":"Wave","template":"Shadow","animations":[{"name":"Hello","slot":"idle","frames":[{"at":0,"values":{}},{"at":0.4,"values":{"pawL":0.85,"tilt":0.32},"curve":"smooth"},{"at":1,"values":{}}]}]})" "\n"
            "Use 2 to 181 ordered poses from 0 through 1 per take, up to 64 takes and 4096 keys in all. "
            "Choose smooth, linear or hold for the curve. Strength ranges from 0 to 1. Use a slot only once. "
            "Omit slot for a spare take.\nChannel keys from -1 to 1\n";
    for (const auto &lane : lanes) text += string(lane.key) + " ";
    text += "\n\nAction slots\n";
    for (int clip = 0; clip < SCClipCount; ++clip) text += string(sc_clip(clip).key) + " ";
    return text + "\n\nStart from an exported pet for clothing. For models use a self-contained GLB 2.0 or colored OBJ "
                  "in a standing pose facing +Z with +Y up. Use up to 160,000 vertices, 240,000 triangles and 24 MB.\n"
                  "Run this executable with --check-pet FILE --out NEW_FOLDER to create Preview.png and Pet.shadowpet. "
                  "Use --check-clips FILE --out NEW_FOLDER to test just the animation. The first assigned take also produces Motion.png. "
                  "Review each pose before importing. In Pets choose Import, preview the draft and press Create.\n";
}
} // namespace win::exchange
