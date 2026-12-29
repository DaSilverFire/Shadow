// Region dyes are baked into the fitted vertices once, before skinning.
// The same mask follows every subsequent pose. No additional texture or
// persistent per-vertex storage is needed.
#include "Model.hpp"
#include <cstring>

namespace {
using shadow::V3;
using RGB = V3;

double ramp(double a, double b, double v) {
    const auto t = std::clamp((v-a)/(b-a), 0., 1.);
    return t*t*(3-2*t);
}
double sq(double v) { return v*v; }
RGB rgb(int32_t c) {
    return {double(c>>16), double((c>>8)&255), double(c&255)};
}
RGB pigment(const SCVertex &v) {
    const int pair = int(std::clamp(v.uv[0],0.f,65535.f));
    return {double(pair>>8), double(pair&255), std::clamp(double(v.uv[1]),0.,255.)};
}
double tone(RGB c) { return .30*c.x + .55*c.y + .15*c.z; }
void pack(SCVertex &v, RGB c) {
    const auto byte = [](double u) { return int(std::clamp(u+.5,0.,255.)); };
    v.uv[0] = float(256*byte(c.x) + byte(c.y));
    v.uv[1] = float(byte(c.z));
}
double earWeight(const SCVertex &v) {
    int sum = 0;
    for (int i=0; i<4; ++i)
        if (v.bones[i]==7 || v.bones[i]==12) sum += v.weights[i];
    return sum/255.;
}

// Both the head with integral ears and the separate floppy ear meshes use
// the same ear joints. Measure each one independently after the creator fit.
struct Ear {
    double bottom = 100, top = -100;
    void add(const SCVertex &v) {
        bottom = std::min(bottom,double(v.position[2]));
        top = std::max(top,double(v.position[2]));
    }
    double height(double z) const {
        return (z-bottom)/std::max(.05,top-bottom);
    }
    bool floppy() const { return bottom < 1.45; }

