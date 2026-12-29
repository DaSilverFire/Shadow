#include "ShadowCore.h"
#include <algorithm>
#include <cmath>
#include <new>

// Only scalar filter state and onset times survive a buffer. The detector
// works in seconds, so variable callback lengths don't change the cadence.
struct SCRhythm {
    double end=-1, last=-1, start=-1, step=.5, anchor=0, confidence=0;
    double low=0, lowPeak=0, fullPeak=0, lowFloor=0, fullFloor=0;
    double phase=0, gate=0;
    int hits=0;
    double previous=-1, period=0, rawPhase=0;
    int steady=0;
    void onset(double at) {
        const double dt=at-previous;
        if (previous>=0 && dt<.22) return;
        rawPhase=previous<0 || dt>1.6 ? 0 : std::fmod(rawPhase+.5,1.);
        previous=at;
        if (dt>=.24 && dt<=1.03 && std::abs(dt-period)<.08*dt) {
            period+=.36*(dt-period);
            steady=std::min(8,steady+1);
        } else {
            period=dt;
            steady=1;
        }
        // A genuine tempo change can be exactly a multiple of the old
        // cadence. Require three evenly spaced onsets before switching.
        if (steady>=3 && hits>=2 && std::abs(period-step)>.045*step) {
            step=std::clamp(period,.25,1.);
            last=anchor=at;
            phase=rawPhase;
            hits=4;
            confidence=.86;
            return;
        }
        double gap=at-last;
        if (last>=0 && gap<.22) return;
        if (last<0 || gap>1.6) {
            start=anchor=last=at;
            phase=0;
            hits=1;
            confidence=.22;
            return;
        }
        // Ignore syncopated eighths close to a locked downbeat. A skipped
        // beat still advances the left/right alternation by two.
        if (hits>=4 && gap<step*.72 && confidence>.62) {
            confidence*=.88;
            return;
        }
        double count=hits>=3 && gap>1.65*step ? std::round(gap/step):1.;
        double measured=std::clamp(gap/count,.25,1.);
        if (hits==1 || std::abs(measured-step)>step*.24) {
            step=measured;
            confidence=.45;
            hits=2;
            anchor=at;
        } else {
            double expected=anchor+step*count;
            step+=(measured-step)*(hits<4?.45:.18);
            anchor=expected+.42*std::clamp(at-expected,-.08,.08);
            confidence=std::min(1.,confidence+.23);
            hits=std::min(16,hits+1);
        }
        phase=std::fmod(phase+count*.5,1.);
        // Once the pulse has settled after a skipped or extra subdivision,
        // carry the recovered foot into the next tempo transition.
        if (steady>=2 && std::abs(period-step)<.035*step) rawPhase=phase;
        last=at;
    }
};
SCRhythm *sc_rhythm_new() { return new(std::nothrow) SCRhythm; }
void sc_rhythm_free(SCRhythm *s) { delete s; }

void sc_rhythm_audio(SCRhythm *s,const float *samples,int32_t frames,int32_t channels,double rate,double endTime) {
    if (!s || !samples || channels<1 || channels>8 || frames<1 || frames>262144 ||
        !std::isfinite(rate) || rate<8000 || rate>384000 || !std::isfinite(endTime) || endTime<0) return;
    double t=endTime-frames/rate;
    if (s->end>=0 && (t-s->end>.8 || t<s->end-.08)) *s=SCRhythm{};
    s->end=endTime;
    const double lowK=1-std::exp(-2*3.141592654*175/rate);
    const double peak=1-std::exp(-1/(.008*rate)), floor=1-std::exp(-1/(.135*rate));
    const double dt=1/rate;
    for (int f=0;f<frames;f++,t+=dt) {
        double x=0, magnitude=0;
        for (int c=0;c<channels;c++) {
            float sample=*samples++;
            if (!std::isfinite(sample)) continue;
            sample=std::clamp(sample,-1.f,1.f);
            x+=sample;
            magnitude+=std::abs(sample);
        }
        s->low+=lowK*(x/channels-s->low);
        s->lowPeak+=peak*(std::abs(s->low)-s->lowPeak);
        s->fullPeak+=peak*(magnitude/channels-s->fullPeak);
        s->lowFloor+=floor*(s->lowPeak-s->lowFloor);
        s->fullFloor+=floor*(s->fullPeak-s->fullFloor);
        double novelty=std::max(s->lowPeak/(.003+s->lowFloor),s->fullPeak/(.006+s->fullFloor));
        if (novelty<1.16) s->gate=0;
        if (novelty>1.62 && !s->gate && s->fullPeak>.005) {
            s->onset(t);
            s->gate=1;
        }
    }
}
SCBeat sc_rhythm_beat(const SCRhythm *s,double now) {
    if (!s || s->hits<2 || !std::isfinite(now) || now<s->last || now-s->last>2.) return {};
    double sustain=std::clamp((s->step*1.55+.12-(now-s->last))/.30,0.,1.);
    double cycle=s->phase+(now-s->anchor)/s->step*.5;
    return {cycle-std::floor(cycle),sustain*s->confidence,60./s->step};
}

void sc_rhythm_pose(const SCModel *m, SCBeat beat, double mix, SCPortrait *p) {
    if (!p || !m || !std::isfinite(beat.phase) || !std::isfinite(beat.strength) || !std::isfinite(mix) ||
        beat.strength<=0 || mix<=0 || !(p->span>0) || p->reaction || p->desk>0 || p->impactAlpha>0) return;
    // Groove has two steps. The downstroke meets the drum, the next step
    // swaps the raised paw. Keep the actual cursor, root and camera intact.
    SCPortrait dance{};
    double phase=beat.phase-std::floor(beat.phase)+.25;
    sc_model_portrait(m,SCGroove,phase-std::floor(phase),p->yaw,1.,&dance);
    if (dance.boneCount!=p->boneCount || dance.span<=0) return;
    float w=float(std::clamp(mix,0.,1.)*std::clamp(beat.strength,0.,1.));
    for(int i=0;i<p->boneCount;i++)
        for(int j=0;j<12;j++) p->skin[i][j]+=(dance.skin[i][j]-p->skin[i][j])*w;
    double k=p->span/dance.span;
    p->head.x+=w*(dance.head.x*k-p->head.x);
    p->head.y+=w*(dance.head.y*k-p->head.y);
    for(int i=0;i<std::min(dance.poolCount,p->poolCount);i++)
        for(int j=0;j<5;j++) p->pools[i][j]+=(dance.pools[i][j]-p->pools[i][j])*w;
    p->face.joy+=w*(1-p->face.joy)*.65f;
}
