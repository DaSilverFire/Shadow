#pragma once
#include "LivingSimulation.hpp"

namespace win::living_tests {
inline void layers(Studio &studio, const wstring &folder) {
    namespace fs = std::filesystem;
    Proof c;
    struct Offscreen {
        bool before = std::exchange(Stage::offstage, true);
        ~Offscreen() { Stage::offstage = before; }
    } isolated;
    Ui ink(studio);
    LivingArt paints;
    c.check(paints.ready(ink) && paints.uploaded() == 12, "12 fixed furniture layers");
    for (int frame = 0; frame < 24; ++frame)
        c.check(paints.ready(ink) && paints.uploaded() == 12, "cache retained");
    Model m;
    m.prefs.living = LivingSetup{};
    m.prefs.living.spontaneous = false;
    m.prefs.living.residents = {L"Biscuit", L"Latte"};
    m.in.windows.clear();
    m.in.size = 65;
    for (int i = 2; i < 12; ++i)
        c.check(m.prefs.living.place(1 + i % 6, 0, .13 + .18 * ((i - 2) % 5),
                                     .33 + .21 * ((i - 2) / 5)) == i,
                "place items");
    m.warm(22);
    c.check(m.scene.count() == 3, "3 actors present");
    const auto viewport = m.in.screens.safe[0];
    vector<Display> displays{{viewport, viewport, 1}};
    LivingLayers layers(studio);
    int delayed = 0;
    const auto show = [&] {
        for (int attempt = 0; attempt < 4; ++attempt) {
            if (layers.show(m.scene, m.in, displays, {}))
                return true;
            ++delayed;
            if (studio.lost())
                break;
            const double start = now();
            while (!studio.overlayReady() && now() - start < .5)
                Sleep(2);
        }
        return false;
    };
    c.check(show() && layers.furnitureDraws() == 12 && layers.windowsShown() == 15,
            "12 cached objects plus 3 transparent pets");
    for (int i = 0; i < 3; ++i) {
        auto stage = layers.actor(i);
        c.check(stage && stage->visible() && !IsWindowVisible(stage->handle()), "offscreen only");
        auto style = GetWindowLongPtrW(stage->handle(), GWL_EXSTYLE);
        constexpr auto needed = WS_EX_NOACTIVATE | WS_EX_TRANSPARENT | WS_EX_LAYERED | WS_EX_TOOLWINDOW;
        c.check((style & needed) == needed, "transparent click-through flags");
        Size extent;
        POINT origin{};
        size_t pitch = 0;
        const auto *image = stage->pixels(extent, origin, pitch);
        int clear = 0, solid = 0;
        if (image)
            for (int y = 0; y < extent.high; ++y)
                for (int x = 0; x < extent.wide; ++x) {
                    auto alpha = image[pitch * y + x * 4 + 3];
                    clear += alpha == 0;
                    solid += alpha >= 128;
                }
        c.check(clear > 100 && solid > 100, "transparent backing with visible model");
    }
    auto before = studio.cacheUsage();
    const auto initial = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    using Clock = std::chrono::steady_clock;
    double simulation = 0, render = 0;
    vector<double> times;
    for (int frame = 0; frame < 72; ++frame) {
        const auto start = Clock::now();
        m.in.pointer = {410. + std::sin(frame * .13) * 114., 428. + std::cos(frame * .13) * 27.};
        m.step();
        const auto paint = Clock::now();
        c.check(show(), "render moving group");
        const auto end = Clock::now();
        const auto ticks = std::chrono::duration<double, std::milli>(end - start).count();
        times.push_back(ticks);
        render += std::chrono::duration<double, std::milli>(end - paint).count();
        simulation += std::chrono::duration<double, std::milli>(paint - start).count();
        c.check(layers.furnitureDraws() == 12, "stationary prop cache");
        for (int i = 0; i < 3; ++i)
            c.check(!IsWindowVisible(layers.actor(i)->handle()), "no visible window");
    }
    std::sort(times.begin(), times.end());
    const auto after = studio.cacheUsage();
    const auto final = GetGuiResources(GetCurrentProcess(), GR_GDIOBJECTS);
    std::printf("PERF offscreen 3 pets / 12 items: 72 frames, mean sim %.3f ms, draw %.3f ms, median "
                "%.3f ms, p95 %.3f ms, misses %d. GDI %lu -> %lu. Mesh uploads %llu -> %llu\n",
                simulation / 72., render / 72., times[36], times[68], delayed, initial, final,
                static_cast<unsigned long long>(before.builds),
                static_cast<unsigned long long>(after.builds));
    c.check(after.builds == before.builds && after.bodies <= 4 && after.coats <= 10,
            "steady GPU residency");
    c.check(final <= initial + 3, "GDI handles bounded");
    c.check(layers.show(m.scene, m.in, displays, {0}) && layers.windowsShown() == 0,
            "no pet or prop on a protected display");
    m.in.paused = true;
    c.check(layers.show(m.scene, m.in, displays, {}) && layers.windowsShown() == 0,
            "no output on pause");
    layers.hide();
    std::printf(
        "PASS %d offscreen checks, 3 pets, 12 stationary items, exact interlock, no visible windows\n",
        c.checks);
    (void)folder;
}

inline void boxChecks(Studio &studio, const wstring &folder) {
    Proof c;
    namespace fs = std::filesystem;
    constexpr int w = 516, h = 324;
    auto target = studio.canvas({w, h});
    c.check(target && target->page, "private canvas");
    LivingArt art;
    Ui u(studio);
    const auto bytes = [&] {
        vector<uint8_t> pixels(size_t(w) * h * 4);
        c.check(studio.read(*target, target->size, pixels.data(), w * 4), "read cropped actor");
        return pixels;
    };
    for (const int kind : {SCLiveBoxItem, SCLiveBedItem})
        for (const auto &id : {L"Shadow", L"Biscuit", L"Clover"}) {
            const bool bed = kind == SCLiveBedItem;
            const auto event = bed ? SCLiveBed : SCLiveBoxNap;
            Model m;
            m.prefs.choose(id);
            m.prefs.living.residents = {};
            m.prefs.living.furniture.clear();
            m.prefs.living.place(kind, 0, .56, .75);
            m.in.size = 108;
            m.in.windows.clear();
            m.in.screens = {};
            m.in.add({0, 0, w, h}, 0, 1);
            m.in.pointer = {186, 236};
            m.warm();
            m.scene.request(event, 0, -1, m.prefs.living.furniture[0].key);
            int num = 0;
            const double samples[]{.16, .27, .41, .57, .71, .81};
            for (int i = 0; i < 980 && num < 6; ++i) {
                m.step();
                const auto &a = m.scene.actors[0];
                if (a.event != event || a.eventPhase < samples[num])
                    continue;
                const auto &object = m.scene.props[0];
                c.check(object.actor == 0 && object.visible && m.scene.lowerEdge(0).has_value(),
                        "occupied furniture layer");
                const auto cutoff = std::floor(object.anchor.y - (bed ? .012 : .035) * object.size);
                c.check(std::floor(*m.scene.lowerEdge(0)) == cutoff,
                        "front mask starts at the expected row");
                studio.clear(*target);
                u.begin(*target, 1, m.in.now, {});
                art.item(u, object.kind, {object.anchor.x, object.anchor.y}, object.size,
                         LivingArt::Whole, object.angle, object.opacity);
                c.check(u.end(), "furniture alone");
                const auto plain = bytes();
                studio.clear(*target);
                u.begin(*target, 1, m.in.now, {});
                art.room(u, m.scene, {0, 0, w, h});
                c.check(u.end(), "furniture with pet");
                const auto both = bytes();
                int seen = 0, below = 0, maxDelta = 0;
                for (int y = 0; y < h; ++y)
                    for (int x = 0; x < w; ++x) {
                        const auto p = (size_t(y) * w + x) * 4;
                        int peak = 0;
                        for (int ch = 0; ch < 4; ++ch)
                            peak = std::max(peak, std::abs(int(plain[p + ch]) - int(both[p + ch])));
                        if (y >= cutoff) {
                            maxDelta = std::max(maxDelta, peak);
                            if (peak > 2)
                                ++below;
                        } else if (peak >= 12)
                            ++seen;
                    }
                std::printf("%s %s %.3f visible=%d escaped=%d maxDelta=%d\n", bed ? "BED" : "BOX",
                            narrow(id).c_str(), a.eventPhase, seen, below, maxDelta);
                c.check(seen > 40 && !below, "visible sleeping pet with no pixels below front");
                const auto png = encode(both.data(), w, h);
                const auto path = fs::path(folder) / ((bed ? L"Bed-" : L"Box-") + wstring(id) + L"-" +
                                                      std::to_wstring(num) + L".png");
                exchange::saveBytes(path.wstring(), png.data(), png.size(), false);
                ++num;
            }
            c.check(num == 6, "all six phases");
        }
    std::printf("PASS %d box and bed contact checks at 36 rendered phases\n", c.checks);
}
} // namespace win::living_tests
