// Tests for the local Creator. Renders only to private Direct3D textures.
// The UI receives events directly. No system input, desktop or live settings.
#include "CreatorBook.hpp"
#include "CreatorRoom.hpp"
#include "PetJson.hpp"
#include "PetFraming.hpp"
#include "RenderComparison.hpp"
#include <filesystem>
#include <set>
#include <stdexcept>
using namespace win;
namespace {
namespace fs = std::filesystem;
using exchange::Json;
int checks = 0;
std::string scope;
void expect(bool value, const std::string &reason) {
    ++checks;
    if (!value) throw std::runtime_error(scope + " " + reason);
}
using Bytes = vector<uint8_t>;
Bytes pixels(Studio &studio, Studio::Canvas &page) {
    Bytes raw(size_t(page.size.wide) * page.size.high * 4);
    expect(studio.read(page, page.size, raw.data(), page.size.wide * 4), "read private texture");
    return raw;
}
void snap(Studio &studio, Studio::Canvas &page, const fs::path &out) {
    const auto data = pixels(studio, page);
    const auto png = encode(data.data(), page.size.wide, page.size.high);
    expect(!png.empty(), "encode image");
    exchange::saveBytes(out.wstring(), png.data(), png.size(), false);
}
fs::path workshop(const fs::path &root, const wchar_t *name) {
    return root / L"Workshop" / (wstring(name) + L".shadowpet");
}
House isolated() {
    House h;
    h.preview = true;
    h.issue = [](const wstring &s) { throw std::runtime_error(narrow(s)); };
    return h;
}
struct Trial {
    Studio &studio;
    fs::path dir;
    Size size;
    bool dark;
    double k, time = 1;
    Prefs prefs;
    House house = isolated();
    Pages pages{studio, prefs, house};
    Ui &ui = pages.ui;
    std::shared_ptr<Studio::Canvas> target;
    Trial(Studio &s, const fs::path &d, Size wh, bool night, double dpi = 1)
        : studio(s), dir(d), size(wh), dark(night), k(dpi) {
        fs::create_directories(d);
        prefs.modelDirectory = (dir / L"Scratch").wstring();
        target = studio.canvas({int(std::lround(size.wide * k)), int(std::lround(size.high * k))});
        expect(bool(target), "create private page");
        ui.reduced = true;
    }
    void frame(double dt = .037) {
        pages.draw(*target, k, time += dt, Where::Window, dark);
        expect(pages.isFine(), "editor draw");
        std::set<Id> keys;
        for (const auto &c : ui.controls) {
            if (!c.enabled) continue;
            expect(c.box.w > 0 && c.box.h > 0 && c.box.x >= -.6 && c.box.y >= -.6 &&
                   c.box.right() <= size.wide + .7 && c.box.bottom() <= size.high + .7 &&
                   !c.name.empty() && keys.insert(c.key).second,
                   "invalid or duplicate visible control " + narrow(c.name));
        }
    }
    const Ui::Control *maybe(Id key) {
        for (const auto &c : ui.controls)
            if (c.key == key && c.enabled) return &c;
        return nullptr;
    }
    Ui::Control find(Id key) {
        if (const auto *c = maybe(key)) return *c;
        for (const auto &c : ui.controls)
            std::fprintf(stderr, "%s %.1f,%.1f %.1fx%.1f %s\n", narrow(c.name).c_str(), c.box.x, c.box.y,
                         c.box.w, c.box.h, c.enabled ? "active" : "off");
        throw std::runtime_error(scope + " missing control " + std::to_string(key));
    }
    void press(UINT key, bool control = false, bool shift = false) {
        Event e{Event::Key};
        e.key = key;
        e.control = control;
        e.shift = shift;
        ui.feed(e);
        frame();
    }
    void shot(const wstring &name) {
        frame();
        snap(studio, *target, dir / (name + L".png"));
    }
    void drag(Spot from, Spot to, bool space = false) {
        Event first{Event::Down, from, SCPrimary};
        first.space = space;
        ui.feed(first);
        ui.feed({Event::Move, to});
        ui.feed({Event::Up, to, SCPrimary});
        frame();
        frame();
        frame();
    }
    void click(Id key) {
        const auto pt = find(key).box.middle();
        drag(pt, pt);
    }
    void use(Id key) {
        expect(ui.assist(key, true), "invoke control " + std::to_string(key));
        frame();
        frame();
    }
    void sheet(const wchar_t *name) {
        for (const auto &it : ui.controls) {
            if (it.group == id("sheets") && it.name == name) {
                const auto key = it.key;
                click(key);
                return;
            }
        }
        throw std::runtime_error(scope + "missing editor section " + narrow(name));
    }
    void start(const fs::path &source, int tab) {
        pages.imported(exchange::read(source.wstring(), SCSpeciesCat));
        frame();
        sheet(tab == 1 ? L"Shape" : tab == 0 ? L"Colors" : L"Outfit");
        if (!fs::exists(dir / "entry.png")) shot(L"entry");
        click(id("open creator", tab));
        frame();
    }
    Finish finish() const { return pages.portable().profile.finish; }
    void tab(int tab) {
        click(Ui::choiceKey(id("work pages"), tab));
        frame();
    }
};
#include "CreatorInteraction.hpp"
#include "CreatorInterop.hpp"
#include "CreatorSurfaces.hpp"
#include "CreatorPages.hpp"
#include "FaceControls.hpp"
#include "FaceEditing.hpp"
#include "FaceData.hpp"
#include "FaceRigs.hpp"
// A production CLI reads only the signed-in user's optional models. An
// isolated CreatorDesktop test sees the same models via TestLibrary.cpp,
// so callers can exercise exact exports without changing that library.
void citrus(Studio &studio, const fs::path &recipes, const fs::path &out) {
    LocalRegistry test;
    for (const auto name : {L"Oat", L"Clove", L"Lotus"}) {
        scope = narrow(name);
        const auto source = (recipes / (wstring(name) + L".shadowpet")).wstring();
        const auto original = exchange::readBytes(source);
        const auto record = exchange::parse(original);
        expect(record.at("template") == scope && record.at("finish").at("additions").at("hat") == "Orange",
               "Orange hat input");
        const auto dest = out / name;
        wstring flag = L"--check-pet", path = source, option = L"--out", folder = dest.wstring();
        wchar_t *args[] = {flag.data(), path.data(), option.data(), folder.data()};
        expect(exchange::command(4, args) == 0, "isolated product CLI");
        const auto recipe = (dest / L"Pet.shadowpet").wstring();
        expect(exchange::readBytes(source) == original && exchange::parse(exchange::readBytes(recipe)) == record &&
                   exchange::read(recipe, SCSpeciesCat).profile.finish.hat == Hat::orange &&
                   fs::file_size(dest / L"Preview.png") > 4096,
               "unchanged input and complete Orange export");
    }
    for (const auto name : {L"Kiwi", L"Shelly", L"Lotus", L"Shadow"}) {
        scope = narrow(name);
        const bool crown = scope == "Kiwi" || scope == "Shelly";
        Trial t(studio, out / (wstring(name) + L"-shape"), {1152, 800}, scope == "Shelly");
        t.prefs.choose(name);
        t.pages.turn(Page::Cats);
        t.frame();
        t.pages.customize();
        t.frame();
        t.sheet(L"Shape");
        t.click(id("open creator", 1));
        const Id feature = id("work feature", 1);
        expect(t.find(feature).name == (crown ? L"Crown" : L"Ears"), "body-specific feature label");
        t.click(feature);
        t.shot(L"rest");
        for (int i : {FacePlan::Spread, FacePlan::Tilt}) {
            const auto key = id("work feature slider", i);
            (void)t.find(key);
            t.ui.focusKey(key);
            t.press(VK_RIGHT);
            expect(t.finish().creator && t.finish().creator->face[i] == 1, "independent face control");
        }
        t.click(id("work apply"));
        expect(t.finish().creator->face[FacePlan::Spread] == 1 && t.finish().creator->face[FacePlan::Tilt] == 1,
               "both values retained after Apply");
    }
    std::puts("PASS three isolated Orange exports, two Crown and two Ears controls");
}

void layout(Studio &s, const fs::path &creator, const fs::path &out) {
    int i = 0;
    for (const auto &name : {L"Eclipse", L"Valentine", L"Stardust"}) {
        scope = narrow(name) + " layout";
        const Size wh[] = {{762, 500}, {1152, 720}, {926, 589}};
        Trial t(s, out / name, wh[i], i == 1, i == 2 ? 1.5 : 1.);
        const auto recipe = workshop(creator, name);
        t.start(recipe, i);
        const auto before = t.finish();
        if (i) t.tab(0);
        t.shot(L"paint");
        t.click(id("work stamp", 2));
        t.shot(L"stamps");
        t.click(id("work view", 1));
        t.shot(L"side");
        t.tab(1);
        t.shot(L"eyes");
        t.click(id("work feature", 1));
        t.shot(L"ears");
        t.click(id("work feature", 4));
        t.shot(L"nose");
        t.tab(2);
        t.shot(L"wear");
        t.press(VK_END);
        t.frame();
        t.shot(L"placement");
        t.click(id("work motion"));
        t.shot(L"motion");
        t.click(id("work act", 5));
        t.shot(L"blink");
        t.click(id("work edit"));
        t.click(id("work apply"));
        expect(t.finish() == before, "camera, tool and preview changes preserve recipe");
        std::printf("PASS %s editor at %d x %d %.2f dpi\n", narrow(name).c_str(), t.size.wide, t.size.high, t.k);
        ++i;
    }
}
} // namespace
int wmain(int argc, wchar_t **argv) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    try {
        expect(argc == 4, "use a test mode, Art/Creator and a new private folder");
        const wstring mode = argv[1];
        const fs::path root(argv[2]), out(argv[3]);
        expect(fs::is_directory(root) && fs::create_directories(out), "fresh folder");
        const bool warp = mode == L"--faces-rigs-warp";
        const auto studio = Studio::open(warp);
        expect(bool(studio), "open Direct3D");
        if (mode == L"--layout") layout(*studio, root, out);
        else if (mode == L"--citrus") citrus(*studio, root, out);
        else if (mode == L"--ui") interaction(*studio, root, out);
        else if (mode == L"--files") interop(*studio, root, out);
        else if (mode == L"--surfaces") surfaces(*studio, out);
        else if (mode == L"--pages") contexts(*studio, root, out);
        else if (mode == L"--faces-layout") faceLayouts(*studio, root, out);
        else if (mode == L"--faces-ui") faceEditing(*studio, root, out);
        else if (mode == L"--faces-files") faceData(root, out);
        else if (mode == L"--faces-rigs" || warp) faceRigs(*studio, out, warp);
        else if (mode == L"--faces-pages") contexts(*studio, root, out, true);
        else throw std::runtime_error("unknown mode");
        std::printf("PASS %d Creator checks\n", checks);
    } catch (const std::exception &error) {
        std::fprintf(stderr, "FAIL %s\n", error.what());
        return 1;
    }
    return 0;
}
