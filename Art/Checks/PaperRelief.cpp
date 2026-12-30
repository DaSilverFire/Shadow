// Standalone, host-independent checks. Optional argument writes a PPM contact
// sheet with a fixed light, using no window system, image files or GPU.
// c++ -std=c++17 -O2 -I Sources/ShadowCore/include Sources/ShadowCore/PaperRelief.cpp Art/Checks/PaperRelief.cpp -o /tmp/paper-relief
#include "ShadowCore.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <limits>
#include <iterator>

namespace {
constexpr int width=192,height=160,count=width*height;
constexpr double tau=6.283185307179586;
using Field=std::array<uint8_t,count>;
int checks=0,frames=0,current=0;
int leastMargin=width,largestChange=0;
double lowest=1,highest=-1;
#define CHECK(condition) do { ++checks; if (!(condition)) { \
    std::fprintf(stderr,"PaperRelief line %d, family %d, frame %d: %s\n",__LINE__,current,frames,#condition);\
    std::exit(1); } } while(0)

SCRoamFrame frame(double age,double beat,double direction) {
    SCRoamFrame f{};
    f.move=SCRoamUnder;
    f.size=112;
    f.age=age;
    f.beat=beat;
    f.direction=direction;
    f.pace=f.size*2.15;
    return f;
}
void render(Field &pixels,SCRoamFrame f,int tall=0,int links=12) {
    CHECK(sc_paper_relief(f,current,tall,links,pixels.data(),count)==1);
    ++frames;
}
int difference(const Field &a,const Field &b) {
    int result=0;
    for(int k=0;k<count;++k) result+=std::abs(int(a[k])-b[k]);
    return result;
}
int variation(const Field &a,const Field &b,bool reflected=false) {
    int result=0;
    for(int y=0;y<height;++y) for(int x=0;x<width;++x) {
        int d=int(a[y*width+x])-b[y*width+(reflected ? width-1-x:x)];
        result=std::max(result,std::abs(d));
    }
    return result;
}

