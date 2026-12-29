// The mouse protocol uses the same 59 input slots. Each puppet supplies
// different movements, Action names, effects, sounds and speech.
#include "Follow.hpp"
#include "Model.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>

namespace {
struct Take {
    SCCompanion *engine = sc_create(41);
    SCInput in{};
    SCOptions opt = sc_defaults();
    double dt;
    Take(const SCModel *m, bool bubbles = true, int rate = 60) : dt(1. / rate) {
        sc_use_model(engine, m);
        sc_dog_bubbles(engine, bubbles);
        sc_cursor_mode(engine, 2);
        sc_nap_after(engine, 60);
        opt.idleDelay = 15;
        in.pointer = {500, 400};
        in.screen = {0, 0, 1100, 800};
        in.scale = 1;
        for (int i = 0; i < 2 * rate / 3; ++i)
            tick();
    }
    ~Take() { sc_destroy(engine); }
    SCOutput tick() {
        in.now += dt;
        const auto f = sc_step(engine, opt, in);
        assert(f.hotspot.x == in.pointer.x && f.hotspot.y == in.pointer.y);
        return f;
    }
};

int affection(const SCModel *m) {
    constexpr int cues[] = {SCVoicePurr,   SCVoicePant,  SCVoiceChuckle, SCVoiceThump,   SCVoiceTrill,
                            SCVoicePatter, SCVoicePeep,  SCVoiceRustle,  SCVoiceTwitter, SCVoiceRustle,
                            SCVoicePeep,   SCVoiceTrill, SCVoiceHuff,    SCVoiceHum};
    static_assert(std::size(cues) == SCSpeciesCount);
    return cues[sc_model_species(m)];
}

int voiceCue(const SCModel *m) {
    constexpr int cues[] = {SCVoiceMeow,    SCVoiceBark,    SCVoiceYip,  SCVoiceSniff,   SCVoiceTwitter,
                            SCVoiceChitter, SCVoiceWhistle, SCVoiceDook, SCVoiceChitter, SCVoiceSniff,
                            SCVoiceTwitter, SCVoiceWhistle, SCVoiceHowl, SCVoiceGrunt};
    static_assert(std::size(cues) == SCSpeciesCount);
    return cues[sc_model_species(m)];
}

void reaction(const SCModel *m) {
    const bool dog = sc_model_is_dog(m);
    const auto name = [&](int id) { return std::string(sc_model_clip(m, id).title); };
    const bool wild = m->species != SCSpeciesDog && m->species != SCSpeciesCat;
    if (m->species >= SCSpeciesSquirrel) {
        // The small paws and the bushy tails all share the canine bind.
        // The names, voice and reaction must come from the species field.
        static constexpr const char *names[][6] = {
            {"Listen for acorns", "Tree steps", "Branch bound", "Snack stash", "Chitter", "Nest nap"},
            {"Sniff the trail", "Plume walk", "Scurry", "Nose lean", "Sniff", "Burrow nap"},
            {"Cheek twitch", "Tiny steps", "Wheel dash", "Cheek rub", "Peep", "Nest snooze"},
            {"Whisker twitch", "Waddle", "Popcorn run", "Chin scritch", "Wheek", "Haystack nap"},
            {"Catch a scent", "Trail walk", "Loping run", "Pack greeting", "Howl", "Den sleep"},
            {"Sniff for honey", "Lumber", "Gallop", "Bear hug", "Grunt", "Winter nap"},
        };
        constexpr int slots[] = {SCIdle, SCWalk, SCRun, SCPurr, SCMeow, SCSleep};
        static_assert(std::size(names) == SCSpeciesCount - SCSpeciesSquirrel);
        static_assert(std::size(slots) == std::size(names[0]));
        assert(m->speciesVersion && dog && wild);
        for (size_t i = 0; i < std::size(slots); ++i) {
            const auto clip = sc_model_clip(m, slots[i]);
            assert(std::string(clip.title) == names[m->species - SCSpeciesSquirrel][i]);
            assert(clip.seconds == sc_clip(slots[i]).seconds);
        }
        assert(name(SCGroom) == "Wash face" && name(SCKnead) == "Gather a treat");
        assert(name(SCLoading) == "Watch the circle" && name(SCTailChase) == "Follow a scent");
        assert(name(SCBoop) == "Nose tap");
    } else if (m->species == SCSpeciesOtter || m->species == SCSpeciesFerret) {
        const bool otter = m->species == SCSpeciesOtter;
        assert(name(SCPurr) == (otter ? "Paw cuddle" : "Forehead rub"));
        assert(name(SCMeow) == (otter ? "Whistle" : "Dook"));
        assert(name(SCWalk) == (otter ? "Paddle steps" : "Slither walk"));
        assert(name(SCRun) == (otter ? "River dash" : "Slinky bound"));
    } else if (m->species == SCSpeciesRedPanda || m->species == SCSpeciesRaccoon) {
        const bool panda = m->species == SCSpeciesRedPanda;
        assert(name(SCPurr) == (panda ? "Branch hug" : "Paw wash"));
        assert(name(SCMeow) == (panda ? "Twitter" : "Chitter"));
        assert(name(SCWalk) == (panda ? "Waddle" : "Soft steps"));
        assert(name(SCRun) == (panda ? "Loping run" : "Scurry"));
        assert(name(SCGroom) != "Shake off" && name(SCKnead) != "Dig");
    } else if (wild) {
        assert(name(SCPurr) == (dog ? "Cheek nuzzle" : "Forehead nudge"));
        assert(name(SCMeow) == (dog ? "Yip" : "Nose twitch"));
        assert(name(SCWalk) == (dog ? "Light trot" : "Hop"));
        assert(name(SCRun) == (dog ? "Dash" : "Bound"));
        assert(name(SCGroom) != "Wash a paw" && name(SCKnead) != "Make biscuits");
    } else {
        assert(name(SCPurr) == (dog ? "Play bow" : "Purr and knead"));
        assert(name(SCMeow) == (dog ? "Bark" : "Meow"));
        assert(name(SCKnead) == (dog ? "Dig" : "Make biscuits"));
        assert(name(SCGroom) == (dog ? "Shake off" : "Wash a paw"));
        assert(name(SCYarn) == (dog ? "Chase ball" : "Chase yarn"));
    }

    // Genuine back-and-forth mouse samples. The user did not press a
    // performance button. Track the animal all the way through the reply.
    Take take(m);
    int sounds = 0, ticks = 0, sparks = 0, hearts = 0, ripples = 0;
    double turn = 0, bow = 0;
    for (int i = 1; i <= 288; ++i) {
        if (i <= 96)
            take.in.pointer.x = 500 + 22 * std::sin(shadow::tau * 2.4 * i / 60);
        const auto f = take.tick();
        if (f.cue >= 0) {
            assert(f.cue == affection(m));
            ++sounds;
        }
        if (f.clip != SCPurr)
            continue;
        ++ticks;
        const auto p = m->at(SCPurr, f.phase);
        turn = std::max(turn, std::abs(p.turn.z));
        bow = std::max(bow, p.hip.z - p.chest.z);
        SCPortrait picture{};
        sc_portrait(take.engine, &picture);
        for (int j = 0; j < picture.markCount; ++j) {
            sparks += picture.marks[j].kind == SCMarkBolt;
            hearts += picture.marks[j].kind == SCMarkHeart;
            ripples += picture.marks[j].kind == SCMarkRipple;
        }
    }
    assert(sounds == 1 && ticks > 140);
    if (wild) {
        assert(sparks == 0 && ripples == 0 && turn < 10);
    } else if (dog) {
        assert(sparks > 0 && hearts == 0 && ripples == 0);
        assert(turn < 30 && bow > .35);
    } else {
        assert(hearts > 0 && ripples > 0 && sparks == 0);
        assert(turn < 10);
    }
    for (bool ready : {false, true}) {
        Take voice(m, ready);
        sc_request(voice.engine, SCMeow); // the volume changed
        double loud = 0;
        for (int i = 0; i < 82; ++i) {
            const auto f = voice.tick();
            if (i == 0)
                assert(f.cue == voiceCue(m));
            else
                assert(f.cue < 0);
            loud = std::max(loud, f.speech);
        }
        // A renderer with only a "MEOW!" bubble must never label a bark.
        assert(loud == (wild || (dog && !ready) ? 0 : 1));
    }
    std::printf("%s  ·  %s, %s, %s, %s\n", m->name, name(SCPurr).c_str(), name(SCMeow).c_str(),
                name(SCKnead).c_str(), name(SCGroom).c_str());
}

void purr(const SCModel *m) {
    if (m->species != SCSpeciesCat) {
        assert(sc_model_purr(m, 1., nullptr, 0) == 0);
        return;
    }
    for (double speed : {.5, .8, 1., 1.3, 2.}) {
        const int frames = sc_model_purr(m, speed, nullptr, 0);
        assert(frames == std::lround(sc_clip(SCPurr).seconds * SCPurrSampleRate / speed));
        std::vector<int16_t> audio(frames, 101);
        assert(sc_model_purr(m, speed, audio.data(), frames - 1) == frames);
        assert(audio.front() == 101 && audio.back() == 101);
        sc_model_purr(m, speed, audio.data(), frames);
        assert(audio.front() == 0 && audio.back() == 0);
        int high = 0;
        for (int16_t sample : audio)
            high = std::max(high, std::abs(int(sample)));
        assert(high > 500 && high < 4000);
        if (speed == 1)
            assert(!std::memcmp(audio.data(), m->purr, frames * sizeof(int16_t)));
    }
    // Keep stroking past the first breath. A tap must interrupt even a sustained rub.
    Take take(m);
    int calls = 0;
    double most = 0;
    SCPoint where{};
    for (int i = 1; i <= 300; ++i) {
        take.in.pointer.x = 500 + 21 * std::sin(shadow::tau * 2.4 * i / 60);
        const auto f = take.tick();
        if (f.cue == SCVoicePurr) {
            ++calls;
            where = f.anchor;
        }
        if (calls == 2) {
            assert(f.clip == SCPurr);
            most = std::max(most, shadow::distance(where, f.anchor));
        }
    }
    assert(calls == 2 && most < 1.);
    take.in.pressed = SCPrimary;
    const auto interrupted = take.tick();
    assert(interrupted.clip == SCLeft && interrupted.cue < 0 && interrupted.speech == 0);
    take.in.pressed = 0;
    bool hit = false;
    for (int i = 0; i < 14; ++i) {
        const auto f = take.tick();
        if (f.rings[0].age == 0) {
            assert(shadow::distance(f.rings[0].at, f.hotspot) < 1e-6);
            hit = true;
        }
    }
    assert(hit);
}

// Follow a real stroke into the next breaths, through the skin transform
// used by the renderer. A cat keeps his spot. One front paw must
// stay planted as the other rises. A dog should bow once and move on.
void sustained(const SCModel *m, int rate, double speed, double angle) {
    Take take(m, true, rate);
    take.opt.speed = speed;
    const double duration = sc_model_clip(m, SCPurr).seconds / speed;
    int calls = 0;
    double lift[2][2]{};
    const int frames = int((duration * 3.2 + 1.) * rate);
    for (int i = 0; i < frames; ++i) {
        const double stroke = 18. * std::sin(shadow::tau * 2.47 * i / rate);
        take.in.pointer = {500 + std::cos(angle) * stroke, 400 + std::sin(angle) * stroke};
        const auto f = take.tick();
        if (f.cue >= 0) {
            assert(f.cue == affection(m));
            ++calls;
        }
        if (m->species != SCSpeciesCat || calls < 2 || calls > 3)
            continue;
        assert(f.clip == SCPurr);
        if (f.phase < .1 || f.phase > .90)
            continue;
        SCPortrait draw{};
        sc_portrait(take.engine, &draw);
        double ground = 1.;
        for (int side = 0; side < 2; ++side) {
            const int hand = m->rig.hand[side];
            const auto at = m->rig.rest[hand].at;
            const auto *z = draw.skin[hand] + 8;
            const double height = z[0] * at.x + z[1] * at.y + z[2] * at.z + z[3];
            ground = std::min(ground, height);
            if (height > .28 && !lift[calls - 2][side])
                lift[calls - 2][side] = f.phase;
        }
        assert(std::abs(ground - .169) < .003);
    }
    if (m->dog) {
        assert(calls == 1);
        return;
    }
    assert(calls == 4);
    if (m->species == SCSpeciesRabbit)
        return; // two feet planted during the nudge
    for (int breath : {0, 1}) {
        const double first = lift[breath][breath], second = lift[breath][1 - breath];
        assert(first > .09 && first < .20 && second > .56 && second < .74);
    }
}

// A stroke is local to the Pets page. Keep the feet on their mark while
// following the hand, then release both the reaction and the hearts.
void stroke(const SCModel *m, int rate) {
    Take t(m, true, rate);
    sc_pet(t.engine, .5, .5, 0);
    assert(t.tick().clip != SCPurr);
    sc_show(t.engine, 1, {460, 315});
    // The anchor is the rig root. The pointer is at the front paws.
    const auto root = t.tick().anchor;
    int hearts = 0, barks = 0;
    for (int i = 0; i < rate * 4; ++i) {
        const double side = std::sin(shadow::tau * i / rate);
        sc_pet(t.engine, side, .5, i >= rate * 2);
        const auto f = t.tick();
        assert(f.clip == SCPurr);
        if (i == 0 || f.cue != -1)
            assert(f.cue == (sc_model_species(m)==SCSpeciesDog ? SCVoiceBark : affection(m)));
        if (f.cue == SCVoiceBark) ++barks;
        SCPortrait portrait{};
        sc_portrait(t.engine, &portrait);
        assert(std::hypot(portrait.anchor.x - root.x, portrait.anchor.y - root.y) < 1.);
        for (int j = 0; j < portrait.markCount; ++j)
            hearts += portrait.marks[j].kind == SCMarkHeart;
    }
    assert(hearts > rate);
    assert(barks == (sc_model_species(m) == SCSpeciesDog ? 1 : 0));
    // A cat finishes its second breath even when the finger has moved on.
    for (int i = 0; i < rate + (m->dog ? 0 : rate / 2); ++i)
        t.tick();
    assert(t.tick().clip == SCIdle);
    SCPortrait rest{};
    sc_portrait(t.engine, &rest);
    for (int i = 0; i < rest.markCount; ++i)
        assert(rest.marks[i].kind != SCMarkHeart);
}

void switchDuring(const SCModel *a, const SCModel *b) {
    for (int action : {SCPurr, SCMeow, SCKnead, SCGroom}) {
        Take source(a), destination(b);
        sc_request(source.engine, action);
        for (int i = 0; i < 24; ++i)
            source.tick();
        sc_take_over(destination.engine, source.engine, {0, 0});
        sc_use_model(source.engine, b);
        destination.in.now = source.in.now;
        for (auto *view : {&source, &destination}) {
            const auto f = view->tick();
            assert(f.clip != action && f.cue == -1 && f.speech == 0);
            sc_request(view->engine, SCMeow);
            assert(view->tick().cue == voiceCue(b));
        }
    }
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1);
    assert(sc_model_file_is_dog(nullptr) == -1);
    std::array<std::unique_ptr<SCModel>, SCSpeciesCount> families;
    for (int i = 1; i < argc; ++i) {
        auto m = SCModel::open(argv[i]);
        assert(m);
        assert(sc_model_file_is_dog(argv[i]) == int(m->dog));
        assert(sc_model_is_dog_in(m->data, m->size) == int(m->dog));
        assert(sc_model_species(m.get()) == m->species);
        assert(m->species >= SCSpeciesCat && m->species < SCSpeciesCount);
        reaction(m.get());
        purr(m.get());
        for (int rate : {30, 60, 120})
            stroke(m.get(), rate);
        for (int rate : {30, 60, 120})
            for (double speed : {.5, 1., 2.})
                for (double angle : {0., shadow::pi / 4, shadow::pi / 2, -shadow::pi / 6})
                    sustained(m.get(), rate, speed, angle);
        families[sc_model_species(m.get())] = std::move(m);
    }
    for (const auto &a : families)
        for (const auto &b : families)
            if (a && b && a != b)
                switchDuring(a.get(), b.get());
    std::puts("Changed species during four reactions in both directions");
}
