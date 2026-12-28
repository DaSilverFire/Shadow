// In-memory routes with real movement models, the production pose sampler,
// and offscreen Direct3D targets. Does not touch the desktop or change settings.
void checkPerformances(Studio &studio, const fs::path &out) {
    test(sc_roam_meme_count() == 28, "twenty-eight shared performances");
    constexpr SCDisplay work{-1350, -60, 1350, 896};
    constexpr SCPoint center{-657, 485};
    constexpr double size = 108;
    std::set<std::string> names;
    int total = 0;
    for (auto family : families) {
        const auto base = CatFile::named(speciesInfo(family).favorite)->open();
        test(bool(base) && base->movement() == family, "load the movement model");
        std::set<int> acts;
        for (int n = 1; n <= sc_roam_meme_count(); ++n) {
            if (sc_roam_meme_species(n) != int(family))
                continue;
            acts.insert(n);
            test(*sc_roam_meme_name(n) && names.insert(sc_roam_meme_name(n)).second, "unique act name");
        }
        constexpr int counts[] = {6, 6, 3, 3, 3, 3, 2, 2};
        static_assert(std::size(counts) == SCSpeciesCount);
        test(int(acts.size()) == counts[family], "menu size for this family");
        Wander route(782);
        route.setPet(base->name);
        auto reset = [&](RoamSettings options = {}, bool tricks = true) {
            route.start(work, size, center, .22, base->motion(), options, tricks);
        };
        auto step = [&](RoamSettings s = {}, bool tricks = true, std::optional<SCPoint> visitor = {}) {
            ++frames;
            return route.advance(1. / 60, 1., center, s, tricks, visitor);
        };
        test(!route.tryMeme(), "no invitations on a stopped route");
        for (int id = 1; id <= sc_roam_meme_count(); ++id) {
            reset();
            test(route.tryMeme(id) == acts.contains(id), "filter by movement family");
        }
        std::set<int> cycled;
        for (size_t k = 0; k < acts.size(); ++k) {
            reset();
            test(route.tryMeme(), "cycle survives a preview restart");
            cycled.insert(step().meme);
        }
        test(cycled == acts, "every family preview appears exactly once");

        constexpr int width = 252, height = 218, columns = 5;
        const Size canvasSize{width * columns, height * int(acts.size())};
        auto canvas = studio.canvas(canvasSize);
        test(bool(canvas), "act canvas");
        studio.clear(*canvas, {.14f, .13f, .18f, 1});
        Ui ui(studio);
        ui.begin(*canvas, 1, 1, {});
        std::unique_ptr<SCCompanion, decltype(&sc_destroy)> engine(sc_create(183), sc_destroy);
        sc_use_model(engine.get(), base->motion());
        double time = 0;
        int row = 0;
        for (int id : acts) {
            reset();
            test(route.tryMeme(id), "a named act can be requested");
            int count = 0, marks = 0, active = 0, next = 0;
            Hearing sounds;
            int accents = 0;
            constexpr int newActs[] = {17, 19, 25, 26, 27, 28};
            constexpr int hits[] = {5, 3, 2, 3, 3, 2};
            const auto mapped = std::find(std::begin(newActs), std::end(newActs), id);
            const int offset = int(mapped - newActs);
            const int gesture = mapped == std::end(newActs) ? SCFlourishNone : SCFlourishCheer + offset;
            double prior = 0;
            while (++count < 280) {
                const auto f = step();
                if (!f.meme)
                    break;
                test(f.meme == id && f.move == Wander::Watch && f.clip == SCIdle && !f.item && !f.ledge &&
                     !f.resting(), "Watch performs at animation speed without an extra toy");
                test(std::abs(f.memeSide) == 1 && f.memePhase >= prior && f.memePhase <= 1 &&
                     gap(f.anchor, center) < .001, "timing and anchor");
                prior = f.memePhase;
                active += prior > 0 && prior < 1;
                SCPortrait pose{};
                time += 1. / 60;
                auto output = poseWander(engine.get(), f, sc_defaults(), time, pose);
                double phase = -1;
                const auto cue = sc_motion_progress(engine.get(), &phase);
                test(cue == gesture && (!cue || std::abs(phase - f.memePhase) < 1e-6), "same contact clock as its wearable");
                if (sounds.accent(cue, phase) != Noise::None)
                    ++accents;
                test(sounds.accent(cue, phase) == Noise::None, "duplicate Free Roam frame is quiet");
                test(pose.boneCount == 48 && pose.markCount >= 0 && pose.markCount <= SCMarkLimit &&
                     output.anchor.x == pose.anchor.x && output.anchor.y == pose.anchor.y, "pose for the right rig");
                for (int k = 0; k < pose.markCount; ++k) {
                    const auto &a = pose.marks[k];
                    test(a.kind >= 0 && a.kind < SCMarkKindCount && a.alpha > 0 && a.alpha <= 1 && a.size > 0 &&
                         std::isfinite(a.at.x + a.at.y + a.angle + a.squash), "valid timed sign");
                }
                marks += pose.markCount;
                if (next < columns && prior >= .10 + next * .19) {
                    const Box slot{double(width * next++), double(row * height), width, height};
                    ui.fill(slot.in(3), with(row % 2 ? Tone{.96, .78, .54} : Tone{.73, .81, .98}), 10);
                    test(drawWander(ui, *base, pose, f, {slot.middle().x, slot.bottom() - 56}, slot.in(4)),
                         "draw movement and timed signs");
                }
            }
            test(accents == (gesture ? hits[offset] : 0), "all Free Roam contacts fired exactly once");
            const auto duration = sc_roam_meme_seconds(id);
            test(prior == 1 && count < 280 && next == columns && std::abs(active / 60. - duration) < .021 &&
                 marks > 0, "complete the act with its own duration and signs");
            std::printf("Act %d %s %.2f seconds, %d frames, %d timed signs\n", id, sc_roam_meme_name(id),
                        duration, count - 1, marks);
            ++row;
            ++total;
            for (int stop = 0; stop < 6; ++stop) {
                reset();
                test(route.tryMeme(id), "interruptible performance");
                for (int j = 0; j < 55; ++j)
                    test(step().meme == id, "playing before interruption");
                RoamSettings settings;
                if (stop == 0)
                    settings.memes = false;
                if (stop == 1)
                    settings.enabled = false;
                if (stop == 4)
                    route.tryMove(Wander::Chase, SCRoamFeather);
                if (stop == 5)
                    route.stop();
                const auto after = step(settings, stop != 2, stop == 3 ? std::optional(center) : std::nullopt);
                test(!after.meme && !after.memePhase && !after.memeSide, "stop, opt-out, visitor or replacement clears act");
                if (stop == 4)
                    test(after.item == SCRoamFeather, "requested toy takes over");
                if (stop < 3 || stop == 5)
                    test(!route.tryMeme(id), "no new performance while disabled");
            }
        }
        vector<uint8_t> pixels(size_t(canvasSize.wide) * canvasSize.high * 4);
        test(ui.end() && studio.read(*canvas, canvasSize, pixels.data(), canvasSize.wide * 4), "read back acts");
        test(encode((out / (base->name + L"-acts.png")).wstring(), pixels.data(), canvasSize.wide,
                    canvasSize.high), "save offscreen poses");

        // These automatic trips use the Windows host's bag and planner, independent of previews.
        for (int hz : {12, 30, 60, 120}) {
            Wander autoRoute(41191);
            autoRoute.start(work, size, center, .2, base->motion());
            std::set<int> seen;
            int cycles = 0, last = 0, prior = 0;
            bool playing = false, sleeping = false, hidden = false;
            for (int i = 0; i < 600 * hz; ++i) {
                ++frames;
                const auto f = autoRoute.advance(1. / hz, 1., center, {}, true);
                if (f.meme && f.meme != prior) {
                    test(acts.contains(f.meme) && last != f.meme && seen.insert(f.meme).second,
                         "no repeated or wrong-family automatic act");
                    if (seen == acts) {
                        ++cycles;
                        seen.clear();
                    }
                    last = f.meme;
                }
                prior = f.meme;
                playing |= f.item != 0;
                sleeping |= f.clip == SCSleep;
                hidden |= f.move == SCRoamUnder;
            }
            test(cycles >= 3 && playing && sleeping && hidden, "acts coexist with toys, naps and wallpaper");
            autoRoute.start(work, size, center, .2, base->motion());
            autoRoute.tryMove(Wander::Jump);
            test(autoRoute.advance(1. / hz, 1, center, {}, true).move == SCRoamJump && autoRoute.tryMeme(),
                 "defer an invitation in midair");
            bool landed = false;
            for (int i = 0; i < hz * 3; ++i) {
                const auto f = autoRoute.advance(1. / hz, 1, center, {}, true);
                ++frames;
                if (f.meme) {
                    landed = !f.air && !f.ledge && f.move == SCRoamWatch;
                    break;
                }
            }
            test(landed, "land before performing");
        }

        // A body from another family must still use the requested movement.
        Profile profile;
        profile.movement = families[(int(family) + 1) % std::size(families)];
        const auto other = customized(base, profile, {});
        route.start(work, size, center, .2, other->motion());
        test(!route.tryMeme(*acts.begin()) && route.tryMeme(), "mixed movement rejects body's acts");
        const auto f = step();
        test(f.meme && sc_roam_meme_species(f.meme) == int(*profile.movement), "movement owns the act");
        sc_use_model(engine.get(), other->motion());
        SCPortrait pose{};
        poseWander(engine.get(), f, sc_defaults(), 1, pose);
        test(pose.boneCount == 48, "mixed movement pose");
    }
    test(total == 28, "all twenty-eight performances sampled");
    std::puts("28 performances, 8 movement families, 4 refresh rates, 6 kinds of interruption and mixed rigs passed");
}