    double lining(const SCVertex &v, double ear) const {
        const double u = height(v.position[2]);
        // The forward-facing recess remains legible on black and white ears
        // where there is no separately painted pink lining to sample.
        const auto facing = -v.normal[1] + (v.position[0]<0 ? -1 : 1)*.28*v.normal[0];
        const auto interior = ramp(.38,.78,facing);
        return ear * interior * ramp(.02,.20,u) * ramp(.92,.69,u);
    }
};

// Bound the dark and light bands by fur percentiles. A nose highlight or
// pink ear must not change the interpretation of the coat's markings.
struct Palette {
    std::array<int,256> counts{};
    int samples=0, colorful=0;
    Ear ears[2];
    double low=0, high=0, median=0;
    void add(int part, const SCVertex &v) {
        if (part==3) return;
        if (part>=2) {
            if (earWeight(v)>.50) ears[v.position[0]<0].add(v);
            if (part>2 || earWeight(v)>.12) return;
        }
        const auto color=pigment(v);
        ++counts[int(tone(color)+.5)];
        if (std::max({color.x,color.y,color.z})-std::min({color.x,color.y,color.z}) > 83)
            ++colorful;
        ++samples;
    }
    void finish() {
        int sum = 0;
        const auto limit = std::max(1,samples/40);
        for (int i=0;i<256 && sum<limit;++i) { sum+=counts[i]; low=i; }
        sum=0;
        for (int i=255;i>=0 && sum<limit;--i) { sum+=counts[i]; high=i; }
        sum=0;
        for (int i=0;i<256 && sum*2<samples;++i) { sum+=counts[i]; median=i; }
    }
};

// Match the old creator's coat groups. Keep points, white patches, ear
// linings and stripes when another region is added to an existing design.
int coatGroup(const char *name) {
    const auto is = [&](const char *id) { return std::strcmp(name,id)==0; };
    if (is("Shadow")) return 1;
    if (is("Mochi") || is("Pebble")) return 2;
    if (is("Domino") || is("Koda") || is("Pepper") || is("Bruno")) return 3;
    if (is("Latte") || is("Miso")) return 4;
    if (is("Poppy")) return 5;
    if (is("Frankie") || is("Pretzel") || is("Schnitzel")) return 7;
    if (is("Chai") || is("Atlas")) return 8;
    if (is("Dumpling")) return 9;
    return 6;
}
RGB coat(RGB original, RGB dye, int group) {
    const double v=tone(original)/255.;
    const double chroma=(std::max({original.x,original.y,original.z})-
                         std::min({original.x,original.y,original.z}))/255.;
    double fraction=1., brightness=1.;
    switch (group) {
    case 1: break;
    case 2: fraction=1-ramp(.065,.185,(original.x-original.y)/255.); brightness=.36+.64*v; break;
    case 3: fraction=1-ramp(.43,.82,v); brightness=.75+.58*v; break;
    case 4: fraction=ramp(.27,.89,v); break;
    case 5: fraction=ramp(.27,.63,chroma)*ramp(.49,.77,original.x/255.); break;
    case 7: fraction=1-ramp(.14,.35,chroma); brightness=.76+.72*v; break;
    case 8: fraction=ramp(.28,.68,v)*ramp(.11,.31,chroma); brightness=.46+.77*v; break;
    case 9: fraction=ramp(.06,.26,chroma); brightness=.44+.68*v; break;
    default: fraction=ramp(.22,.54,chroma); brightness=.42+.82*v; break;
    }
    return original+(dye*brightness-original)*fraction;
}

struct Dye {
    SCFurColors settings;
    const Palette &palette;
    int group, tailJoints;
    bool canine;
    void apply(int part, SCVertex &v) const {
        const auto &s=settings;
        const RGB original=pigment(v);
        const double value=tone(original);
        if (part==3) {
            // This part exists only on canine rigs. Round faces have a
            // procedural nose. Preserve the nose's small baked highlight.
            if (s.nose>=0) {
                const RGB base=rgb(s.nose)*(.84+.16*ramp(30,52,value));
                pack(v,base+(RGB{255,255,255}-base)*(.33*ramp(47,121,value)));
            }
            return;
        }
        RGB result = s.coat<0 ? original : coat(original,rgb(s.coat),group);
        const double x=std::abs(v.position[0]), y=v.position[1], z=v.position[2];
        const double span=palette.high-palette.low;
        const double band=std::clamp((value-palette.low)/std::max(1.,span),0.,1.);
        const double variation=ramp(24,93,span);
        const auto paint = [&](int32_t color, double weight, double gain=1.) {
            if (color<0 || weight<=0) return;
            result=result+(rgb(color)*gain-result)*weight;
        };
        const bool flat=span<26.;
        const bool body=part==0, tail=part==1;
        const double bib=body ? ramp(.47,.93,-y-.78*x*x+.14*(z-.72))*ramp(.32,.55,z) : 0.;
        const double socks=body ? ramp(.33,.20,z) : 0.;
        const auto &ear=palette.ears[v.position[0]<0];
        const double earMask=part>2 ? 1. : part==2 ? ramp(.035,.55,earWeight(v)) : 0.;
        const double lining=earMask>0 ? ear.lining(v,earMask) : 0.;
        // A chroma gate would leave a gray dog unchanged or tint only a
        // rabbit’s pink ears. Follow its middle tone and keep contrasting
        // details like the mask on a raccoon and the dots on a Dalmatian.
        if (s.coat>=0 && group==6 && palette.colorful*10<palette.samples) {
            const double d=value-palette.median;
            const double range=std::max(71.,span*.76);
            const double coverage=1.-ramp(.29,1.,std::abs(d)/range);
            const double gain=std::clamp(1.+d*.0026,.54,1.22);
            result=original;
            paint(s.coat,coverage*(1.-lining),gain);
        }
        if (s.light>=0 || s.dark>=0) {
            double light=ramp(.70,.96,band), dark=ramp(.34,.06,band);
            if (flat) {
                // A solid coat has no original patches to target. Offer
                // a bib and socks, with contrasting ear and tail tips.
                light=std::max(bib,socks);
                dark=earMask*ramp(.48,.83,ear.floppy()?1-ear.height(z):ear.height(z));
                if (tail) {
                    double joint=0;
                    for (int k=0;k<4;++k) joint += (v.bones[k]-30.8)*v.weights[k]/255.;
                    dark=ramp(.68,.83,joint/std::max(1.,tailJoints-.82));
                }
            }
            paint(s.light,light*(1-lining),.94+.06*band);
            paint(s.dark,dark*(1-lining),.92+.18*band);
        }
        // Local choices take precedence over broad coat colors. Keep a little
        // tonal relief in the region so a striped tail still reads as striped.
        const double relief=1.+variation*(.26*band-.19);
        if (tail) {
            paint(s.tail,1.,relief);
        } else if (body) {
            double fore=0,rear=0;
            for (int k=0; k<4; ++k) {
                const int bone=v.bones[k];
                if (bone>=17 && bone<=22) fore += v.weights[k]/255.;
                if (bone>=23 && bone<=30) rear += v.weights[k]/255.;
            }
            const double leg=ramp(.06,.74,fore+rear);
            const double belly=ramp(.90,.51,z)*ramp(.94,.54,std::abs(y))*(1-leg);
            const double back=ramp(.76,1.15,z)*ramp(-.66,-.21,y)*(1-leg);
            paint(s.back,back,relief);
            paint(s.belly,belly,relief);
            paint(s.chest,bib*(1-leg),relief);
            paint(s.frontLegs,ramp(.05,.74,fore),relief);
            paint(s.backLegs,ramp(.05,.74,rear),relief);
            paint(s.frontPaws,socks*ramp(.24,.79,fore),relief);
            paint(s.backPaws,socks*ramp(.24,.79,rear),relief);
        } else {
            paint(s.head,1-earMask,relief);
            const double width = canine ? .40 : .32;
            const double cheek = 1.-sq(x/width)-sq((z-1.178)/(canine?.22:.18));
            const double muzzle = ramp(-.18,.18,cheek)*ramp(.85,1.17,-y)*(1-earMask);
            paint(s.muzzle,muzzle,relief);
            paint(s.ears,earMask*(1-lining),relief);
            paint(s.innerEars,lining,.91+.09*band);
        }
        pack(v,result);
    }
};
} // namespace

