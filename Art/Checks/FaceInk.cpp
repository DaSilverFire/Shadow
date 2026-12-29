// Offline raster and motion checks. No app, audio, input or capture needed.
// From the project root with core=Sources/ShadowCore, run
// clang++ -std=c++17 -O2 -I "$core" -I "$core/include" "$core"/*.cpp Art/Checks/FaceInk.cpp -o /tmp/faceink
// /tmp/faceink Assets/Cats/*.cat
#include "Model.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <vector>

namespace {
using Points=std::vector<SCInkPoint>;
using Strokes=std::vector<SCInkStroke>;
using Image=std::vector<uint8_t>;
const char *subject="raster";
int checks=0,poses=0;
void require(bool ok,const char *desc) {
    ++checks;
    if (!ok) {
        std::fprintf(stderr,"FaceInk failed for %s: %s\n",subject,desc);
        std::exit(1);
    }
}
bool close(double x,double expected,double tolerance=.0001) {
    return std::abs(x-expected)<tolerance;
}
Image draw(const Points &p,const Strokes &s,int w=256,int h=192,bool valid=true) {
    const int size=w*h*4;
    Image out(size+8,0xad);
    const int result=sc_face_ink_raster(p.data(),int32_t(p.size()),s.data(),int32_t(s.size()),
                                        w,h,out.data()+4,size);
    require(result==int(valid),"validation");
    for (int i=0;i<4;++i) require(out[i]==0xad && out[4+size+i]==0xad,"buffer guard");
    if (!valid)
        require(std::all_of(out.begin(),out.end(),[](uint8_t x){return x==0xad;}),"failure left output intact");
    else for (int i=4;i<4+size;i+=4)
        if (std::max({out[i],out[i+1],out[i+2]})>out[i+3]) require(false,"premultiplied alpha");
    return Image(out.begin()+4,out.end()-4);
}
double area(const Image &p) {
    double n=0;
    for (size_t i=3;i<p.size();i+=4) n+=p[i];
    return n/255.;
}
void raster() {
    const double pi=std::acos(-1.);
    const auto clear=draw({},{});
    require(std::all_of(clear.begin(),clear.end(),[](uint8_t b){return b==0;}),"blank frame is transparent");
    const Points center{{.5f,.5f}};
    const SCInkStroke dot{0,1,0xff9000,0,.125f,1.f};
    for (auto dim : {std::pair<int,int>{512,192},{256,192},{256,160}}) {
        const auto [w,h]=dim;
        const auto round=draw(center,{dot},w,h);
        const double r=h*.0625;
        require(close(area(round),pi*r*r,.30),"dot diameter follows shortest edge");
        auto corners=draw({{0,0},{1,0},{0,1},{1,1}},
                          {dot,{1,1,0,0,.125f,1},{2,1,0,0,.125f,1},{3,1,0,0,.125f,1}},w,h);
        require(close(area(round),area(corners),.07),"caps clip symmetrically at edges");
        Points ends{{.25f,.5f},{.75f,.5f}};
        SCInkStroke line{0,2,0xaaf124,0,.125f,1.f};
        auto straight=draw(ends,{line},w,h);
        require(close(area(straight),w*r+pi*r*r,.4),"horizontal line and round caps");
        ends={{.5f,.25f},{.5f,.75f}};
        auto vertical=draw(ends,{line},w,h);
        require(close(area(vertical),h*r+pi*r*r,.4),"vertical line and round caps");
        ends={{.25f,.25f},{.75f,.75f}};
        auto slope=draw(ends,{line},w,h);
        require(close(area(slope),std::hypot(w,h)*r+pi*r*r,.5),"diagonal coverage");
        std::reverse(ends.begin(),ends.end());
        require(draw(ends,{line},w,h)==slope,"drawing backwards gives identical coverage");
        line.opacity=.5f;
        auto half=draw(ends,{line},w,h);
        ends.push_back(ends.front()); ends.push_back(ends.front());
        line.count=4;
        require(draw(ends,{line},w,h)==half,"retracing within one stroke never darkens ink");
        auto self=draw({{.25f,.25f},{.75f,.75f},{.25f,.75f},{.75f,.25f}},{line},w,h);
        require(self[4*((h/2)*w+w/2)+3]==128,"crossing is one layer");
        const auto mixed=draw(center,{dot,{0,1,0x0010ff,0,.125f,.5f}},w,h);
        const auto i=4*((h/2)*w+w/2);
        require(mixed[i]==128 && mixed[i+1]==80 && mixed[i+2]==128 && mixed[i+3]==255,
                "over compositing");
        auto erased=draw(center,{dot,{0,1,0,1,.16f,1}},w,h);
        require(area(erased)==0,"full eraser");
        erased=draw(center,{dot,{0,1,0,1,.2f,.5f}},w,h);
        require(erased[i]==128 && erased[i+1]==72 && erased[i+3]==128,"partial eraser");
        require(draw(center,{dot},w,h)==round,"undo replay");
        auto tiny=draw(center,{{0,1,0,0,.005f,1}},w,h);
        require(area(tiny)>.39 && area(tiny)<1.1,"subpixel dot stays visible");
        require(area(draw(center,{{0,1,0,0,.5f,0}},w,h))==0,"opacity zero");
    }
    const float nan=std::numeric_limits<float>::quiet_NaN();
    draw({{nan,.5f}},{dot},64,64,false);
    draw({{.5f,1.0001f}},{dot},64,64,false);
    draw({{-.1f,.5f}},{dot},64,64,false);
    for (int i=0;i<10;++i) {
        auto bad=dot;
        switch(i) {
        case 0: bad.first=-1;break;
        case 1: bad.first=INT32_MAX;break;
        case 2: bad.count=INT32_MAX;break;
        case 3: bad.count=0;break;
        case 4: bad.erase=2;break;
        case 5: bad.width=nan;break;
        case 6: bad.width=.51f;break;
        case 7: bad.opacity=-.1f;break;
        case 8: bad.opacity=1.002f;break;
        case 9: bad.color=0x1000000;break;
        }
        draw(center,{dot,bad},64,64,false);
    }
    uint8_t b[4]={4,3,2,1};
    require(!sc_face_ink_raster(nullptr,0,nullptr,0,INT32_MAX,2,b,4),"dimensions bounded");
    require(!sc_face_ink_raster(nullptr,0,nullptr,0,1,1,b,3),"short output");
    require(!sc_face_ink_raster(nullptr,0,nullptr,0,1,1,nullptr,4),"null output");
    require(!sc_face_ink_raster(nullptr,1,&dot,1,1,1,b,4),"null points");
    require(!sc_face_ink_raster(center.data(),1,nullptr,1,1,1,b,4),"null strokes");
    require(!sc_face_ink_raster(center.data(),16385,&dot,1,1,1,b,4),"point limit");
    require(!sc_face_ink_raster(center.data(),1,&dot,513,1,1,b,4),"stroke limit");
    require(b[0]==4 && b[1]==3 && b[2]==2 && b[3]==1,"invalid inputs are transactional");
    Points mirrored;
    Strokes full;
    for (int side=0;side<2;++side) for (int j=0;j<256;++j) {
        full.push_back({int32_t(mirrored.size()),32,0x80b060,0,.042f,.85f});
        for (int i=0;i<32;++i) {
            const float u=.125f+i/128.f;
            mirrored.push_back({side?1-u:u,.32f+j/1024.f});
        }
    }
    auto pair=draw(mirrored,full,512,192);
    for (int y=0;y<192;++y) for (int x=0;x<256;++x) {
        const int a=4*(x+y*512),b=4*((511-x)+y*512);
        if (std::memcmp(&pair[a],&pair[b],4)) require(false,"mirrored strokes agree");
    }
}

void checked(SCInkMotion m) {
    require(m.openL>=0 && m.openL<=1 && m.openR>=0 && m.openR<=1,"blink range");
    require(std::abs(m.lookX)<=1 && std::abs(m.lookY)<=1,"gaze range");
    require(m.jaw>=0 && m.jaw<=1 && m.joy>=0 && m.joy<=1 &&
            std::abs(m.pupil)<=1 && std::abs(m.articulation)<=1,"expression range");
}
void motion(const char *path) {
    subject=path;
    auto pet=SCModel::open(path);
    require(bool(pet),"open");
    SCPortrait frame{};
    checked(sc_face_ink_motion(pet.get(),&frame));
    for (double roll : {-63.,0.,24.}) for (double yaw : {-120.,0.,31.})
        for (double squeeze : {-.05,0.,.12}) for (int side : {0,1}) {
            auto p=pet->standing;
            p.face={13,roll,yaw};p.turn={33,-14,49};
            p.pivot={.3,-.71,.1};p.offset={.35,-.6,.28};
            p.squeeze=squeeze;
            p.blink[side]=1.;p.blink[1-side]=.32;
            p.gaze={.53,-.76,.34};
            shadow::Bones b{};
            shadow::solve(pet->rig,p,b);
            shadow::skin(pet->rig,b,frame.skin);
            frame.boneCount=pet->rig.count;
            frame.face={.3f,.41f,.28f,.68f,-.72f};
            auto m=sc_face_ink_motion(pet.get(),&frame);
            checked(m);
            require(close(m.openL,side==0?0:.68) && close(m.openR,side==0?.68:0),
                    "independent left and right blink");
            require(close(m.lookX,.53,.001) && close(m.lookY,-.76,.001),"gaze survives turn and squash");
            require(close(m.jaw,.68) && close(m.joy,.28) && close(m.articulation,-.72) &&
                    close(m.pupil,.3),"material channels");
            sc_shape_head(pet.get(),100,75,&frame);
            auto scaled=sc_face_ink_motion(pet.get(),&frame);
            require(close(m.openL,scaled.openL) && close(m.openR,scaled.openR) &&
                    close(m.lookX,scaled.lookX) && close(m.lookY,scaled.lookY),"head size independence");
        }
    for (int clip=0;clip<sc_clip_count();++clip) for (int i=0;i<=12;++i) {
        sc_model_portrait(pet.get(),clip,i/12.,i*.25,108,&frame);
        const auto m=sc_face_ink_motion(pet.get(),&frame);
        checked(m);
        require(close(m.jaw,frame.face.jaw),"native jaw timing");
        if (clip==SCSleep) require(m.openL<.25 && m.openR<.25,"sleep eyelids closed");
        ++poses;
    }
    frame.skin[pet->rig.head][0]=std::numeric_limits<float>::infinity();
    frame.face.jaw=std::numeric_limits<float>::quiet_NaN();
    checked(sc_face_ink_motion(pet.get(),&frame));
}
} // namespace
int main(int argc,char **argv) {
    raster();
    checked(sc_face_ink_motion(nullptr,nullptr));
    for (int i=1;i<argc;++i) motion(argv[i]);
    std::printf("FaceInk PASS %d checks on %d portraits across %d pets\n",checks,poses,argc-1);
}