// Test the entire contact contour above a small threshold. A disconnected
// toe, ear or distal tail island is visible as a separate moving bump.
void inspect(Field pixels) {
    int area=0,peak=0,margin=width,weight=0;
    double ySum=0;
    for(int y=0;y<height;++y) for(int x=0;x<width;++x) {
        int value=pixels[y*width+x];
        if (!value) continue;
        margin=std::min(margin,std::min({x,y,width-1-x,height-1-y}));
        area+=value>=8;
        peak=std::max(peak,value);
        weight+=value;
        ySum+=value*(y+.5-96.);
    }
    CHECK(peak>=198 && peak<=248);
    CHECK(area>=1200 && area<9000);
    CHECK(margin>=7);
    double cy=ySum/(80.*weight);
    CHECK(cy>-.30 && cy<.01);
    lowest=std::min(lowest,cy);
    highest=std::max(highest,cy);
    leastMargin=std::min(leastMargin,margin);
    auto first=std::find_if(pixels.begin(),pixels.end(),[](uint8_t x){return x>=8;});
    int queue[count];
    queue[0]=int(first-pixels.begin());
    *first=0;
    int end=1;
    for(int j=0;j<end;++j) {
        for(int delta:{-1,1,-width,width}) {
            int neighbor=queue[j]+delta;
            if (pixels[neighbor]>=8) {
                pixels[neighbor]=0;
                queue[end++]=neighbor;
            }
        }
    }
    CHECK(area==end);
}
void bounds() {
    std::array<uint8_t,count+16> guarded{};
    guarded.fill(0x5a);
    auto good=frame(1.,.8,1.);
    auto bad=[&](SCRoamFrame f,int family,int tall,int links,int n) {
        CHECK(!sc_paper_relief(f,family,tall,links,guarded.data()+8,n));
        CHECK(std::all_of(guarded.begin(),guarded.end(),[](int v){return v==0x5a;}));
    };
    CHECK(!sc_paper_relief(good,0,0,12,nullptr,count));
    bad(good,-1,0,12,count);
    bad(good,SCSpeciesCount,0,12,count);
    bad(good,0,2,12,count);
    bad(good,0,0,-1,count);
    bad(good,0,0,13,count);
    bad(good,0,0,12,count-1);
    bad(good,0,0,12,-1);
    for(auto field:{&SCRoamFrame::size,&SCRoamFrame::age,&SCRoamFrame::beat,&SCRoamFrame::direction,&SCRoamFrame::pace,&SCRoamFrame::elapsed}) {
        auto f=good;
        f.*field=std::numeric_limits<double>::quiet_NaN();
        bad(f,0,0,12,count);
        f.*field=std::numeric_limits<double>::infinity();
        bad(f,0,0,12,count);
    }
    auto huge=good;
    huge.age=std::numeric_limits<double>::max()/2;
    bad(huge,0,0,12,count);
    bad({},0,0,12,count);
    CHECK(sc_paper_relief(good,0,0,12,guarded.data()+8,count+8));
    for(int i=0;i<8;++i) CHECK(guarded[i]==0x5a && guarded[count+8+i]==0x5a);
}
// Measure the pressure of each planted paw in the *rendered* texture. The
// expected contact positions are coarse search windows, never the result.
// A measured center must stay still in world space while the camera moves.
double worstSkid=0,totalSkid=0;
int plantedSamples=0;
void contacts() {
    constexpr double fore[]={.195,.200,.200,.190,.214,.215,.252,.282,.177,.202,.128,.133,.257,.232};
    constexpr double hind[]={-.193,-.207,-.244,-.185,-.238,-.276,-.298,-.369,-.198,-.268,-.148,-.169,-.323,-.275};
    constexpr double sole[]={.273,.263,.273,.253,.273,.259,.197,.210,.273,.273,.204,.187,.258,.261};
    static_assert(std::size(sole)==SCSpeciesCount && std::size(fore)==SCSpeciesCount &&
                  std::size(hind)==SCSpeciesCount);
    const bool quick=current==SCSpeciesHamster || current==SCSpeciesGuineaPig;
    const bool spring=current==SCSpeciesRabbit;
    const double stride=quick?.44:.88;
    for (bool front:{true,false}) for (double direction:{-1.,1.}) {
        // A rabbit lands on its front paws first. The other profiles
        // place the hind paw just before the forepaw on the same side.
        const double lead=front?0.:spring?.49:quick?.173:current==SCSpeciesBear?.118:.141;
        const double span=spring?(front?.343:.403):quick?.537:current==SCSpeciesBear?.57:.528;
        const double base=front?fore[current]:hind[current];
        double plant=0, floor=0;
        Field image{};
        for (int k=0;k<=18;++k) {
            double t=.035+k*(span-.07)/18.;
            double distance=stride*(t-lead);
            auto f=frame(1.+distance/2.15,tau*distance/.88,direction);
            f.pace=2.15*f.size;
            render(image,f);
            const double target=base+stride*(.5*span-t);
            double sum=0,moment=0,low=-1.;
            for (int y=100;y<127;++y) for (int x=0;x<width;++x) {
                double u=direction*(x+.5-96.)/80.,v=(y+.5-96.)/80.;
                if (std::abs(u-target)>.117 || v<sole[current]-.026) continue;
                double pressure=image[y*width+x]/255.;
                sum+=pressure*pressure;
                moment+=u*pressure*pressure;
                if (pressure>.169) low=std::max(low,v);
            }
            CHECK(sum>.40 && low>0.);
            double x=distance+moment/sum;
            if (!k) { plant=x; floor=low; }
            double skid=std::abs(x-plant);
            CHECK(skid<.005 && std::abs(low-floor)<.013);
            totalSkid+=skid;
            ++plantedSamples;
            worstSkid=std::max(worstSkid,skid);
        }
    }
    Field a{},b{};
    // A paused tread can still twitch an ear, but it cannot take a step.
    auto f=frame(.30,2.14,1.);
    f.pace=0;
    render(a,f,0,0);
    f.age+=17.3;
    render(b,f,0,0);
    CHECK(std::equal(a.begin()+width*108,a.end(),b.begin()+width*108));
    f=frame(2.1,1.55,1.);
    render(a,f);
    f.move=SCRoamDive;
    f.elapsed=2.55;
    render(b,f);
    CHECK(a==b);
    f.elapsed=2.55*.62;
    render(b,f);
    CHECK(difference(a,b)>45000);
    f.move=SCRoamEmerge;
    f.elapsed=2.15*.39;
    Field tucked{};
    render(tucked,f);
    CHECK(tucked==b);
    f.elapsed=0;
    render(b,f);
    CHECK(a==b);
}

