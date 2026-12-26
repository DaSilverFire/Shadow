#include "Pets.hpp"
#include <future>

namespace win {
namespace {
struct Breed {
    const wchar_t *name, *breed;
    bool dog;
    double brow;
};
// The same as in CatRenderer.swift.
constexpr Breed breeds[] = {
    {L"Biscuit", L"Corgi", true, .64},          {L"Bruno", L"Pit bull", true, .553},
    {L"Frankie", L"Dachshund", true, .482},     {L"Koda", L"Husky", true, .64},
    {L"Pepper", L"Dalmatian", true, .526},      {L"Sunny", L"Golden retriever", true, .526},
    {L"Atlas", L"Maine Coon", false, .64},      {L"Chai", L"Bengal", false, .64},
    {L"Dumpling", L"Scottish Fold", false, .526}, {L"Miso", L"Ragdoll", false, .64},
    {L"Domino", L"Tuxedo", false, .64},         {L"Latte", L"Siamese", false, .64},
    {L"Mango", L"Orange tabby", false, .64},    {L"Mochi", L"White longhair", false, .64},
    {L"Pebble", L"Blue shorthair", false, .64}, {L"Poppy", L"Calico", false, .64},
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
    SCModel *m = f.inside ? sc_model_load(f.inside.data, f.inside.size) : sc_model_open(narrow(f.path).c_str());
    if (!m) {
        note("%s can't be read", narrow(f.name).c_str());
        return nullptr;
    }
    auto cat = std::make_shared<Cat>();
    cat->owner = {m, sc_model_close};
    cat->model = m;
    cat->name = f.name;
    cat->eye = f.eye;
    cat->dog = sc_model_is_dog(m);
    const SCMesh mesh = sc_model_mesh(m);
    for (int i = 0; i < mesh.paintCount; i++)
        cat->painted &= mesh.paints[i].kind != SCPaintOutline;
    cat->paleLine = cat->painted;
    note("%s was opened in %.0f ms", narrow(f.name).c_str(), 1000 * (now() - t));
    return cat;
}
} // namespace

CatRef dressed(const CatRef &c, const Finish &f) {
    if (!c || c->finish == f)
        return c;
    auto n = std::make_shared<Cat>(*c);
    n->serial = Cat::another();
    n->finish = f;
    n->paleLine = n->painted && !f.coat;
    if (!Trim::same(f, c->finish))
        n->trim = Trim::make(f, sc_model_mesh(n->model), n->name);
    return n;
}

CatRef CatFile::open() const {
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
        opened[name].cat = c, opened[name].broken = !c;
        return c;
    }
}
bool CatFile::opens() const {
    const std::lock_guard<std::mutex> hold(lock);
    return !opened[name].broken;
}
CatRef CatFile::fetch() const {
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
            else if (!sc_model_page(narrow(c.path).c_str(), c.eye.data()))
                c.eye = {1.f, .8235f, .3412f};
            for (const auto &b : breeds)
                if (c.name == b.name)
                    c.breed = b.breed, c.dog = b.dog, c.brow = b.brow;
            // He says so himself, also one that nobody has heard of.
            if (const int says = c.inside ? sc_model_is_dog_in(c.inside.data, c.inside.size) : sc_model_file_is_dog(narrow(c.path).c_str()); says >= 0)
                c.dog = says;
            found.push_back(std::move(c));
        };
        // A folder next to the app can bring more of them, or newer ones.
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
            c.name = name; // resources have loud names
            for (size_t i = 1; i < c.name.size(); i++)
                c.name[i] = wchar_t(towlower(c.name[i]));
            c.inside = Resource::find(name.c_str(), L"CAT");
            c.face = Resource::find(name.c_str(), L"FACE");
            add(c);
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
vector<const CatFile *> CatFile::kind(bool dogs) {
    vector<const CatFile *> some;
    for (const auto &c : all())
        if (c.dog == dogs)
            some.push_back(&c);
    return some;
}
} // namespace win
