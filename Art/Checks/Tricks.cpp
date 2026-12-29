// Compile with the same C++ sources and include paths as script/test_core.sh.
// Usage: TrickChecks Assets/Cats/*.cat
#include "Tricks.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>

namespace {
using namespace shadow;
unsigned long frames = 0, motions = 0;
const double epsilon = 1.e-6;

void compare(const SCPortrait &a, const SCPortrait &b) {
    assert(a.boneCount == b.boneCount);
    assert(a.markCount == b.markCount && a.poolCount == b.poolCount);
    for (int i = 0; i < a.boneCount; ++i)
        for (int j = 0; j < 12; ++j)
            assert(std::abs(a.skin[i][j] - b.skin[i][j]) < epsilon);
    assert(std::abs(a.face.pupil - b.face.pupil) < epsilon);
    assert(std::abs(a.face.glint - b.face.glint) < epsilon);
    assert(std::abs(a.face.jaw - b.face.jaw) < epsilon);
    assert(std::abs(a.face.joy - b.face.joy) < epsilon);
}
void sample(const SCModel &m, int kind, double side, int hz) {
    const double d = sc_trick_seconds(kind);
    const auto n = int(std::round(d * hz));
    const auto &r = m.rig;
    Bones before{};
    const int planted[] = {r.hand[0], r.hand[1], r.foot[0], r.foot[1]};
    double highest = 0;
    unsigned totalFree = 0;
    for (int i = 0; i <= n; ++i) {
        ++frames;
        const double phase = double(i) / n;
        const double at = std::fmod(.3 + .12 * side + d * phase / m.clips[SCIdle].seconds, 1.);
        const Pose idle = m.at(SCIdle, at);
        Pose p = idle;
        auto result = tricks::perform(p, m, kind, phase, side, at);
        result.face.perform(p, m);
        Bones b{};
        solve(r, p, b);
        result.face.finish(r, p, b);
        highest = std::max(highest, p.offset.z);
        totalFree |= result.lifted;
        assert(std::abs(p.offset.x - idle.offset.x) < epsilon);
        assert(std::abs(p.offset.y - idle.offset.y) < epsilon);
        assert(std::abs(p.turn.z - idle.turn.z) < epsilon);
        assert(length(p.head - p.chest) < .81);
        assert(length(p.legs[0].paw - p.legs[1].paw) > .393);
        for (int j = 0; j < 4; ++j) {
            const auto &leg = p.legs[j];
            assert(leg.paw.z >= idle.legs[j].paw.z - epsilon);
            if (!(result.lifted & (1u << j))) {
                assert(length(leg.paw - idle.legs[j].paw) < epsilon);
                assert(length(leg.toe - idle.legs[j].toe) < epsilon);
                assert(length(b[planted[j]].at - idle.legs[j].paw) < epsilon);
            }
        }
        for (int j = 0; j < tailJoints; ++j) {
            const V3 a = p.tail[j] - (j ? p.tail[j-1] : V3{});
            const V3 c = idle.tail[j] - (j ? idle.tail[j-1] : V3{});
            assert(std::abs(length(a) - length(c)) < epsilon);
        }
        for (int joint : {r.arm[0],r.arm[1],r.forearm[0],r.forearm[1],r.thigh[0],r.thigh[1],
                          r.shin[0],r.shin[1],r.hock[0],r.hock[1]}) {
            assert(b[joint].stretch.y > .67 && b[joint].stretch.y < 1.16);
            if (i) assert(length(b[joint].at - before[joint].at) < 13 * d / n);
        }
        if (i) for (int joint : {r.head, r.hand[0], r.hand[1], r.foot[0], r.foot[1]})
            assert(length(b[joint].at - before[joint].at) < 13 * d / n);
        before = b;
        if (i == 0 || i == n || i % std::max(1, hz / 10) == 0) {
            SCPortrait actual{};
            const double yaw = phase * 6.28318530718;
            sc_model_trick(&m, kind, phase, side, at, yaw, 100, &actual);
            assert(actual.boneCount == r.count && actual.boneCount > 0);
            assert(actual.markCount <= SCMarkLimit && actual.poolCount <= SCPoolLimit);
            assert(actual.face.joy >= 0 && actual.face.joy <= 1);
            assert(actual.face.jaw >= 0 && actual.face.jaw <= 1);
            assert(actual.face.pupil >= -1 && actual.face.pupil <= 1);
            float expected[SCBoneLimit][12]{};
            skin(r,b,expected);
            for (int j = 0; j < r.count; ++j)
                for (int k = 0; k < 12; ++k)
                    assert(std::abs(expected[j][k] - actual.skin[j][k]) < epsilon);
            if (!i || i == n) {
                assert(!result.lifted && !actual.markCount);
                SCPortrait plain{};
                sc_model_portrait(&m, SCIdle, at, yaw, 100, &plain);
                compare(actual, plain);
            }
        }
    }
    if (kind == SCTrickStarJump) assert(highest > .26 && totalFree == 15);
    else assert(highest < epsilon);
    if (kind == SCTrickHeartPaws || kind == SCTrickPeekaboo) assert(totalFree == 3);
    if (kind == SCTrickWiggle) assert(totalFree == 0);
    if (kind == SCTrickHighFive || kind == SCTrickCurtsy) assert(totalFree == (side < 0 ? 2 : 1));
    if (kind == SCTrickBalance) assert(totalFree == (side < 0 ? 6 : 9));
    ++motions;
}

struct Stage {
    SCCompanion *c = sc_create(38);
    SCOptions opts = sc_defaults();
    SCInput in{};
    const int hz;
    Stage(const SCModel &m, int h) : hz(h) {
        sc_use_model(c, &m);
        sc_cursor_mode(c, 2);
        opts.idleDelay = 15;
        in.pointer = {-530, 357};
        in.screen = {-1440, 0, 1440, 900};
        in.scale = 1;
    }
    ~Stage() { sc_destroy(c); }
    SCOutput next() {
        in.now += 1. / hz;
        auto state = sc_step(c, opts, in);
        in.pressed = 0;
        assert(in.pointer.x == state.hotspot.x && in.pointer.y == state.hotspot.y);
        return state;
    }
    void wait(double seconds = .8) {
        for (int i = 0; i < std::round(hz * seconds); ++i) next();
    }
};

void live(const SCModel &m, int id, int hz) {
    Stage scene(m,hz);
    const auto c = scene.c;
    scene.wait();
    sc_trick(c, id, 1);
    int active = 0;
    const auto expected = int(std::round(sc_trick_seconds(id) * hz));
    for (int i = 0; i < expected + 2; ++i) {
        const auto out = scene.next();
        if (sc_trick_active(c)) {
            ++active;
            assert(sc_trick_active(c)==id && sc_flourish_active(c)==0);
            double phase = 0;
            assert(sc_motion_progress(c,&phase)==0 && phase==0);
            assert(out.nextTick <= .018);
        }
    }
    assert(std::abs(expected - active) <= 1 && sc_trick_active(c) == 0);
    sc_trick(c,id,-1);
    scene.wait(sc_trick_seconds(id) * .43);
    assert(sc_trick_active(c)==id);
    scene.in.pressed = SCPrimary;
    const auto tap = scene.next();
    assert(!sc_trick_active(c) && tap.clip==SCLeft);
    scene.wait();
    sc_trick(c,id,1);
    scene.wait(.27);
    assert(sc_trick_active(c)==id);
    scene.in.pointer.x += 28;
    scene.next();
    assert(sc_trick_active(c)==0);
}

// Mirror Playground.pose. Its live eye target follows the pointer, while
// the paw anchor stays fixed on the page, including on a 2x preview.
void portraitMode(const SCModel &m, int id) {
    Stage scene(m, 60);
    scene.in.screen = {-9000, -9000, 20000, 20000};
    scene.in.pointer = {230, 281};
    scene.opts.idleDelay = 60;
    scene.in.scale = 2;
    const int end = int(std::round(60 * sc_trick_seconds(id)));
    int active = 0;
    for (int i = 0; i <= end + 3; ++i) {
        sc_show(scene.c, 1, {225 + 177 * std::sin(i * .088), 160 + 71 * std::cos(i * .068)});
        if (i == 0) sc_trick(scene.c, id, -1);
        scene.next();
        if (sc_trick_active(scene.c)) {
            ++active;
            assert(sc_trick_active(scene.c) == id);
        }
    }
    assert(!sc_trick_active(scene.c) && std::abs(active - end) <= 2);
}

void transitions(const SCModel &m) {
    Stage scene(m,60);
    scene.opts.idleDelay = .6;
    scene.wait(1.1);
    sc_trick(scene.c, SCTrickCurtsy, 1);
    scene.wait(.9);
    assert(sc_trick_active(scene.c) == SCTrickCurtsy);
    sc_trick(scene.c, SCTrickBalance, -1);
    scene.next();
    assert(sc_trick_active(scene.c) == SCTrickBalance);
    sc_flourish(scene.c, SCFlourishWave, 1);
    scene.next();
    assert(!sc_trick_active(scene.c) && sc_flourish_active(scene.c) == SCFlourishWave);
    sc_reset(scene.c);
    assert(!sc_trick_active(scene.c) && !sc_flourish_active(scene.c));
    scene.wait(12.);
    sc_trick(scene.c, SCTrickHeartPaws, -1);
    scene.wait(1.3);
    assert(sc_trick_active(scene.c) == SCTrickHeartPaws);
    sc_loading(scene.c, SCWaitSpinner);
    scene.next();
    assert(!sc_trick_active(scene.c));
    sc_loading(scene.c, SCWaitOff);
    scene.wait(.5);
    sc_trick(scene.c, 99, -1);
    sc_trick(scene.c, SCTrickHeartPaws, NAN);
    scene.next();
    assert(!sc_trick_active(scene.c));
}

void perspectives(const SCModel &m, int id) {
    // The marks travel with the contact and do not shine through a turned body.
    const bool marked = id == SCTrickHeartPaws || id == SCTrickHighFive || id == SCTrickStarJump;
    for (double side : {-1., 1.}) {
        SCPortrait front{}, back{}, repeat{};
        const double t = sc_trick_peak(id);
        sc_model_trick(&m, id, t, side, .085, 0, 108, &front);
        sc_model_trick(&m, id, t, side, .085, 3.141592654, 108, &back);
        sc_model_trick(&m, id, t, side, .085, 0, 108, &repeat);
        assert((front.markCount > 0) == marked && !back.markCount);
        compare(front, repeat);
    }
}

void invalid(const SCModel &m) {
    SCPortrait out{};
    for (int id : {-100, 0, 9, INT32_MAX, INT32_MIN}) {
        assert(!sc_trick_seconds(id) && !sc_trick_peak(id) && !*sc_trick_name(id));
        out.boneCount = 99;
        sc_model_trick(&m,id,.5,1,.04,0,108,&out);
        assert(!out.boneCount);
    }
    sc_model_trick(&m,1,NAN,1,0,0,108,&out);
    assert(!out.boneCount);
    sc_model_trick(nullptr,1,0,1,0,0,108,&out);
    assert(!out.boneCount);
    sc_model_trick(&m,1,0,1,0,0,108,nullptr);
    assert(!sc_trick_active(nullptr));
}
} // namespace

int main(int argc, char **argv) {
    assert(argc > 1 && sc_trick_count() == 8);
    std::set<std::string> names;
    for (int id = 1; id <= sc_trick_count(); ++id) {
        assert(sc_trick_seconds(id)>1 && sc_trick_seconds(id)<4);
        assert(sc_trick_peak(id)>.25 && sc_trick_peak(id)<.75);
        assert(names.insert(sc_trick_name(id)).second);
    }
    std::set<int> checked;
    for (int i = 1; i < argc; ++i) {
        auto model=SCModel::open(argv[i]);
        assert(model);
        const auto &m=*model;
        const bool first=checked.insert(int(m.species)).second;
        invalid(m);
        if (first) transitions(m);
        for (int id = 1; id <= sc_trick_count(); ++id) {
            perspectives(m,id);
            if (first) portraitMode(m,id);
            for (int hz : {30,60,120}) {
                if (!first && hz!=30) continue;
                sample(m,id,1,hz);
                sample(m,id,-1,hz);
                if (first) live(m,id,hz);
            }
        }
        if (first) std::printf("%s verified\n",m.name);
    }
    std::printf("Passed %d models, %zu families, %lu performances and %lu frames.\n",
                argc-1,checked.size(),motions,frames);
}