int32_t sc_fur_colors(const SCModel *model, SCFurColors colors, SCVertex *fitted, int32_t count) {
    if (!model || !fitted || count!=model->mesh.vertexCount || fitted==model->mesh.vertices) return 0;
    bool any=false;
    for (auto c : {colors.coat,colors.light,colors.dark,colors.head,colors.muzzle,colors.nose,
                   colors.ears,colors.innerEars,colors.chest,colors.belly,colors.back,
                   colors.frontLegs,colors.backLegs,colors.frontPaws,colors.backPaws,colors.tail}) {
        if (c < -1 || c > 0xffffff) return 0;
        any |= c>=0;
    }
    if (!any) return 1;
    const auto &mesh=model->mesh;
    std::vector<uint8_t> parts(count,255);
    for (int n=0;n<std::min(mesh.partCount,6);++n) {
        const auto &part=mesh.parts[n];
        const auto kind=mesh.paints[part.paint].kind;
        if (kind!=SCPaintDyed && kind!=SCPaintByAngle) continue;
        for (uint32_t i=0;i<part.count;++i) parts[mesh.indices[part.first+i]]=uint8_t(n);
    }
    Palette palette;
    for (int i=0;i<count;++i) if (parts[i]!=255) {
        const auto &v=fitted[i];
        if (!std::isfinite(v.uv[0]) || !std::isfinite(v.uv[1])) return 0;
        palette.add(parts[i],v);
    }
    palette.finish();
    Dye dye{colors,palette,coatGroup(model->name),model->tailLength,model->dog};
    for (int i=0;i<count;++i) if (parts[i]!=255) dye.apply(parts[i],fitted[i]);
    return 1;
}