void action(int tall) {
    Field a{},b{},last{};
    auto f=frame(4.6,2.8,1.);
    render(a,f,tall);
    // Translation, occlusion, display size and pressure are host concerns.
    auto other=f;
    other.move=SCRoamEmerge;
    other.anchor={-1473,1725};
    other.size*=.25;
    other.pace*=.25;
    other.fold=.73;
    other.ripple=.31;
    other.sink=.96;
    render(b,other,tall);
    CHECK(a==b);
    if (tall) {
        render(b,f,0);
        CHECK(difference(a,b)>5000);
    }
    other=f;
    other.beat+=tau;
    render(b,other,tall);
    CHECK(variation(a,b)<=1);
    other.beat-=tau*((current==SCSpeciesHamster || current==SCSpeciesGuineaPig)?.25:.5);
    render(b,other,tall);
    CHECK(difference(a,b)>15000);
    for(int links:{0,1,4,8,12}) {
        for (double direction:{-1.,-.62,0.,.62,1.}) {
            f.direction=direction;
            render(a,f,tall,links);
            inspect(a);
        }
        f.direction=.0001;
        render(a,f,tall,links);
        f.direction=-.0001;
        render(b,f,tall,links);
        CHECK(a==b);
    }
    for(int j=0;j<72;++j) {
        f=frame(j/60.,j*tau*2.15/(.88*60),1.);
        render(a,f,tall);
        f.direction=-1;
        render(b,f,tall);
        CHECK(variation(a,b,true)<=1);
        if (j) {
            int step=variation(a,last);
            // The new .88 stride swings through several texels per 60 Hz
            // frame. Bound the full step, then check all four substeps.
            CHECK(step<138);
            Field previous=last,sample;
            for (int k=1;k<=4;++k) {
                if (k==4) sample=a;
                else {
                    double time=(j-1+k/4.)/60.;
                    render(sample,frame(time,time*tau*2.15/.88,1.),tall);
                }
                CHECK(variation(sample,previous)<75);
                previous=sample;
            }
            largestChange=std::max(largestChange,step);
        }
        inspect(a);
        last=a;
    }
    for(int j=0;j<=52;++j) {
        const double u=j/52.;
        f=frame(.27+.36*u,.66+5.24*u,std::cos(tau*.5*u));
        render(a,f,tall);
        inspect(a);
        if (j) CHECK(difference(a,last)<175000);
        last=a;
    }
}
void distinct() {
    std::array<Field,SCSpeciesCount> a{};
    for(current=0;current<SCSpeciesCount;++current) {
        render(a[current],frame(.32,.16,1.));
        for (int k=0;k<current;++k) CHECK(difference(a[current],a[k])>20000);
        Field shortTail{};
        render(shortTail,frame(.32,.16,1.),0,0);
        if (current==SCSpeciesGuineaPig) CHECK(shortTail==a[current]);
        if (current==SCSpeciesCat || current==SCSpeciesDog || current==SCSpeciesSquirrel) {
            // The measured Shadow profile has a fine tail. Verify the
            // visible taper beyond the rump independently of its volume.
            int separated=0;
            for (int y=0;y<90;++y) for (int x=0;x<64;++x)
                separated+=int(a[current][y*width+x])-shortTail[y*width+x]>21;
            CHECK(separated>180 && difference(shortTail,a[current])>30000);
        }
    }
}

