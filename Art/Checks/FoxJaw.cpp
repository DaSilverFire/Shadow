#include "Model.hpp"
#include <cstdio>
#include <cassert>
// The actual jaw hinge is at bone 48 on a renderer's private pose copy.
// Test the live petting path, both notes of a yip, and the two idle breaths.
// Link to ShadowCore and pass Assets/Cats/*.cat.
namespace {
using namespace shadow;
int sampled = 0;
constexpr int mandible = 48;
V3 transform(const float *m, V3 v) {
    const auto row = [&](int i) { return m[i] * v.x + m[i + 1] * v.y + m[i + 2] * v.z + m[i + 3]; };
    return {row(0), row(4), row(8)};
}
double gap(const SCSnout &snout, SCPortrait p) {
    const V3 jaw{0., snout.tipY + .025, 1.169};
    sc_muzzle_pose(snout, &p);
    assert(p.boneCount == SCBoneLimit);
    return length(transform(p.skin[mandible], jaw) - transform(p.skin[5], jaw));
}
void live(const SCModel &model, const SCSnout &fit, int rate, int clip) {
    SCInput input{};
    input.scale = 1;
    input.pointer = {500, 400};
    input.screen = {0, 0, 1100, 800};
    auto *engine = sc_create(41);
    sc_use_model(engine, &model);
    sc_cursor_mode(engine, 2);
    sc_nap_after(engine, 60);
    auto options = sc_defaults();
    options.idleDelay = 15;
    const auto advance = [&]() {
        input.now += 1. / rate;
        return sc_step(engine, options, input);
    };
    for (int i = 0; i < 2 * rate / 3; ++i)
        advance();
    if (clip == SCPurr) {
        sc_show(engine, 1, {460, 315});
        advance();
    }
    if (clip == SCMeow)
        sc_request(engine, SCMeow);
    double largestJump = 0., last = 0., peakA = 0., peakB = 0., middle = 1.;
    int count = 0, cues = 0;
    bool active = false;
    for (int i = 0; i < (clip == SCIdle ? 5 : clip == SCPurr ? 3 : 2) * rate; ++i) {
        if (clip == SCPurr)
            sc_pet(engine, std::sin(6.2831853 * i / rate), .5, .24);
        auto f = advance();
        if (f.clip != clip)
            continue;
        SCPortrait p{};
        sc_portrait(engine, &p);
        double open = gap(fit, p);
        assert(p.face.jaw >= 0 && p.face.jaw <= 1 && std::isfinite(open));
        // A rear view cannot show a second mouth through the back of the head.
        p.yaw = std::atan2(double(p.skin[5][1]), double(p.skin[5][5])) + 3.141592653589793;
        assert(gap(fit, p) < 1.e-6);
        ++sampled;
        if (f.phase < (clip == SCIdle ? .69 : clip == SCPurr ? .5 : .41))
            peakA = std::max(peakA, open);
        else
            peakB = std::max(peakB, open);
        const double pivot = clip == SCIdle ? .69 : clip == SCPurr ? .49 : .415;
        if (std::abs(f.phase - pivot) < .048)
            middle = std::min(middle, open);
        if (f.cue == (clip == SCMeow ? SCVoiceYip : SCVoiceChuckle))
            ++cues;
        if (active)
            largestJump = std::max(largestJump, std::abs(last - open));
        active = true;
        last = open;
        ++count;
    }
    sc_destroy(engine);
    assert(count > rate * .95);
    const double minimum = clip == SCIdle ? .028 : clip == SCPurr ? .043 : .149;
    assert(peakA > minimum && peakB > minimum);
    assert(middle < .006);
    assert(cues == (clip == SCIdle ? 0 : 1));
    assert(largestJump * rate < (clip == SCMeow ? 3.8 : .6));
}
} // namespace

int main(int argc, char **argv) {
    int foxes = 0;
    for (int i = 1; i < argc; ++i) {
        auto m = SCModel::open(argv[i]);
        assert(m);
        if (m->species != SCSpeciesFox)
            continue;
        ++foxes;
        SCMuzzleMesh mesh{};
        auto handle = sc_muzzle_make(m.get(), m->mesh.vertices, m->mesh.vertexCount, &mesh);
        assert(handle);
        for (int rate : {30, 60, 120})
            for (int clip : {SCIdle, SCPurr, SCMeow})
                live(*m, mesh.fit, rate, clip);
        for (int clip :
             {SCIdle, SCSit, SCListen, SCLoading, SCRun, SCCanter, SCLeft, SCRight, SCBoth, SCSleep}) {
            double peak = 0.;
            for (int i = 0; i <= 120; ++i) {
                SCPortrait p{};
                sc_model_portrait(m.get(), clip, i / 120., 0., 94., &p);
                peak = std::max(peak, gap(mesh.fit, p));
                ++sampled;
            }
            if (clip == SCSleep)
                assert(peak < 1.e-6);
            else
                assert(peak > .018);
        }
        sc_muzzle_free(handle);
    }
    assert(foxes > 0);
    std::printf("%d foxes, %d poses. Two distinct idle and nuzzle breaths, two yips, call cues, rear "
                "views and resting jaw passed.\n",
                foxes, sampled);
}
