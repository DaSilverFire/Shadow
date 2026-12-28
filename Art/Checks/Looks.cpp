// The creator must not create a second rig or disturb the source model.
#include "Model.hpp"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <vector>

namespace {
using Bytes = std::vector<SCVertex>;

void check(const SCModel &m, int index, const Bytes &base) {
    const auto &mesh = m.mesh;
    const auto size = mesh.vertexCount;
    const size_t count = size_t(size) * sizeof(SCVertex);
    const auto design = sc_look_info(index);
    Bytes out = base;
    const auto fits = [&](int i, int tint, int capacity) {
        return sc_model_look(&m, i, tint, out.data(), capacity);
    };
    assert(!fits(index, -1, size - 1) && !fits(index, -2, size) && !fits(index, 0x1000000, size));
    if (std::strcmp(design.base, m.name) || bool(design.dog) != m.dog) {
        assert(!fits(index, -1, size));
        assert(!std::memcmp(base.data(), out.data(), count));
        return;
    }
    assert(fits(index, -1, size));
    int sculpted = 0, painted = 0;
    for (int k = 0; k < size; ++k) {
        const auto &from = base[k], &v = out[k];
        assert(!std::memcmp(from.bones, v.bones, 4) && !std::memcmp(from.weights, v.weights, 4));
        const auto *s = from.position, *p = v.position;
        for (int j = 0; j < 3; ++j) {
            assert(std::isfinite(p[j]) && std::abs(p[j] - s[j]) < .22);
            if (s[2] < .38)
                assert(p[j] == s[j]);
        }
        for (float c : v.uv)
            assert(std::isfinite(c) && c >= -.2 && c <= 65535);
        sculpted += std::memcmp(from.position, v.position, sizeof(v.position)) != 0;
        painted += std::memcmp(from.uv, v.uv, sizeof(v.uv)) != 0;
    }
    assert(painted > 8000 && sculpted > 1000);
    Bytes made = out;
    assert(fits(index, 0x2299ee, size));
    assert(std::memcmp(made.data(), out.data(), count));
    for (int i = 0; i < size; ++i)
        assert(!std::memcmp(made[i].position, out[i].position, sizeof(out[i].position)));
    assert(fits(index, -1, size) && !std::memcmp(made.data(), out.data(), count));
    assert(!std::memcmp(base.data(), mesh.vertices, count));
    std::printf("  %s on %s · %d fitted vertices, %d colours, original rig and contacts intact\n",
                design.title, m.name, sculpted, painted);
}

void eyes(const SCModel &m) {
    auto picture = [&](int clip, double phase) {
        SCPortrait p{};
        sc_model_portrait(&m, clip, phase, 0., 108, &p);
        return p.face;
    };
    const auto watch = picture(SCListen, .4), run = picture(SCRun, .4);
    assert(watch.pupil > .75 && watch.glint > .85 && run.pupil < -.15);
    assert((run.pupil < -.5) == !m.dog);
    assert(picture(SCMeow, .43).articulation > .5 && run.articulation == 0);
    assert(picture(SCYawn, .5).articulation > .7 && picture(SCGroom, .5).articulation < -.7);
    const auto react = [&](int kind, double at) {
        SCPortrait p{};
        sc_model_flourish(&m, kind, at, 1, .14, 0., 108, &p);
        return p.face;
    };
    if (m.species == SCSpeciesRabbit) {
        // The kiss is an ear fold with two small nose twitches.
        const auto hello = react(SCFlourishKiss,.383);
        assert(hello.jaw > .025 && hello.jaw < .04);
        assert(react(SCFlourishKiss,.617).jaw < .04);
        assert(react(SCFlourishShow,.48).articulation == 0);
    } else if (m.species == SCSpeciesFox) {
        assert(react(SCFlourishKiss,.459).jaw < .1);
        assert(react(SCFlourishKiss,.694).jaw < .1);
        assert(react(SCFlourishShow,.381).jaw > .8);
        assert(react(SCFlourishShow,.557).jaw > .64);
    } else if (m.species == SCSpeciesRedPanda || m.species == SCSpeciesRaccoon ||
               m.species == SCSpeciesOtter || m.species == SCSpeciesFerret) {
        // A closed-mouth kiss with one hand and a short two-beat call.
        assert(react(SCFlourishKiss,.469).jaw < .08);
        assert(react(SCFlourishKiss,.704).jaw < .08);
        const double peak = m.species == SCSpeciesRedPanda ? .44 : .29;
        assert(std::abs(react(SCFlourishShow,.381).jaw-peak) < .03);
        assert(std::abs(react(SCFlourishShow,.563).jaw-.8*peak) < .03);
    } else if (m.dog) {
        assert(react(SCFlourishKiss,.474).articulation < -.99);
        assert(react(SCFlourishKiss,.704).articulation < -.99);
        assert(react(SCFlourishShow,.48).articulation > .99);
    } else {
        auto breath = react(SCFlourishKiss,.617);
        assert(breath.articulation > .99 && breath.jaw > .22);
        assert(react(SCFlourishShow,.48).articulation == 0);
    }
    for (int n = 0; n <= 100; ++n) {
        const auto face = picture(SCSleep, n * .01);
        assert(!face.pupil && !face.glint && !face.joy && !face.articulation);
    }
    for (int kind = SCFlourishSneeze; kind <= SCFlourishShow; ++kind) {
        bool detail = false;
        float last = 0;
        for (int j = 0; j <= 120; ++j) {
            SCPortrait p{};
            sc_model_flourish(&m, kind, j / 120., -1, .3, .16, 108, &p);
            const float mouth = p.face.articulation;
            assert(std::abs(mouth) <= 1 && std::abs(mouth - last) < .23);
            if (!j || j == 120)
                assert(mouth == 0);
            last = mouth;
            assert(p.markCount <= SCMarkLimit);
            for (int k = 0; k < p.markCount; ++k) {
                const auto &mark = p.marks[k];
                assert(std::isfinite(mark.at.x + mark.at.y + mark.size + mark.alpha + mark.angle));
                assert(mark.size > 0 && mark.alpha > 0 && mark.alpha <= 1);
                const int expected = kind == SCFlourishSneeze  ? SCMarkPuff
                                     : kind == SCFlourishKiss  ? SCMarkHeart
                                     : kind == SCFlourishCatch ? SCMarkStar
                                     : m.species == SCSpeciesRedPanda ? SCMarkStar
                                     : m.species == SCSpeciesDog || m.species == SCSpeciesFox ? SCMarkNote
                                                               : SCMarkQuestion;
                assert(expected == mark.kind);
                detail = true;
            }
        }
        assert(detail);
    }
}

// Repeated rests should be varied. A press, movement or scroll must cancel
// an active action. A request must never borrow time from a fast sleep schedule.
void idle(const SCModel &m) {
    std::set<int> seen;
    for (int seed = 1; seed <= 120; ++seed) {
        auto *c = sc_create(seed);
        sc_use_model(c, &m);
        sc_nap_after(c, 60);
        sc_cursor_mode(c, 2);
        SCWorld world{};
        world.tricks = seed % 5 != 0;
        sc_tell(c, world);
        SCInput input{};
        input.pointer = {-600, 400};
        input.scale = 1.5;
        input.screen = {-1440, 0, 1440, 900};
        auto o = sc_defaults();
        o.idleDelay = 15;
        for (int i = 0; i < 15 * 30; ++i) {
            input.now += 1. / 30;
            sc_step(c, o, input);
            const int kind = sc_flourish_active(c);
            if (!kind)
                continue;
            assert(world.tricks && kind >= 10 && kind <= 13 && i > 4 * 30);
            seen.insert(kind);
            if (seed % 2)
                input.pointer.x += 32;
            else
                input.scroll = 22;
            input.now += 1. / 30;
            sc_step(c, o, input);
            assert(!sc_flourish_active(c));
            break;
        }
        sc_destroy(c);
    }
    assert(seen.size() == 4);
    std::printf("  %s · all four spontaneous reactions, quiet mode and interruption\n", m.name);
}
} // namespace
int main(int argc, char **argv) {
    assert(argc > 1 && sc_look_count() == 32);
    assert(!sc_look_info(0).key && !sc_look_info(-1).base && !sc_look_info(sc_look_count()+1).title);
    std::set<std::string> keys;
    for (int i = 1; i <= sc_look_count(); ++i)
        assert(keys.insert(sc_look_info(i).key).second);
    for (int j = 1; j < argc; ++j) {
        const auto m = SCModel::open(argv[j]);
        assert(m);
        const auto &mesh = m->mesh;
        const Bytes base(mesh.vertices, mesh.vertices + mesh.vertexCount);
        for (int i = 1; i <= sc_look_count(); ++i)
            check(*m, i, base);
        eyes(*m);
        if (!std::strcmp(m->name, "Koda") || !std::strcmp(m->name, "Shadow"))
            idle(*m);
    }
}
