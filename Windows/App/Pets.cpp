#include "Pets.hpp"
#include "PetSupply.hpp"
#include <future>

namespace win {
namespace {
struct Breed {
    const wchar_t *name, *breed;
    double brow;
};
// Labels from PetSpecies.swift and the round menu crop from CatRenderer.swift.
constexpr Breed breeds[] = {
    {L"Biscuit", L"Corgi", .64},          {L"Bruno", L"Pit bull", .553},
    {L"Frankie", L"Dachshund", .482},     {L"Koda", L"Husky", .64},
    {L"Pepper", L"Spotted puppy", .526},      {L"Sunny", L"Golden retriever", .526},
    {L"Atlas", L"Maine Coon", .64},      {L"Chai", L"Bengal", .64},
    {L"Dumpling", L"Scottish Fold", .526}, {L"Miso", L"Ragdoll", .64},
    {L"Domino", L"Tuxedo", .64},         {L"Latte", L"Siamese", .64},
    {L"Mango", L"Orange tabby", .64},    {L"Mochi", L"White longhair", .64},
    {L"Pebble", L"Blue shorthair", .64}, {L"Poppy", L"Calico", .64},
    {L"Yuzu", L"Shiba Inu", .64}, {L"Ranger", L"German shepherd", .64},
    {L"Fifi", L"Poodle", .61}, {L"Bean", L"Pug", .553},
    {L"Dash", L"Dalmatian", .526},
    {L"Pretzel", L"Long-haired dachshund", .482}, {L"Schnitzel", L"Wire-haired dachshund", .482},
    {L"Flynn", L"Whippet", .543}, {L"Onyx", L"Doberman", .543},
    {L"Skye", L"Australian shepherd", .543}, {L"Kodiak", L"Newfoundland", .543},
    {L"Brook", L"River otter", .512}, {L"Kelp", L"Small-clawed otter", .512}, {L"Skipper", L"Sea otter", .512},
    {L"Noodle", L"Sable ferret", .512}, {L"Pearl", L"Dark-eyed white ferret", .512}, {L"Churro", L"Cinnamon ferret", .512},
    {L"Ember", L"Red fox", .64}, {L"Cinder", L"Silver fox", .64},
    {L"Dune", L"Fennec fox", .64}, {L"Frost", L"Arctic fox", .64},
    {L"Clover", L"Cinnamon rabbit", .64}, {L"Maple", L"Lop rabbit", .526},
    {L"Cloud", L"Snow rabbit", .64}, {L"Button", L"Dutch rabbit", .64},
    {L"Sage", L"Gray fox", .64}, {L"Rowan", L"Cross fox", .64},
    {L"Radar", L"Bat-eared fox", .64}, {L"Birch", L"Marble fox", .64},
    {L"Pip", L"Netherland dwarf", .64}, {L"Thistle", L"Lionhead", .64},
    {L"Freckles", L"English Spot", .64}, {L"Truffle", L"Harlequin", .64},
    {L"Jun", L"Himalayan red panda", .593}, {L"Saffron", L"Chinese red panda", .593}, {L"Cedar", L"Golden red panda", .593},
    {L"Bandit", L"Gray raccoon", .555}, {L"Nutmeg", L"Cinnamon raccoon", .555}, {L"Ash", L"Charcoal raccoon", .555},
    {L"Moss", L"Silver mackerel tabby", .64},
    {L"Pesto", L"Turkish Van", .64},
    {L"Copper", L"Beagle", .56},
    {L"Brie", L"Rough collie", .64},
    {L"Comet", L"Platinum fox", .64},
    {L"Auburn", L"Swift fox", .64},
    {L"Velvet", L"Castor rex", .64},
    {L"Olive", L"Himalayan rabbit", .64},
    {L"Russet", L"Deep red panda", .64},
    {L"Sorrel", L"Pale red panda", .64},
    {L"Marsh", L"Blond raccoon", .51},
    {L"Dusk", L"Black raccoon", .51},
    {L"Reed", L"Smooth-coated otter", .51},
    {L"Ripple", L"Spotted-necked otter", .51},
    {L"Taffy", L"Champagne ferret", .51},
    {L"Smudge", L"Black sable mitt ferret", .51},
    {L"Hazel", L"Red squirrel", .64},
    {L"Pecan", L"Eastern gray squirrel", .64},
    {L"Soot", L"Black squirrel", .64},
    {L"Stripe", L"Striped skunk", .56},
    {L"Petal", L"Spotted skunk", .56},
    {L"Mallow", L"Hooded skunk", .56},
    {L"Nibbles", L"Golden hamster", .51},
    {L"Sesame", L"Winter white hamster", .51},
    {L"Boba", L"Panda hamster", .51},
    {L"Crumble", L"Tricolor guinea pig", .51},
    {L"Fudge", L"Abyssinian guinea pig", .51},
    {L"Wisp", L"Silkie guinea pig", .51},
    {L"Timber", L"Gray wolf", .64},
    {L"Tundra", L"Arctic wolf", .64},
    {L"Nova", L"Black wolf", .64},
    {L"Honey", L"Brown bear", .56},
    {L"Bjorn", L"Polar bear", .56},
    {L"Berry", L"American black bear", .56},
    {L"Dahlia", L"Smoke calico", .64},
    {L"Toast", L"Flame point", .64},
    {L"Scout", L"Border collie", .64},
    {L"Dottie", L"Lemon beagle", .64},
    {L"Flint", L"Smoky pearl fox", .64},
    {L"Cocoa", L"Chocolate Dutch", .64},
    {L"Chili", L"Cinnamon red panda", .64},
    {L"Bramble", L"Silver raccoon", .64},
    {L"Puddle", L"Golden river otter", .64},
    {L"Mint", L"Silver mitt ferret", .64},
    {L"Briar", L"Mahogany squirrel", .64},
    {L"Plum", L"Lavender skunk", .64},
    {L"Chips", L"Cinnamon banded hamster", .64},
    {L"Toffee", L"Chocolate tricolor", .64},
    {L"Luna", L"Blue gray wolf", .64},
    {L"Orson", L"Spectacled bear", .64},
    {L"Sola", L"Tiger", .64},
    {L"Lumi", L"Snow leopard", .64},
    {L"Leo", L"Lion", .64},
    {L"Lotus", L"Axolotl", .50},
    {L"Kiwi", L"Gecko", .445},
    {L"Shelly", L"Turtle", .53},
    {L"Oat", L"Golden capybara", .375},
    {L"Clove", L"Chestnut capybara", .375},
    {L"Nimbus", L"Silver chinchilla", .40},
    {L"Lilac", L"Violet chinchilla", .40},
    {L"Burr", L"Salt and pepper hedgehog", .545},
    {L"Posy", L"Apricot hedgehog", .545},
};
/// Those who are open somewhere, and those on their way.
struct Open {
    std::weak_ptr<const Cat> cat;
    std::future<CatRef> coming;
    bool broken = false;
};
std::mutex lock;
std::map<wstring, Open> opened;

CatRef make(const CatFile &f) {
    const double t = now();
    bool previous = false;
    SCModel *m = f.inside ? sc_model_load(f.inside.data, f.inside.size) :
                 !f.path.empty() ? sc_model_open(narrow(f.path).c_str()) :
                                  PetSupply::shared().load(f.name, -1, false, &previous);
    if (!m) {
        note("%s can't be read", narrow(f.name).c_str());
        return nullptr;
    }
    auto cat = std::make_shared<Cat>();
    cat->owner = {m, sc_model_close};
    cat->model = m;
    cat->previousBody = previous;
    cat->name = f.name;
    cat->eye = f.eye;
    cat->family = sc_model_species(m);
    cat->dog = sc_model_is_dog(m);
    const SCMesh mesh = sc_model_mesh(m);
    if (cat->dog) {
        cat->nose = {};
        if (mesh.partCount > 3) {
            const auto &part = mesh.parts[3];
            for (uint32_t i = 0; i < part.count; i++) {
                const auto &v = mesh.vertices[mesh.indices[part.first + i]];
                if (!cat->nose[3] || v.position[1] < cat->nose[1])
                    cat->nose = {0, v.position[1], v.position[2], 1};
            }
        }
    }
    for (int i = 0; i < mesh.paintCount; i++)
        cat->painted &= mesh.paints[i].kind != SCPaintOutline;
    cat->paleLine = cat->painted;
    note("%s was opened in %.0f ms", narrow(f.name).c_str(), 1000 * (now() - t));
    return cat;
}
} // namespace

std::array<double, 4> mouthRest(const Cat &cat) {
    const auto mesh = sc_model_mesh(cat.model);
    // Pond pets and capybaras have fitted jaws. Aim toys and dream drops at
    // the center of the visible lip, using the same head strip as Muzzle.cpp.
    const double lip = cat.family == SCSpeciesOtter && cat.name == L"Lotus" ? 1.282 :
                       cat.family == SCSpeciesFerret && cat.name == L"Kiwi" ? 1.238 :
                       cat.family == SCSpeciesGuineaPig && cat.name == L"Shelly" ? 1.195 :
                       cat.family == SCSpeciesGuineaPig && (cat.name == L"Oat" || cat.name == L"Clove") ? 1.203 : 0.;
    if (lip && !cat.imported && cat.dog && mesh.partCount > 3 && mesh.parts[3].count) {
        const auto &head = mesh.parts[2];
        double tip = 0;
        for (uint32_t i = 0; i < head.count; ++i) {
            const auto &v = mesh.vertices[mesh.indices[head.first+i]];
            if (std::abs(v.position[0]) < .07 && v.position[2] < 1.33)
                tip = std::min(tip, double(v.position[1]));
        }
        if (tip < -1.12 && tip > -2.1) return {0.,tip,lip,1.};
    }
    if (cat.dog && mesh.partCount > 3 && mesh.parts[3].count) {
        const auto &nose = mesh.parts[3];
        double tip = 0;
        for (uint32_t i = 0; i < nose.count; ++i)
            tip = std::min(tip, double(mesh.vertices[mesh.indices[nose.first + i]].position[1]));
        return {0, tip + .068, 1.183, 1};
    }
    std::array<double, 4> jaw{};
    int n = 0;
    for (int i = 0; i < mesh.vertexCount; ++i) {
        const auto &v = mesh.vertices[i];
        if (v.bones[0] != 6)
            continue;
        for (int j = 0; j < 3; ++j)
            jaw[j] += v.position[j];
        ++n;
    }
    if (n)
        jaw = {jaw[0] / n, jaw[1] / n - .061, jaw[2] / n + (cat.dog ? .031 : .017), 1};
    return jaw;
}

std::optional<SCPoint> projectFace(const SCPortrait &p, SCPoint root, const std::array<double, 4> &rest, double minimumFacing) {
    if (p.boneCount <= 6 || p.span <= 0 || !rest[3])
        return {};
    const auto *m = p.skin[5];
    const double s = std::sin(p.yaw), c = std::cos(p.yaw), se = std::sin(p.elevation), ce = std::cos(p.elevation);
    if ((m[1] * s + m[5] * c) * ce - m[9] * se <= minimumFacing)
        return {};
    const auto row = [&](int n) { return m[n] * rest[0] + m[n + 1] * rest[1] + m[n + 2] * rest[2] + m[n + 3]; };
    const double x = row(0), y = row(4), z = row(8);
    return SCPoint{root.x + (x * c - y * s) * p.span, root.y - ((x * s + y * c) * se + z * ce) * p.span};
}

CatRef dressed(const CatRef &c, const Finish &f) {
    if (!c || c->finish == f)
        return c;
    auto n = std::make_shared<Cat>(*c);
    n->serial = Cat::another();
    n->finish = f;
    const auto seen = f.appearance(n->family);
    n->paleLine = n->painted && !seen.coat && !seen.design(n->name);
    if (!Trim::same(seen, c->finish.appearance(c->family)))
        n->trim = Trim::make(seen, sc_model_mesh(n->model), n->name, n->dog);
    return n;
}

bool CatFile::available() const {
    return inside || !path.empty() || PetSupply::shared().ready(name);
}
bool CatFile::matches(const CatRef &c) const {
    return c && c->name == name && (!c->previousBody || PetSupply::shared().updateAvailable(name));
}
void CatFile::invalidate(const wstring &id) {
    std::lock_guard hold(lock);
    opened.erase(id);
}
CatRef CatFile::open() const {
    if (!available()) return {};
    for (;;) {
        std::future<CatRef> coming;
        {
            const std::lock_guard<std::mutex> hold(lock);
            auto &o = opened[name];
            if (auto c = o.cat.lock())
                return c;
            if (!o.coming.valid()) {
                const auto c = make(*this);
                o.cat = c, o.broken = !c;
                return c;
            }
            coming = std::move(o.coming);
        }
        const auto c = coming.get();
        const std::lock_guard<std::mutex> hold(lock);
        // An update can finish while this caller is waiting for an older
        // asynchronous open. Never put that old model back in the cache.
        if (c && !matches(c))
            continue;
        opened[name].cat = c, opened[name].broken = !c;
        return c;
    }
}
bool CatFile::opens() const {
    if (!available()) return false;
    const std::lock_guard<std::mutex> hold(lock);
    return !opened[name].broken;
}
CatRef CatFile::fetch() const {
    if (!available()) return {};
    const std::lock_guard<std::mutex> hold(lock);
    auto &o = opened[name];
    if (auto c = o.cat.lock())
        return c;
    if (o.coming.valid()) {
        if (o.coming.wait_for(std::chrono::seconds(0)) != std::future_status::ready)
            return nullptr;
        const auto c = o.coming.get();
        o.cat = c, o.broken = !c;
        return c;
    }
    if (o.broken)
        return nullptr;
    // Whoever has come in the meantime and was never picked up isn't wanted any more.
    for (auto &[who, one] : opened)
        if (one.coming.valid() && one.coming.wait_for(std::chrono::seconds(0)) == std::future_status::ready)
            one.coming = {};
    o.coming = std::async(std::launch::async, [f = *this] { return make(f); });
    return nullptr;
}

const vector<CatFile> &CatFile::all() {
    static const vector<CatFile> cats = [] {
        vector<CatFile> found;
        const auto add = [&](CatFile c) {
            for (const auto &f : found)
                if (f.name == c.name)
                    return;
            if (c.inside)
                sc_model_page_in(c.inside.data, c.inside.size, c.eye.data());
            else if (!c.path.empty() && !sc_model_page(narrow(c.path).c_str(), c.eye.data()))
                c.eye = {1.f, .8235f, .3412f};
            for (const auto &b : breeds)
                if (c.name == b.name)
                    c.breed = b.breed, c.brow = b.brow;
            // External files have no resource ID, so read their own family.
            if (!c.inside && !c.path.empty()) {
                if (SCModel *external = sc_model_open(narrow(c.path).c_str())) {
                    c.family = sc_model_species(external);
                    sc_model_close(external);
                }
            }
            found.push_back(std::move(c));
        };
        // Keep entries stable for the lifetime of the process. A missing model
        // can still identify an old profile and display its bundled portrait.
        const auto &library = PetSupply::shared().entries();
        const auto colors = Resource::find(L"LIBRARY", L"PAGECOLORS");
        for (const auto &e : library) {
            CatFile c;
            if (colors && colors.size == library.size() * sizeof(c.eye)) {
                std::array<float, 3> page{};
                std::memcpy(page.data(), colors.data + found.size() * sizeof(page), sizeof(page));
                if (std::all_of(page.begin(), page.end(), [](float x) { return x >= 0 && x <= 1; })) c.eye = page;
            }
            c.name = e.name;
            c.family = e.family;
            c.inside = e.model;
            c.face = e.face;
            add(c);
        }
        // Loose files are a development fallback only. Never let them
        // override the catalog in a released app.
        if (library.empty()) {
            const wstring folder = folderOf(thisFile()) + L"Cats\\";
            WIN32_FIND_DATAW f{};
            if (const HANDLE h = FindFirstFileW((folder + L"*.cat").c_str(), &f); h != INVALID_HANDLE_VALUE) {
                do {
                    CatFile c;
                    c.path = folder + f.cFileName;
                    c.name = f.cFileName;
                    c.name.resize(c.name.size() - 4);
                    add(c);
                } while (FindNextFileW(h, &f));
                FindClose(h);
            }
            vector<wstring> names;
            EnumResourceNamesW(
                GetModuleHandleW(nullptr), L"CAT",
                [](HMODULE, LPCWSTR, LPWSTR name, LONG_PTR to) -> BOOL {
                    if (!IS_INTRESOURCE(name))
                        reinterpret_cast<vector<wstring> *>(to)->push_back(name);
                    return TRUE;
                },
                reinterpret_cast<LONG_PTR>(&names));
            for (const auto &name : names) {
                CatFile c;
                // pack.py writes PET<family>_<name> for each model and its face.
                const size_t split = name.find(L'_');
                if (!name.starts_with(L"PET") || split < 4 || split > 5 || split + 1 >= name.size() ||
                    name.find_first_not_of(L"0123456789", 3) != split)
                    continue;
                const auto species = std::stoul(name.substr(3, split - 3));
                if (species >= std::size(families)) continue;
                c.family = SCSpecies(species);
                c.name = name.substr(split + 1);
                for (size_t i = 1; i < c.name.size(); i++)
                    c.name[i] = wchar_t(towlower(c.name[i]));
                c.inside = Resource::find(name.c_str(), L"CAT");
                c.face = Resource::find(name.c_str(), L"FACE");
                add(c);
            }
        }
        std::sort(found.begin(), found.end(), [](const CatFile &a, const CatFile &b) {
            return a.name == L"Shadow" ? b.name != L"Shadow" : b.name != L"Shadow" && a.name < b.name;
        });
        return found;
    }();
    return cats;
}
const CatFile *CatFile::named(const wstring &name) {
    for (const auto &c : all())
        if (c.name == name)
            return &c;
    return all().empty() ? nullptr : &all().front();
}
vector<const CatFile *> CatFile::kind(SCSpecies family) {
    vector<const CatFile *> some;
    for (const auto &c : all())
        if (c.family == family && c.available())
            some.push_back(&c);
    return some;
}
} // namespace win
