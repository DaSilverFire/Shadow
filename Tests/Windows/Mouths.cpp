// Compare fixed-pose renders on a private D3D11 texture. No window, input or profile access.
#include "Encode.hpp"
#include "Model.hpp"
#include <cmath>
#include <stdexcept>

using namespace win;
namespace {
constexpr int side = 160, cells = side * side, columns = 8, rows = 33;
using Frame = vector<uint8_t>;
std::string label;
void require(bool ok, const char *why) {
    if (!ok)
        throw std::runtime_error(label + " " + why);
}

struct Delta {
    int ink = 0, pink = 0, peak = 0, total = 0, outliers = 0, largest = 0;
    Delta(const Frame &a, const Frame &b, bool fixedOutline = true) {
        vector<uint8_t> mark(cells);
        for (int k = 0; k < cells; ++k) {
            const int i = k * 4;
            if (fixedOutline)
                require(a[i + 3] == b[i + 3], "expression changed the silhouette");
            const int r = a[i + 2], g = a[i + 1], blue = a[i];
            const int dr = std::abs(r - b[i + 2]), dg = std::abs(g - b[i + 1]), db = std::abs(blue - b[i]);
            const int d = std::max({dr, dg, db});
            peak = std::max(peak, d);
            total += d;
            outliers += d > 1;
            if (dr + dg + db < 12)
                continue;
            mark[k] = 1;
            ++ink;
            pink += r > 213 && r - g > 65 && blue > g;
        }

        // Eight-connected components, without wrapping the two ends of a row.
        vector<int> todo;
        for (int k = 0; k < cells; ++k) {
            if (!mark[k])
                continue;
            int count = 0;
            mark[k] = 0;
            todo.push_back(k);
            while (!todo.empty()) {
                int i = todo.back();
                todo.pop_back();
                ++count;
                const int x = i % side, y = i / side;
                for (int v = std::max(0, y - 1); v <= std::min(side - 1, y + 1); ++v)
                    for (int u = std::max(0, x - 1); u <= std::min(side - 1, x + 1); ++u) {
                        const int next = v * side + u;
                        if (mark[next]) {
                            mark[next] = 0;
                            todo.push_back(next);
                        }
                    }
            }
            largest = std::max(largest, count);
        }
    }
    // Unchanged hardware draws occasionally differ in a few colour channels.
    bool same() const { return peak <= 20 && total <= 128 && outliers <= 10 && largest <= 3; }
    bool connected() const { return ink > 30 && ink - largest <= 3; }
    void visible() const {
        if (ink <= 30 || ink - largest > 3)
            std::fprintf(stderr, "%s ink %d, largest %d, pink %d\n", label.c_str(), ink, largest, pink);
        require(ink > 30, "hidden mouth");
        require(ink - largest <= 3, "detached mouth");
    }
};

// Hardware can return slightly different colours for unchanged fur in a
// multisampled pixel. A second draw with unlit black fur isolates the mouth.
// The positions, fitted silhouette, pigment used to select ink, depth, jaw
// inserts and production shader stay the same. The real coat is drawn too.
struct Unlit {
    vector<uint8_t> pixels;
    vector<SCPaint> paints;
    Cat pet;
    explicit Unlit(const Cat &source) : pet(source) {
        pet.owner = std::make_shared<SCModel>(*source.model);
        pet.model = pet.owner.get();
        pet.serial = pet.body = Cat::another();
        auto &m = pet.model->mesh;
        pixels.resize(size_t(m.pictureCount) * 4);
        m.pictureSide = 1;
        m.pictures = pixels.data();
        paints.assign(m.paints, m.paints + m.paintCount);
        for (auto &p : paints) {
            if (p.kind == SCPaintByMap) {
                p.kind = SCPaintFlat;
                p.colour[0] = p.colour[1] = p.colour[2] = 0;
            }
        }
        m.paints = paints.data();
    }
};

void controls() {
    label = "comparison controls";
    Frame plain(cells * 4, 0), face(plain);
    const auto square = [&](int x, int y, int size) {
        for (int v = y; v < y + size; ++v)
            for (int u = x; u < x + size; ++u)
                face[(v * side + u) * 4 + 2] = 190;
    };
    square(70, 70, 8);
    require(Delta(face, plain).connected(), "a continuous smile must pass");
    square(99, 99, 2);
    require(!Delta(face, plain).connected(), "four detached pixels must fail");
    require(!Delta(face, plain).same(), "a rear mark must fail");
    require(!Delta(plain, plain).connected(), "an invisible smile must fail");
}

// Step two identical companions. One is popped, then interrupted with the same
// click as the control. There must be no stale expression after the interruption.
void interrupt(const Cat &pet, int hz, int at) {
    using Buddy = std::unique_ptr<SCCompanion, decltype(&sc_destroy)>;
    Buddy pop(sc_create(1234), sc_destroy), control(sc_create(1234), sc_destroy);
    require(bool(pop) && bool(control), "create companions");
    for (auto *buddy : {pop.get(), control.get()}) {
        sc_use_model(buddy, pet.model);
        sc_cursor_mode(buddy, 2);
    }
    SCInput in{};
    in.scale = 1;
    in.screen = {-3000, -1100, 12000, 3000};
    in.pointer = {450, 300};
    auto options = sc_defaults();
    options.idleDelay = 9;
    float last = 0;
    const double dt = 1. / hz;
    for (int i = -hz / 2; i < at + hz / 3; ++i) {
        if (!i)
            sc_pop(pop.get());
        in.now += dt;
        in.pressed = i == at ? SCSecondary : 0;
        const auto frame = sc_step(pop.get(), options, in);
        sc_step(control.get(), options, in);
        SCPortrait a{}, b{};
        sc_portrait(pop.get(), &a);
        sc_portrait(control.get(), &b);
        if (i < at - 1)
            continue;
        const auto delta = std::abs(a.face.articulation - b.face.articulation);
        if (i == at - 1)
            require(delta > .6f, "missing rounded mouth before interruption");
        if (i == at)
            require(frame.clip == SCRight, "click did not take priority");
        // Balloon::advance gives the new action priority on the first tick
        // and fades the old overlay continuously over the following 85 ms.
        if (i >= at) {
            require(delta <= last, "rounding increased while fading out");
            require(a.face.pupil == b.face.pupil && a.face.glint == b.face.glint && a.face.joy == b.face.joy,
                    "overlay replaced the current expression");
            if ((i - at + 1) * dt >= .085)
                require(a.face.jaw == b.face.jaw && delta == 0 && !a.impactAlpha, "stale mouth or ink after interrupted pop");
        }
        last = delta;
    }
}

// Actual poses from the shared engine, including both peaks of the double kiss.
// A coat with and without the same blaze proves that the second shader ran.
void performances(Studio &studio, const wchar_t *path) {
    struct Moment {
        const wchar_t *name;
        int clip, flourish;
        double at;
        bool marked = false;
    };
    constexpr Moment cases[] = {
        {L"Shadow", 0, SCFlourishWave, .445}, {L"Mochi", 0, SCFlourishWave, .445},
        {L"Shadow", SCMeow, 0, .54}, {L"Mochi", SCMeow, 0, .54},
        {L"Biscuit", SCPurr, 0, .43}, {L"Frankie", SCMeow, 0, .54},
        {L"Koda", 0, SCFlourishKiss, .474}, {L"Koda", 0, SCFlourishKiss, .704},
        {L"Sunny", 0, SCFlourishShow, .48}, {L"Latte", SCYawn, 0, .5},
        {L"Shadow", 0, SCFlourishKiss, .617}, {L"Shadow", SCMeow, 0, .54, true},
        {L"Koda", 0, SCFlourishKiss, .704, true}
    };
    constexpr double turns[] = {-2.05, -1.47, -.75, 0, .75, 1.47, 2.05};
    constexpr int across = side * std::size(turns), down = side * std::size(cases);
    Frame sheet(path ? across * down * 4 : 0);
    auto page = studio.canvas({side, side});
    require(bool(page), "pose canvas");
    int row = 0;
    for (const auto &m : cases) {
        label = narrow(m.name) + " pose " + std::to_string(row);
        const auto file = CatFile::named(m.name);
        require(file && file->name == m.name, "missing performer");
        const auto base = file->open();
        require(bool(base), "performer failed to open");
        Finish f;
        if (m.marked)
            f.coat = 0x244a81;
        const auto plain = dressed(base, f);
        if (m.marked)
            f.marks = Finish::Blaze;
        const auto pet = dressed(base, f);
        for (int col = 0; col < int(std::size(turns)); ++col) {
            SCPortrait p{};
            if (m.flourish)
                sc_model_flourish(pet->model, m.flourish, m.at, 1, .14, turns[col], 225, &p);
            else
                sc_model_portrait(pet->model, m.clip, m.at, turns[col], 225, &p);
            p.markCount = 0;
            const auto draw = [&](const Cat &cat) {
                studio.clear(*page, {.88f, .86f, .95f, 1});
                require(studio.draw(cat, p, *page, side * .5 - p.head.x, side * .58 - p.head.y, false), "draw pose");
                Frame pixels(cells * 4);
                require(studio.read(*page, page->size, pixels.data(), side * 4), "read pose");
                return pixels;
            };
            const auto pixels = draw(*pet);
            if (col == 3) {
                if (m.marked)
                    require(Delta(pixels, draw(*plain)).ink > 100, "blaze shader missing");
                p.face.joy = p.face.jaw = p.face.articulation = 0;
                const Delta mouth(pixels, draw(*pet), !pet->dog);
                require(mouth.ink > 3, "missing live expression");
            }
            if (path)
                for (int y = 0; y < side; ++y)
                    std::memcpy(sheet.data() + ((row * side + y) * across + col * side) * 4,
                                pixels.data() + y * side * 4, side * 4);
        }
        ++row;
    }
    if (path)
        require(encode(path, sheet.data(), across, down), "write performance sheet");
    std::printf("PASS %d performances at %d angles, plain and marked coats\n", row, int(std::size(turns)));
}

void run(const wchar_t *path, const wchar_t *poses, bool warp) {
    controls();
    label = warp ? "software" : "default";
    auto studio = Studio::open(warp);
    require(bool(studio), "Direct3D 11");
    auto page = studio->canvas({side, side});
    require(bool(page), "mouth canvas");
    Frame sheet(path ? size_t(columns * rows * cells * 4) : 0);
    int row = 0, views = 0, rear = 0, variations = 0, pants = 0, profiles = 0;
    const auto inspect = [&](const Cat &pet, const wstring &name) {
        label = narrow(name);
        require(row < rows, "unexpected design");
        const auto rest = mouthRest(pet);
        require(rest[3] > 0, "missing lip");
        const Unlit unlit(pet);
        const auto save = [&](const Frame &f, int col) {
            if (!path)
                return;
            for (int y = 0; y < side; ++y) {
                auto *to = sheet.data() + ((row * side + y) * columns + col) * side * 4;
                std::memcpy(to, f.data() + y * side * 4, side * 4);
            }
        };
        constexpr double turns[] = {-1., -.55, 0., .55, 1., 3.141592653589793, -1.5, 1.5};
        for (int i = 0; i < (pet.dog ? 8 : 6); ++i) {
            const auto view = narrow(name) + " view " + std::to_string(i);
            label = view;
            SCPortrait p{};
            sc_model_portrait(pet.model, SCMeow, .54, turns[i], 640, &p);
            require(p.boneCount > 6 && p.span > 0, "invalid pose");
            p.markCount = 0;
            const auto center = projectFace(p, {}, rest, pet.dog ? -2. : .32).value_or(p.head);
            const auto render = [&](const Cat &subject) {
                studio->clear(*page);
                require(studio->draw(subject, p, *page, side / 2 - center.x, side / 2 - center.y, false), "draw");
                Frame frame(cells * 4);
                require(studio->read(*page, page->size, frame.data(), side * 4), "read");
                return frame;
            };
            p.face = {};
            const auto draw = [&] { return render(pet); };
            const auto ink = [&] { return render(unlit.pet); };
            const auto plain = draw(), neutral = ink();
            if (i == 2) {
                const float jaw = p.skin[6][3];
                p.skin[6][3] += 2;
                require(Delta(ink(), neutral).same(), "second jaw insert");
                p.skin[6][3] = jaw;
            }
            p.face.joy = 1;
            if (pet.dog) {
                // Unlike the painted cat smile, the dog's chin and tongue extend
                // beyond the original silhouette. A bark draws the tongue inside.
                p.face.jaw = .82f;
                const auto pant = draw(), pantMask = ink();
                p.face.articulation = 1;
                const auto bark = draw(), barkMask = ink();
                const auto tongue = [&](const Frame &frame) {
                    int pixels = 0, outside = 0;
                    for (int j = 0; j < cells * 4; j += 4) {
                        const int r = frame[j + 2], g = frame[j + 1], b = frame[j];
                        if (r > 164 && r - g > 51 && b > g + 2 && b > 57 &&
                            std::memcmp(&frame[j], &plain[j], 4) != 0) {
                            ++pixels;
                            outside += plain[j + 3] < 12;
                        }
                    }
                    return std::pair{pixels, outside};
                };
                const auto [pink, outside] = tongue(pant);
                const int tucked = tongue(bark).first;
                if (i == 5) {
                    require(!pink && !tucked, "tongue visible through the back of the head");
                    for (const auto *part : {&pantMask, &barkMask})
                        require(Delta(*part, neutral).same(), "rear leak through the fitted jaw");
                    for (const auto *part : {&pant, &bark}) {
                        const auto delta = Delta(*part, plain);
                        if (warp)
                            require(delta.total < 255, "rear coat changed on a bark");
                    }
                    rear += 2;
                    continue;
                }
                if (pink <= 28 || pink <= tucked || (i >= 6 && outside <= 8))
                    std::fprintf(stderr, "%s pant %d, bark %d, outside %d\n", label.c_str(), pink, tucked, outside);
                require(pink > 28 && pink > tucked, "tongue must retract on a bark");
                ++pants;
                if (i >= 6) {
                    require(outside > 8, "side tongue must come past the lip");
                    ++profiles;
                }
                save(pant, i < 5 ? i : i - 1);
                if (i == 2)
                    save(bark, 7);
                continue;
            }
            Frame closed;
            for (int jaw = 0; jaw <= 1; ++jaw) {
                label = view + (jaw ? " open" : " closed");
                p.face.jaw = float(jaw);
                const auto frame = draw();
                const Delta change(frame, plain), mask(ink(), neutral);
                if (i == 5) {
                    require(mask.same() && (!warp || change.same()), "visible from the back");
                    ++rear;
                    continue;
                }
                mask.visible();
                require(change.largest > 30, "no expression on actual coat");
                if (warp)
                    change.visible();
                ++views;
                if (jaw)
                    save(frame, i);
                if (i != 2)
                    continue;
                if (!jaw) {
                    closed = frame;
                    save(frame, 5);
                    continue;
                }
                require(change.pink > 8, "hidden tongue");
                require(Delta(frame, closed).ink > 30, "jaw did not open");
                for (int sign : {-1, 1}) {
                    label = view + (sign < 0 ? " lick" : " call");
                    p.face.articulation = float(sign);
                    const auto pose = draw();
                    Delta(ink(), neutral).visible();
                    require(Delta(pose, plain).largest > 30, "hidden expression on actual coat");
                    if (warp)
                        Delta(pose, plain).visible();
                    require(Delta(pose, frame).ink > 8, "articulation had no effect");
                    save(pose, sign < 0 ? 6 : 7);
                    ++variations;
                }
            }
        }
        std::printf("Checked %s\n", narrow(name).c_str());
        ++row;
    };
    for (const auto &file : CatFile::all()) {
        const auto base = file.open();
        require(bool(base), "opening pet");
        label = narrow(file.name);
        for (int hz : {30, 60, 120}) {
            for (double t : {.34, .47, .617, .76, .905})
                interrupt(*base, hz, int(std::lround(hz * t)));
        }
        inspect(*base, file.name);
        for (const auto &d : PetDesign::all()) {
            if (d.base != file.name)
                continue;
            Finish f;
            f.selectLook(&d);
            const auto pet = dressed(base, f);
            require(bool(pet), "fitting design");
            inspect(*pet, d.key);
        }
    }
    std::puts("PASS 255 interrupted pops against matched controls");
    performances(*studio, poses);
    require(row == rows && views == 190 && rear == 66 && variations == 38 && pants == 98 && profiles == 28, "missing coverage");
    if (path)
        require(encode(path, sheet.data(), columns * side, rows * side), "write sheet");
    std::printf("PASS %d designs, %d connected cat mouths, %d rear views, %d licks and calls\n", row, views, rear, variations);
    std::printf("PASS %d dog pants and barks, %d tongues beyond the lip in profile\n", pants, profiles);
}
} // namespace

int wmain(int argc, wchar_t **argv) {
    try {
        require(SUCCEEDED(CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED)), "COM initialization");
        const bool warp = argc == 2 && !std::wcscmp(argv[1], L"--warp");
        run(!warp && argc > 1 ? argv[1] : nullptr, argc > 2 ? argv[2] : nullptr, warp);
        CoUninitialize();
        return 0;
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAILED: %s\n", e.what());
        return 1;
    }
}
