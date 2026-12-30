#pragma once
#include "LivingRoomChecks.hpp"
#include "LivingGuestStore.hpp"
#include "PetJson.hpp"
#include <chrono>
#include <psapi.h>
namespace win::living_tests {

inline void roster(const wstring &folder, const wstring &creator, HKEY root) {
    Proof c;
    c.check(root && root != HKEY_CURRENT_USER, "redirected test root");
    Prefs p;
    p.modelDirectory = folder;
    auto &l = p.living;
    c.check(!l.enabled && !l.button && !l.pointerPlay && l.residents[0].empty() && l.residents[1].empty() &&
                l.furniture.size() == 2,
            "safe defaults");
    const wstring primary = p.cat;
    const auto stamp = win::now();
    c.check(!l.invite(p, 0, p.cat, 0, stamp) && !l.invite(p, 1, L"missing", 0, stamp) &&
                !l.invite(p, 2, L"Biscuit", 0, stamp) && !l.invite(p, 1, L"Biscuit", 1, stamp),
            "invalid selection");
    Profile made;
    made.base = L"Shadow";
    made.nickname = L"Catkin";
    made.made = 72;
    made.finish.eyes = 0x55ff00;
    made.movement = SCSpeciesOtter;
    const auto local = Prefs::newId();
    p.keep(local, made);
    c.check(l.invite(p, 0, local, 0, stamp) && l.invite(p, 1, L"Clover", 0, stamp),
            "saved and catalog companions");
    c.check(!l.invite(p, 0, L"Clover", 5, stamp) && p.protects(L"Clover") && p.cat == primary,
            "no duplicate, primary retained and removal protected");
    for (int n : {5, 15, 30, 60}) {
        c.check(l.invite(p, 0, L"Biscuit", n, stamp), "timed resident");
        c.check(l.occupant(0, stamp + n * 60 - .02) == L"Biscuit" &&
                    l.visitors[0].minutesLeft(stamp) == n,
                "visit lasts to deadline");
        c.check(l.expire(stamp + n * 60) && l.occupant(0, stamp + n * 60) == local,
                "visit restores previous companion");
    }
    for (int m = SCLiveNatural; m <= SCLiveCurious; ++m) {
        c.check(l.personality(local, m) && l.personality(local) == m && !l.personality(local, m + 32),
                "temperament bound to exact pet");
    }
    for (int i = 2; i < SCLivePropLimit; ++i) {
        const auto index = l.place(i % 6 + 1, i % 3, .05 + .07 * i, .60);
        c.check(index == i, "12 furniture positions");
        l.furniture[i].perch = i % 2;
    }
    c.check(l.place(1, 0, .2, .4) < 0, "furniture ceiling");
    l.pointerPlay = true;
    l.enabled = true;
    l.button = 4;
    auto bytes = l.encode();
    const auto reopen = LivingSetup::decode(bytes);
    c.check(reopen && reopen->enabled && reopen->encode() == bytes, "preferences exact round trip");
    auto legacy = exchange::Json::parse(bytes);
    legacy.erase("enabled");
    const auto prior = legacy.dump();
    const auto old = LivingSetup::decode({prior.begin(), prior.end()});
    c.check(old && !old->enabled && old->residents == l.residents, "earlier room never opts in");
    legacy["enabled"] = 1;
    const auto wrong = legacy.dump();
    c.check(!LivingSetup::decode({wrong.begin(), wrong.end()}), "reject nonboolean activation");
    for (size_t n = 0; n < bytes.size(); n += 11)
        c.check(!LivingSetup::decode({bytes.data(), bytes.data() + n}), "reject truncated record");
    const auto invalid = [&](auto edit) {
        auto value = exchange::Json::parse(bytes);
        edit(value);
        const auto raw = value.dump();
        c.check(!LivingSetup::decode({raw.begin(), raw.end()}), "reject invalid choices");
    };
    invalid([](auto &j) { j["button"] = 6; });
    invalid([](auto &j) { j["members"][1] = j["members"][0]; });
    invalid([](auto &j) { j["members"][0] = "../pet"; });
    invalid([](auto &j) { j["items"][0][3] = -.01; });
    invalid([](auto &j) { j["items"][0][5] = 201; });
    invalid([](auto &j) { j["items"][1][0] = j["items"][0][0]; });
    invalid([](auto &j) { j["items"].push_back(j["items"][0]); });
    invalid([](auto &j) { j["personalities"]["Shadow"] = 32; });
    invalid([](auto &j) { j["returns"] = "not a schedule"; });
    invalid([](auto &j) { j["returns"] = {{0, 5, 1, 0, "", "../other"}}; });
    invalid([](auto &j) { j["returns"] = {{-1, 5, 1, 0, "Shadow", ""}}; });
    invalid([](auto &j) { j["returns"] = {{0, 1, 1, 0, "Biscuit", ""}}; });
    invalid([](auto &j) { j["returns"] = {{0, 5, 1, 0, "Biscuit", ""}, {1, 5, 1, 0, "Biscuit", ""}}; });
    p.save();
    auto reloaded = Prefs::load();
    c.check(reloaded.living.encode() == bytes && reloaded.profile(local) == p.profile(local),
            "durable settings and local pet");
    LivingScene scene(301);
    scene.petsReady(true);
    LivingFrame f;
    f.add({0, 0, 1200, 780}, 0, 1);
    f.pointer = {600, 400};
    f.now = stamp;
    scene.step(p, f);
    c.check(scene.cat(1) && scene.cat(1)->movement() == SCSpeciesOtter &&
                scene.cat(1)->finish == p.profile(local).finish && scene.identity(1) == local,
            "custom look and actor");
    const auto source = std::filesystem::path(creator) / L"Details";
    int tested = 0;
    for (const auto &item : std::filesystem::directory_iterator(source)) {
        if (item.path().extension() != L".shadowpet")
            continue;
        auto pet = exchange::importPet(item.path().wstring(), p);
        c.check(pet.pet && pet.profile.finish.creator->recipeVersion() == 4, "v4 guest parsed");
        c.check(!l.guest(0, pet.pet, pet.profile.nickname, 0, stamp),
                "a file can never be a permanent guest");
        c.check(l.guest(0, pet.pet, pet.profile.nickname, 5, stamp), "timed visit from file");
        f.now = stamp + .6;
        scene.step(p, f);
        c.check(scene.cat(1) == pet.pet && scene.identity(1).starts_with(L"guest-") &&
                    scene.cat(1)->finish == pet.profile.finish,
                "use unchanged imported appearance");
        c.check(l.personality(scene.identity(1), SCLiveLazy) && l.encode() == bytes,
                "no file, name or personality is persisted");
        p.save();
        const auto other = Prefs::load();
        c.check(other.living.encode() == bytes && other.living.visitors[0].id.empty() &&
                    other.made().size() == 1,
                "real preferences exclude all guests");
        auto repeat = l;
        auto &v = repeat.visitors[0];
        v.recipe = std::make_shared<PetDraft>(pet);
        c.check(repeat.schedule(0, 5, true, stamp, folder, 1000000), "opt in to return visits");
        const auto token = v.token;
        c.check(LivingGuestStore::valid(token) && v.active(stamp + 299) && !v.active(stamp + 300) &&
                    !v.active(stamp + 1199) && v.active(stamp + 1200) &&
                    v.minutesLeft(stamp + 300) == 15 && v.minutesLeft(stamp + 1200) == 5 &&
                    repeat.occupant(0, stamp + 500) == local && repeat.nextExpiry(stamp + 400) == 800 &&
                    !repeat.expire(stamp + 500),
                "away slot restored and next return exact");
        c.check(!repeat.invite(p, 0, L"Biscuit", 5, stamp) &&
                    !repeat.guest(0, pet.pet, L"No replacement", 15, stamp),
                "no orphaned guest copies");
        const auto serial = repeat.encode();
        const std::string data(serial.begin(), serial.end());
        c.check(data.find(narrow(folder)) == std::string::npos &&
                    data.find(narrow(pet.profile.nickname)) == std::string::npos,
                "no source or nickname");
        auto back = LivingSetup::decode(serial);
        c.check(back && back->encode() == serial, "repeat preferences exact");
        back->resume(p, stamp, folder, 1000712);
        const auto &loaded = back->visitors[0];
        c.check(loaded.pet && loaded.pet->finish == pet.profile.finish &&
                    loaded.temperament == SCLiveLazy && !loaded.active(stamp) &&
                    loaded.active(stamp + 488) && !loaded.active(stamp + 788),
                "restore timed visitor");
        c.check(back->schedule(0, 15, true, stamp, folder, 1000712) && loaded.token == token &&
                    loaded.minutesLeft(stamp) == 15,
                "reschedule in place");
        c.check(back->schedule(0, 5, false, stamp, folder, 1000712) && loaded.token.empty() &&
                    loaded.active(stamp) && back->encode() == bytes &&
                    !std::filesystem::exists(std::filesystem::path(folder) / L"Visitors" /
                                             (token + L".shadowpet")) &&
                    std::filesystem::exists(item.path()),
                "remove only the private recipe");
        f.now = stamp + 300.1;
        l.expire(f.now);
        scene.step(p, f);
        c.check(scene.identity(1) == local && scene.cat(1)->movement() == SCSpeciesOtter,
                "restore local companion");
        ++tested;
    }
    c.check(tested == 4, "all starter guests");
    p.choose(L"Clover");
    c.check(p.cat == L"Clover" && l.residents[1] == primary, "swapping the primary retains the old one");
    p.remove(local);
    c.check(l.residents[0].empty() && !l.temperaments.contains(local), "deleted pet released");
    l.dismiss(1);
    c.check(l.residents[1].empty(), "send home");
    std::printf("PASS %d roster, real isolated profile, 4 file visitors, expiry, custom motion, 12 "
                "items and malformed records\n",
                c.checks);
}

struct Model : Proof {
    Prefs prefs;
    LivingFrame in;
    LivingScene scene{953};
    int frames = 0;
    Model() {
        in.now = 100.;
        in.add({0., 0., 1030., 680.}, 0, 1.);
        in.pointer = {439., 460.};
        in.size = 78.;
        in.windows = {{13, {150., 320., 470., 180.}, 1}, {21, {673., 405., 280., 195.}, 1}};
        scene.petsReady(true);
        prefs.living.spontaneous = false;
        prefs.living.pointerPlay = true;
        prefs.living.residents = {L"Biscuit", L"Clover"};
        prefs.living.furniture.clear();
        prefs.tricks = false;
    }
    void step(double dt = 1. / 60.) {
        in.now += dt;
        auto wait = scene.step(prefs, in);
        in.touch.pressed = 0;
        check(std::isfinite(wait) && wait >= 0, "finite next step");
        ++frames;
        if (in.paused) {
            check(!scene.count(), "pause clears all");
            return;
        }
        for (int i = 0; i < 3; ++i) {
            const auto &actor = scene.actors[i];
            const auto &photo = scene.pose(i);
            const auto &pose = scene.drawing(i);
            if (!actor.visible)
                continue;
            check(scene.cat(i) && pose.boneCount > 0, "actor rig");
            check(actor.opacity >= 0 && actor.opacity <= 1 && in.screens.displayAt(actor.anchor) >= 0,
                  "safe screen");
            check(std::abs(photo.anchor.x - actor.anchor.x) < .01 &&
                      (scene.lowerEdge(i) || std::abs(photo.anchor.y - actor.anchor.y) < .01),
                  "lift applied once");
            if (!i && !actor.driven)
                check(photo.hotspot.x == in.pointer.x && photo.hotspot.y == in.pointer.y,
                      "accurate hotspot");
            check(std::isfinite(pose.span) && pose.span > 0 && std::isfinite(actor.yaw),
                  "valid projection");
        }
    }
    void warm(int frames = 35) {
        for (int i = 0; i < frames; ++i)
            step();
    }
    void fresh() {
        scene.reset();
        in.touch = {};
        in.paused = false;
        in.pointerActive = true;
        in.pointer = {439., 460.};
        warm();
    }
    void shelves() {
        const auto original = in.windows;
        prefs.living.furniture.clear();
        check(prefs.living.place(SCLiveFoodItem, 0, .38, .47) == 0, "start with a pinned bowl");
        prefs.living.furniture[0].perch = true;
        in.windows.clear();
        fresh();
        const auto &bowl = scene.props[0];
        check(bowl.visible && !bowl.ledge, "waiting for a window");
        in.windows = original;
        step();
        check(bowl.ledge == original[0].key, "acquire a ledge that appears after placement");
        prefs.living.windows = false;
        step();
        check(!bowl.ledge && !scene.items[0].ledge, "release ledge when disabled");
        prefs.living.windows = true;
        step();
        check(bowl.ledge == original[0].key, "restore pinned furniture after re-enabling ledges");
        double start = bowl.anchor.x;
        for (int i = 0; i < 9; ++i) {
            in.windows[0].box.left += 4;
            step();
        }
        check(bowl.ledge == original[0].key && std::abs(bowl.anchor.x - start - 36) < .01,
              "pinned bowl rides a dragged ledge");
        in.windows[0].key = 76;
        step();
        check(bowl.ledge == 76 && !bowl.falling,
              "replacement at exactly the same height catches the bowl");
        warm(5);
        in.windows[0].key = 77;
        in.windows[0].box.top -= 110;
        step();
        check(bowl.falling && !bowl.ledge, "a higher ledge cannot intercept the start of a fall");
        for (int j = 0; j < 120 && bowl.falling; ++j) {
            check(!bowl.ledge, "no reassignment in flight");
            step();
        }
        warm(45);
        check(bowl.ledge == 77, "acquire the replacement after landing");
        in.windows = original;
        prefs.living.furniture.clear();
        std::puts("PASS late windows, ledge switch, no reattachment in flight and repin after landing");
    }
    void events() {
        for (int event = 1; event < SCLiveEventCount; ++event) {
            prefs.living.furniture.clear();
            const int actor = event == SCLiveDizzy ? 1 : 0;
            unsigned prop = 0;
            if (event == SCLiveKnock || (event >= SCLiveBoxNap && event <= SCLiveToy)) {
                const int which = event == SCLiveKnock    ? SCLiveFoodItem
                                  : event == SCLiveBoxNap ? SCLiveBoxItem
                                                          : event - SCLiveBed + 1;
                prefs.living.place(which, 0, event == SCLiveKnock ? .45 : .58,
                                   event == SCLiveKnock ? .471 : .80);
                prefs.living.furniture.front().perch = event == SCLiveKnock;
                prop = prefs.living.furniture.front().key;
            }
            fresh();
            scene.request(event, actor, -1, prop);
            bool played = false, drop = false, box = false, jumped = false;
            int ticks = 0;
            for (; ticks < 1080; ++ticks) {
                step();
                const auto &a = scene.actors[actor];
                if (a.event == SCLiveJump)
                    jumped = true;
                if (a.event == event) {
                    played = true;
                    if (event == SCLiveLedgePeek || event == SCLiveBalance)
                        check(jumped && a.ledge != 0, "jump reached its window first");
                    if (event == SCLiveLedgePeek) {
                        const double phase = a.eventPhase;
                        const double dip = ramp(.465,.61,phase) * (1. - ramp(.827,.982,phase));
                        const auto clip = scene.lowerEdge(actor);
                        check((dip > 0.) == bool(clip) && (!clip || *clip == a.anchor.y),
                              "peek only behind its own ledge");
                        const double projected = a.anchor.y + .30 * a.size * dip;
                        check(std::abs(scene.pose(actor).anchor.y - projected)<.01 &&
                              std::abs(scene.drawing(actor).anchor.y - projected)<.01,
                              "peek pose and portrait agree");
                    }
                    if (event == SCLiveClimb || event == SCLiveSlide)
                        check(a.ledge && (event == SCLiveClimb || jumped), "valid climbing or sliding edge");
                    if (event == SCLiveHighFive || event == SCLiveLeapfrog ||
                        event == SCLiveBoop || event == SCLiveDuet) {
                        check(a.partner > 0 && a.partner < SCLivePetLimit, "paired event has partner");
                        const auto &mate = scene.actors[a.partner];
                        check(a.lead && mate.partner == actor && mate.event == event &&
                              std::abs(a.eventPhase - mate.eventPhase) < .0001, "paired movement in sync");
                    }
                    if (event == SCLiveBoxNap && a.eventPhase > .24 && a.eventPhase < .70) {
                        const auto edge = scene.lowerEdge(actor);
                        check(edge && *edge < scene.props[0].anchor.y + .055 * scene.props[0].size &&
                                  scene.pose(actor).anchor.y < *edge,
                              "box fully contains paws at rest");
                        box = true;
                    }
                } else if (played && event != SCLiveKnock)
                    break;
                if (event == SCLiveKnock && scene.props[0].falling)
                    drop = true;
                if (drop && !scene.props[0].falling && played)
                    break;
            }
            std::printf("Event %d %s seen %d ticks %d\n", event,
                        narrow(LivingArt::action(event)).c_str(), int(played), ticks);
            check(played, "missing demonstration " + std::to_string(event));
            if (event == SCLiveKnock)
                check(drop, "cat knocked item off");
            if (event == SCLiveBoxNap)
                check(box, "box contact");
        }
        std::puts("PASS all 34 forced events with projected actors");
    }
    void walls() {
        const auto original = in.windows;
        prefs.living.furniture.clear();
        for (const int event : {SCLiveClimb, SCLiveSlide}) {
            for (const bool left : {false,true}) {
                // Flush one side to the work-area boundary so the engine
                // must choose the opposite edge rather than the nearer one.
                in.windows = {{427, {left ? 420. : 0., 250., 610., 195.}, 1}};
                fresh();
                scene.request(event,0);
                for (int n=0; n<500; ++n) {
                    step();
                    if (scene.actors[0].event==event && scene.actors[0].eventPhase>.38) break;
                }
                const auto &a=scene.actors[0];
                check(a.event==event && a.ledge==427 && (a.side>0)==left, "open side selected");
                const auto start=a.anchor;
                in.windows.front().box.left+=left ? -14. : 14.;
                step();
                check(a.event==event && a.ledge==427 &&
                      std::abs(a.anchor.x - start.x - (left ? -14. : 14.))<.02,
                      "carry the climbing pet with its own window");
                in.windows.clear();
                step();
                check(!a.ledge && a.event==SCLiveFall, "close releases the edge");
                warm(72);
                check(!a.ledge && !scene.lowerEdge(0), "removed window leaves no clip");
            }
        }
        in.windows = original;
        std::puts("PASS climb and slide on both sides, moving and closing windows");
    }
    void encounters() {
        const auto original = prefs.living;
        prefs.living.furniture.clear();
        prefs.living.pointerPlay = false;
        prefs.living.spontaneous = true;
        prefs.living.windows = true;
        in.hour = 19;
        const auto saved = prefs.living.encode();
        fresh();
        std::set<int> seen;
        int shared = 0;
        for (int i=0; i<36000; ++i) {
            step(1./24.);
            const auto &cast = scene.actors;
            for (int j=0; j<3; ++j) {
                const auto &a = cast[j];
                if (!a.visible || !a.lead || a.eventPhase < .40 || a.eventPhase > .60) continue;
                if (a.event == SCLiveClimb || a.event == SCLiveSlide) {
                    check(a.ledge != 0, "spontaneous window contact");
                    seen.insert(a.event);
                }
                if (a.event == SCLiveDuet || a.event == SCLiveBoop || a.event == SCLiveHighFive ||
                    a.event == SCLiveLeapfrog || a.event == SCLiveTag) {
                    check(a.partner>=0 && a.partner<3 && a.partner!=j, "automatic partner");
                    const auto &mate = cast[a.partner];
                    check(mate.visible && mate.event==a.event && mate.partner==j &&
                          std::abs(a.eventPhase-mate.eventPhase)<.0001, "automatic pair in sync");
                    ++shared;
                    seen.insert(a.event);
                }
            }
            if (seen.size()==7) break;
        }
        for (const auto event : seen)
            std::printf("Automatic %s\n", narrow(LivingArt::action(event)).c_str());
        check(seen.size()==7 && shared>0,"two window and five friend activities occur spontaneously");
        check(saved==prefs.living.encode(), "automatic play does not teach a preference");
        prefs.living.spontaneous=false;
        prefs.living.windows=false;
        fresh();
        for (int i=0; i<600; ++i) {
            step(1./24.);
            for (const auto &a:scene.actors)
                check(!a.event, "no activity with windows and spontaneous play off");
        }
        in.hour.reset();
        prefs.living=original;
        std::puts("PASS two automatic window activities, five paired games and quiet controls");
    }
    void gestures() {
        const auto old = prefs.living;
        prefs.living.windows = false;
        for (int e : {SCLivePounce, SCLiveOrbit}) {
            for (int mode=0;mode<6;++mode) {
                prefs.living.pointerPlay = mode != 1;
                in.reduced = mode == 2;
                in.allowPointerPlay = mode != 3;
                in.dragging = mode == 4;
                fresh();
                if (mode == 5) in.touch = {1,0,1};
                bool seen = false;
                for (int i=0;i<=64;++i) {
                    const double t=6.283185307179586*i/60.;
                    in.pointer = {439.+in.size*.94*std::sin(e==SCLivePounce ? 2.9*t : t),
                                  460.+(e==SCLiveOrbit ? in.size*.94*std::cos(t) : 0.)};
                    step();
                    const int actual=scene.actors[0].event;
                    if (actual==SCLivePounce || actual==SCLiveOrbit) {
                        check(mode==0 && actual==e,"opt-in gesture gate");
                        seen=true;
                    }
                }
                check(seen==(mode==0), "gesture result "+std::to_string(e)+" mode "+std::to_string(mode));
                in.touch = {};
                in.allowPointerPlay=true;
                in.dragging = in.reduced = false;
            }
        }
        prefs.living=old;
        std::puts("PASS unforced wiggle and circle, opt-out, reduced, protected, drag and held");
    }
    void edges() {
        prefs.living.furniture.clear();
        fresh();
        scene.request(SCLiveJump, 1);
        for (int i = 0; i < 100 && !scene.actors[1].ledge; ++i)
            step();
        auto &pet = scene.actors[1];
        check(pet.ledge != 0, "land on a window");
        auto index = in.windows[0].key == pet.ledge ? 0 : 1;
        auto start = pet.anchor;
        for (int i = 0; i < 10; ++i) {
            in.windows[index].box.left += 5;
            in.windows[index].box.top -= 2;
            step();
        }
        check(std::abs(pet.anchor.x - start.x - 50) < 5 && std::abs(pet.anchor.y - start.y + 20) < 5,
              "ride moving window");
        in.windows.clear();
        step();
        check(pet.event == SCLiveFall || pet.move == SCLiveAir, "removed ledge causes a fall");
        warm(92);
        check(!pet.ledge, "no stale support");
        in.add({-1600, 0, 1600, 880}, 1, 1.5);
        fresh();
        check(in.screens.displayAt(pet.anchor) == 1, "guest starts on other screen");
        scene.request(SCLiveZoomies, 0);
        bool crossed = false;
        for (int i = 0; i < 600; ++i) {
            step();
            if (scene.actors[0].anchor.x < 0)
                crossed = true;
        }
        check(crossed, "multi-display dash");
        in.screens.count = 1;
        in.pointerActive = false;
        in.pointer = {-400, 300};
        warm();
        for (int i = 0; i < 3; ++i)
            check(!scene.actors[i].visible || scene.actors[i].anchor.x >= 0, "blocked monitor");
        fresh();
        const auto before = scene.actors[1].anchor;
        in.paused = true;
        warm(10);
        in.paused = false;
        step();
        check(std::hypot(before.x - pet.anchor.x, before.y - pet.anchor.y) < 2,
              "guest retained through short pause");
        for (int button = 1; button <= 5; button++) {
            fresh();
            auto held = 1u << (button - 1);
            in.pointer = {pet.anchor.x, pet.anchor.y - pet.size * .37};
            in.touch = {held, held, held};
            step();
            check(pet.event == SCLivePet, "tap");
            warm(26);
            check(pet.event == SCLiveLift, "pickup");
            for (int j = 0; j < 9; ++j) {
                in.pointer.x += 5;
                in.pointer.y -= 6;
                step();
            }
            in.touch = {0, 0, held};
            step();
            check(pet.event == SCLiveToss || pet.move == SCLiveAir, "moving release");
            fresh();
            in.reduced = true;
            in.pointer = {pet.anchor.x, pet.anchor.y - pet.size * .37};
            in.touch = {held, held, held};
            warm(28);
            in.pointer.x += 15;
            step();
            in.touch = {0, 0, held};
            step();
            check(pet.event != SCLiveToss, "reduced motion gentle landing");
            in.reduced = false;
        }
        std::puts("PASS two screens, ledge arrival, riding, fall, zoomies, pause, 5 pickups, releases "
                  "and reduced motion");
    }
};
inline void simulate() {
    Model ambient;
    ambient.encounters();
    Model m;
    m.shelves();
    m.events();
    m.walls();
    m.gestures();
    m.edges();
    std::printf("PASS %d simulation frames, %d adapter checks\n", m.frames + ambient.frames, m.checks + ambient.checks);
}
} // namespace win::living_tests
