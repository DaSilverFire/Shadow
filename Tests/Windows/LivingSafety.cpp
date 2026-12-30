// The Windows adapter must fail closed when the current display or a press is ambiguous.
#include "LivingSafety.hpp"
#include <cstdio>
#include <stdexcept>
using namespace win;
int main() {
    int checks = 0;
    const auto require = [&](bool v, const char *message) {
        ++checks;
        if (!v)
            throw std::runtime_error(message);
    };
    try {
        LiveSwitch access;
        LiveChecks facts;
        require(access.poll(facts) == LiveHold::Off, "default must be off");
        facts.installed = true;
        access.enable(true);
        require(access.poll(facts) == LiveHold::Installed && !access.armed(), "installed Shadow wins");
        facts.installed = false;
        require(access.poll(facts) == LiveHold::Off, "no surprise launch after installed copy exits");
        access.enable(true);
        require(access.poll(facts) == LiveHold::Ready, "explicit request");
        for (auto flag :
             {&LiveChecks::secure, &LiveChecks::snipping, &LiveChecks::paused, &LiveChecks::cursorOnly,
              &LiveChecks::sight, &LiveChecks::excluded, &LiveChecks::drawing, &LiveChecks::noScreen,
              &LiveChecks::menu, &LiveChecks::ownWindow, &LiveChecks::busy}) {
            facts.*flag = true;
            require(access.poll(facts) != LiveHold::Ready && access.armed(),
                    "protect without losing opt-in");
            facts.*flag = false;
            require(access.poll(facts) == LiveHold::Ready, "resume only while safe");
        }
        facts.installed = true;
        require(access.poll(facts) == LiveHold::Installed && !access.armed(),
                "yield on competing startup");
        for (int button = 1; button <= 5; ++button) {
            LiveButtons keys;
            const unsigned mask = 1u << (button - 1);
            require(!keys.update(mask, button, true).held, "ignore button held at entry");
            keys.update(0, button, true);
            const auto start = keys.update(mask, button, true);
            require(start.pressed == mask && start.held == mask && start.button == mask,
                    "one press on correct button");
            require(!keys.update(mask, button, true).pressed, "no duplicate press");
            require(!keys.update(mask, button, false).held && !keys.update(mask, button, true).held,
                    "no orphaned drag");
            keys.update(0, button, true);
            require(!keys.update(31u & ~mask, button, true).pressed, "unrelated buttons stay private");
            require(!keys.update(mask, 0, true).held && !keys.update(mask, 10, true).button,
                    "optional pickup");
        }
        const SCDisplay left{-1600, -80, 1600, 900}, right{0, 0, 1920, 1040};
        LivingScreens map;
        map.add(left, 0, false);
        map.add(right, 1, true);
        require(map.count == 1 && map.displayAt({-120, 0}) == 0, "negative origins");
        require(map.displayAt({0, 100}) < 0 && map.displayAt({-2, 820}) < 0, "exclusive limits");
        require(!map.contains({-90, 100, 180, 180}), "one side is blocked");
        require(map.contains({-1600, -80, 300, 200}), "inside safe display");
        require(!map.contains({-130, -160, 120, 110}), "partial off-display extent");
        map.add({1, 1, 0, 0}, 2, false);
        require(map.count == 1, "reject empty");
        for (int i = 1; i <= 12; ++i)
            map.add({i * 2000., 0., 1920, 1080}, i, false);
        require(map.count == 8 && map.indices[7] == 7, "limit screen input");
        require(liveDelay(false, false, false, 0) >= .1, "no idle spin");
        require(liveDelay(true, true, true, 0) >= 1. / 30., "reduced animation cap");
        require(liveDelay(true, false, false, 0) >= 1. / 60., "60Hz ceiling");
        std::printf("PASS %d preview interlocks, safe screens, button boundaries and pacing checks\n",
                    checks);
    } catch (const std::exception &e) {
        std::fprintf(stderr, "FAIL after %d %s\n", checks, e.what());
        return 1;
    }
}