// Independent rendering aid. Keep the light fixed in screen coordinates
// while the subject rotates so flipped normals cannot hide in the review.
void proof(const char *file) {
    std::FILE *out=std::fopen(file,"wb");
    CHECK(out);
    constexpr int columns=7,rows=SCSpeciesCount+3;
    std::fprintf(out,"P6\n%d %d\n255\n",width*columns,height*rows);
    std::array<Field,columns> maps{};
    for(int j=0;j<rows;++j) {
        current=j<SCSpeciesCount ? j : j-SCSpeciesCount+1;
        for(int i=0;i<columns;++i) {
            double d=std::array<double,columns>{1.,.58,0.,-.58,-1.,1.,1.}[i];
            render(maps[i],frame(.148*i,1.62*i,d),j>=SCSpeciesCount,i==5 ? 3 : i==6 ? 0:12);
        }
        for(int y=0;y<height;++y) for (auto &q:maps) for(int x=0;x<width;++x) {
            const int i=y*width+x;
            auto value=[&](int dx,int dy) {
                if (x+dx<0 || x+dx>=width || y+dy<0 || y+dy>=height) return .0;
                return q[i+dy*width+dx]/255.;
            };
            const double a=6.8*(value(1,0)-value(-1,0)),b=6.8*(value(0,1)-value(0,-1));
            const double l=std::sqrt(1+a*a+b*b),diffuse=(.48*a+.733*b+.575)/l-.575;
            const double specular=std::pow(std::clamp((.292*a+.437*b+.850)/l,.0,1.),12.);
            double ring=.25*(value(4,0)+value(-4,0)+value(0,4)+value(0,-4));
            const double shade=.421*std::max(0.,-diffuse)+.293*std::max(.0,value(-4,-7)-value(0,0))+
                               .61*std::max(.0,ring-value(0,0));
            const double shine=.86*std::max(0.,diffuse)+.109*std::max(0.,specular-.143)+.072*value(0,0);
            for(double base:{.405,.401,.583}) {
                double col=(base*(1.-shade)+.08*shade)*(1.-shine)+.99*shine;
                if (!x || !y) col=.28;
                std::fputc(int(255.*std::clamp(col,.0,1.)+.5),out);
            }
        }
    }
    CHECK(std::fclose(out)==0);
}
} // namespace
int main(int argc,char **argv) {
    bounds();
    distinct();
    for(current=0;current<SCSpeciesCount;++current) {
        contacts();
        action(0);
        if (current==SCSpeciesDog || current==SCSpeciesRabbit || current==SCSpeciesFox) action(1);
    }
    if (argc==2) proof(argv[1]);
    constexpr int repetitions=1200;
    auto start=std::chrono::steady_clock::now();
    Field map{};
    for (int k=0;k<repetitions;++k) {
        current=k%SCSpeciesCount;
        render(map,frame(k/60.,k*.16,std::cos(k*.063)));
    }
    auto elapsed=std::chrono::duration<double,std::micro>(std::chrono::steady_clock::now()-start);
    std::printf("Planted paw samples %d, maximum apparent drift %.4f texel, mean %.4f texel\n",
                plantedSamples,worstSkid*80,totalSkid*80/plantedSamples);
    std::printf("Paper relief PASS, %d checks over %d fields, margin %d px, center y %.3f..%.3f, peak 60 Hz change %d/255, %.1f us/field\n",
                checks,frames,leastMargin,lowest,highest,largestChange,elapsed.count()/repetitions);
}
