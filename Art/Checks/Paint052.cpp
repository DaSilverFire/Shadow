// Standalone, offscreen paint checks. From the source root:
// core=Sources/ShadowCore
// clang++ -std=c++17 -O2 -I "$core" -I "$core/include" "$core"/*.cpp Art/Checks/Paint052.cpp -o /tmp/paint052
// /tmp/paint052 Assets/Cats/*.cat
#include "Model.hpp"
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

namespace {
int checks=0,projections=0,features=0;
const char *current="synthetic";
void require(bool condition,const char *message) {
    ++checks;
    if (!condition) {
        std::fprintf(stderr,"%s: %s\n",current,message);
        std::exit(1);
    }
}
using Surface=std::unique_ptr<SCPaintSurface,decltype(&sc_paint_free)>;
using Pixels=std::vector<uint8_t>;
SCDab brush(SCPaintHit h,int shape=0,int color=0xffb93c,int layer=0) {
    return {h,.144f,.07f,1.f,0,color,shape,0,0,layer};
}
int alpha(const Pixels &p,int i) { return p.at(4*i+3); }
int covered(const Pixels &p) {
    int n=0;
    for (size_t i=3;i<p.size();i+=4) n+=p[i]>0;
    return n;
}
void checkInk(const Pixels &p) {
    for (size_t i=0;i<p.size();i+=4)
        if (p[i]>p[i+3] || p[i+1]>p[i+3] || p[i+2]>p[i+3])
            require(false,"color is not premultiplied");
    require(true,"valid premultiplication");
}

// A dense front coat with a very close back and a separate, coplanar flap.
// The same colored surface is tested as flat, mapped, angle-shaded and dyed.
struct Swatch {
    static constexpr int cells=48, side=cells+1, area=side*side;
    SCModel model;
    std::vector<SCVertex> vertices;
    std::vector<uint32_t> triangles;
    SCPart runs[4]{};
    SCPaint pigments[4]{};
    SCPortrait pose{};
    static int at(int x,int z) { return (24+z)*side+24+x; }
    Swatch() {
        for (int patch=0;patch<4;++patch) {
            const auto start=uint32_t(triangles.size()),base=uint32_t(vertices.size());
            for (int z=0;z<=cells;++z) for (int x=0;x<=cells;++x) {
                SCVertex v{};
                v.position[0]=(x-24)*.02f+(patch==2?1.02f:0);
                v.position[1]=patch==1?.016f:patch==3?-.05f:0;
                v.position[2]=(z-24)*.02f;
                if (patch==3) { v.position[0]*=.12f;v.position[2]*=.12f; }
                v.normal[1]=-1;v.weights[0]=255;
                v.uv[0]=float(x)/cells;v.uv[1]=float(z)/cells;
                vertices.push_back(v);
                if (x<cells && z<cells) {
                    const uint32_t i=base+z*side+x;
                    triangles.insert(triangles.end(),{i,i+1,i+side,i+side,i+1,i+side+1});
                }
            }
            const auto count=uint32_t(triangles.size())-start;
            runs[patch]={start,count,uint32_t(patch),0};
            pigments[patch].kind=SCPaintDyed;
        }
        auto &m=model.mesh;
        m.vertices=vertices.data();m.indices=triangles.data();
        m.paints=pigments;m.parts=runs;
        m.vertexCount=int(vertices.size());m.indexCount=int(triangles.size());
        m.paintCount=4;m.partCount=4;m.boneCount=1;
        pose.skin[0][0]=pose.skin[0][5]=pose.skin[0][10]=1;
        pose.boneCount=1;pose.span=100;
    }
};

void synthetic() {
    Swatch f;
    const auto *m=&f.model;
    const int count=m->mesh.vertexCount;
    const int center=Swatch::at(12,0),mirror=Swatch::at(-12,0);
    Pixels output(4*count),previous(4*count);
    auto hash=sc_paint_topology(m);
    require(hash!=0 && !sc_paint_topology(nullptr),"topology validity");
    require(!sc_paint_make(nullptr,nullptr,0) && !sc_paint_make(m,f.vertices.data(),count-1),
            "bad model or fitted count");
    std::swap(f.triangles[0],f.triangles[1]);
    require(hash!=sc_paint_topology(m),"detect changed winding");
    std::swap(f.triangles[0],f.triangles[1]);
    SCPaintHit h{};
    for (int kind : {SCPaintByAngle,SCPaintByMap,SCPaintFlat,SCPaintDyed}) {
        f.pigments[0].kind=uint32_t(kind);
        Surface s(sc_paint_make(m,f.vertices.data(),count),sc_paint_free);
        require(s!=nullptr && sc_paint_topology(m)==hash,"paint geometry independent of material");
        require(!sc_paint_pick(s.get(),&f.pose,0,0,&h) && h.triangle==-1,"protected feature occludes coat");
        require(!sc_paint_pick(s.get(),&f.pose,-87,0,&h),"reject background");
        require(sc_paint_pick(s.get(),&f.pose,24,0,&h),"front hit");
        SCPoint ghost{};
        require(sc_paint_mirror(s.get(),&f.pose,h,&ghost) && std::abs(ghost.x+24)<.0001 &&
                std::abs(ghost.y)<.0001,"project mirrored ghost");
        require(sc_paint_accepts(s.get(),h) && !sc_paint_accepts(s.get(),{int(f.runs[3].first/3),0,0}),
                "reject saved hits on protected surfaces");
        auto d=brush(h);
        require(sc_paint_apply(s.get(),&d,1,output.data(),count),"apply");
        require(alpha(output,center)==255 && alpha(output,mirror)==0,"asymmetric coverage");
        require(std::all_of(output.begin()+4*Swatch::area,output.end(),[](uint8_t v){return !v;}),
                "no paint behind the near face");
        d.mirror=1;d.opacity=.5f;
        require(sc_paint_apply(s.get(),&d,1,output.data(),count),"paired coverage");
        require(alpha(output,center)==128 && alpha(output,mirror)==128,"paired opacity");
        checkInk(output);
        if (kind!=SCPaintByAngle) require(previous==output,"independent of material kind");
        previous=output;
        SCPaintHit edge{};
        require(sc_paint_pick(s.get(),&f.pose,46,0,&edge),"edge hit");
        d=brush(edge);
        require(sc_paint_apply(s.get(),&d,1,output.data(),count),"border paint");
        require(!alpha(output,2*Swatch::area+Swatch::at(-24,0)),"no bleed across narrow gap");
    }
    Surface s(sc_paint_make(m,nullptr,0),sc_paint_free);
    const auto apply=[&](const std::vector<SCDab> &d) {
        require(sc_paint_apply(s.get(),d.data(),int(d.size()),output.data(),count),"render layer list");
        checkInk(output);
    };
    auto bottom=brush(h,0,0x204080),top=brush(h,0,0xe05040,3);
    apply({bottom});previous=output;
    apply({top,bottom});
    require(output[4*center]==0xe0,"highest layer wins irrespective of input order");
    auto eraser=top;eraser.erase=1;eraser.radius=.211f;
    apply({bottom,top,eraser});
    require(output==previous,"erasing top layer reveals exact original layer");
    apply({bottom,top});apply({bottom});
    require(output==previous,"undo reverts only changed layer");
    auto soft=bottom;soft.softness=.96f;apply({soft});
    require(alpha(output,Swatch::at(17,0))<alpha(previous,Swatch::at(17,0)),"soft brush falloff");
    auto tiny=bottom;tiny.radius=.008f;
    require(sc_paint_pick(s.get(),&f.pose,25.,1.,&tiny.hit),"between vertices");
    apply({tiny});require(covered(output)>0,"tiny brush stays visible");
    std::array<Pixels,4> shapes;
    for (int i=0;i<4;++i) {
        auto stamp=brush(h,i);
        apply({stamp});
        require(covered(output)>20,"nonempty stamp");
        shapes[i]=output;
        for (int j=0;j<i;++j) require(output!=shapes[j],"distinct stamp silhouettes");
        stamp.angle=1.5707963f;apply({stamp});
        if (i) require(output!=shapes[i],"quarter turn");
    }
    require(alpha(shapes[3],Swatch::at(7,0))>200 && !alpha(shapes[3],Swatch::at(15,0)),
            "crescent opens right");
    require(alpha(output,Swatch::at(12,5))>200 && !alpha(output,Swatch::at(12,-3)),
            "positive rotation is clockwise");
    auto left=brush(h,2);left.mirror=1;left.angle=.61f;
    apply({left});
    for (int z=-8;z<=8;++z) for (int x=4;x<=20;++x)
        require(std::abs(alpha(output,Swatch::at(x,z))-alpha(output,Swatch::at(-x,z)))<=1,
                "reflection reverses rotated stamp");
    std::vector<SCDab> sequence;
    for (int i=0;i<48;++i) {
        auto b=brush(h,i%4,0x231045+i*173,i%4);
        b.mirror=i%3==0;b.erase=i%7==0;b.opacity=.33f;b.angle=.059f*i;
        b.radius=.029f+.003f*i;
        sequence.push_back(b);apply(sequence);
    }
    previous=output;
    apply({});require(covered(output)==0,"empty list clears old cache");
    apply(sequence);require(previous==output,"replay matches incremental layers");
    for (int k=0;k<13;++k) {
        auto b=bottom;
        switch(k) {
        case 0:b.hit.triangle=-1;break;
        case 1:b.hit.triangle=m->mesh.indexCount/3;break;
        case 2:b.hit.u=1;b.hit.v=.1f;break;
        case 3:b.hit.v=-.1f;break;
        case 4:b.softness=std::numeric_limits<float>::quiet_NaN();break;
        case 5:b.opacity=1.2f;break;
        case 6:b.radius=.6f;break;
        case 7:b.shape=4;break;
        case 8:b.layer=-1;break;
        case 9:b.color=0x1000000;break;
        case 10:b.mirror=2;break;
        case 11:b.erase=-1;break;
        case 12:b.angle=4.f;break;
        }
        require(!sc_paint_apply(s.get(),&b,1,output.data(),count) && output==previous,"reject invalid edit atomically");
    }
    auto boundary=bottom;
    boundary.hit.u=.800004f;
    boundary.hit.v=.20f;
    boundary.angle=3.14159274f;
    apply({boundary});
    boundary.hit.u=.80002f;
    require(!sc_paint_accepts(s.get(),boundary.hit),"reject barycentric weight outside import tolerance");
    require(!sc_paint_apply(s.get(),&bottom,4097,output.data(),count),"dab limit");
    require(!sc_paint_apply(s.get(),nullptr,1,output.data(),count),"missing input");
    require(!sc_paint_apply(s.get(),&bottom,1,output.data(),count-1),"incorrect destination size");
    require(!sc_paint_pick(s.get(),&f.pose,std::numeric_limits<double>::quiet_NaN(),5,&h),"bad cursor");
    f.pose.skin[0][0]=std::numeric_limits<float>::infinity();
    require(!sc_paint_pick(s.get(),&f.pose,24,0,&h),"malformed skin");
}


void detailRaster() {
    Swatch f;
    // The crown is an upright plane for this test. Its vertex spacing is
    // deliberately wider than a freckle. Expected texels can therefore
    // be read directly from the shader's local X,Z mapping.
    for (int j=0;j<Swatch::area;++j) {
        auto &v=f.vertices[2*Swatch::area+j];
        v.position[0]-=1.02f;
        v.position[1]=-1.05f;
        v.position[2]+=1.65f;
    }
    Surface s(sc_paint_make(&f.model,nullptr,0),sc_paint_free);
    require(bool(s),"detail surface");
    const int count=f.model.mesh.vertexCount;
    Pixels coat(4*count),ink(256*256*4),base(ink.size());
    const auto texel=[](double x,double z) {
        return int((2.40-z)*160)*256+int((x+.80)*160);
    };
    const auto draw=[&](const std::vector<SCDab> &dabs,bool detail) {
        require(sc_paint_apply(s.get(),dabs.data(),int(dabs.size()),coat.data(),count),"paint front");
        require(bool(sc_paint_detail(s.get(),ink.data(),int(ink.size())))==detail,"lazy detail allocation");
        checkInk(ink);
    };
    require(!sc_paint_detail(s.get(),ink.data(),int(ink.size())),"unpainted face has no texture");
    SCPaintHit body{},face{};
    require(sc_paint_pick(s.get(),&f.pose,27,0,&body),"find trunk");
    draw({brush(body)},false);
    require(sc_paint_pick(s.get(),&f.pose,20,-173,&face),"find crown");
    const auto moon=brush(face,3);
    draw({moon},true);
    require(!sc_paint_detail(s.get(),ink.data(),int(ink.size()-1)),"deny short texture buffer");
    require(alpha(ink,texel(.095,1.73))==255 && alpha(ink,texel(.267,1.73))==0,"crescent arc and hollow");
    require(covered(ink)>500 && covered(ink)<1200,"crescent stays in the intended patch");
    base=ink;
    auto dot=brush(face,0,0x56a7ff,2);dot.radius=.016f;dot.mirror=1;dot.opacity=.5f;
    draw({dot,moon},true);
    for (double x : {-.20,.20}) {
        require(alpha(ink,texel(x,1.73))==128,"paired freckles remain separate at sub-edge size");
        require(alpha(ink,texel(x,1.76))==0,"no paint past the freckle rim");
    }
    auto erase=dot;erase.radius=.049f;erase.opacity=1;erase.erase=1;
    draw({dot,erase,moon},true);
    require(ink==base,"fine eraser reveals untouched lower layer");
    draw({moon},true);require(ink==base,"fine layer undo");
    draw({brush(body)},false);
    draw({moon},true);require(ink==base,"fine layer survives full replay");
    draw({},false);
}

shadow::V3 vertex(const SCPortrait &p,const SCVertex &v) {
    shadow::V3 q;
    for (int k=0;k<4;++k) {
        const auto m=p.skin[v.bones[k]];
        const auto row=[&](int n){return (m[n]*v.position[0]+m[n+1]*v.position[1]+m[n+2]*v.position[2]+m[n+3])*v.weights[k]/255.;};
        q=q+shadow::V3{row(0),row(4),row(8)};
    }
    const double c=std::cos(p.yaw),s=std::sin(p.yaw),ce=std::cos(p.elevation),se=std::sin(p.elevation);
    const double y=q.x*s+q.y*c;
    return {(q.x*c-q.y*s)*p.span,-(q.z*ce+y*se)*p.span,q.z*se-y*ce};
}
void exercise(const char *path) {
    current=path;
    auto m=SCModel::open(path);
    require(bool(m),"open pet");
    const auto &mesh=m->mesh;
    std::vector<SCVertex> fit(mesh.vertices,mesh.vertices+mesh.vertexCount);
    const auto original=sc_paint_topology(m.get());
    Surface surface(sc_paint_make(m.get(),fit.data(),mesh.vertexCount),sc_paint_free);
    require(bool(surface),"open surface");
    Pixels out(mesh.vertexCount*4);
    std::vector<SCDab> strokes;
    int found=0;
    for (int clip:{SCIdle,SCWalk,SCRun,SCMeow,SCSleep,SCLeft}) {
        const double turn=clip==SCIdle ? 0. : clip==SCWalk ? -1.46 : clip==SCRun ? 1.9 : .31;
        SCPortrait p{};
        sc_model_portrait(m.get(),clip,.29,turn,246,&p);
        int hits=0;
        for (int part : {0,1,2}) {
            const auto &run=mesh.parts[part];
            if (!run.count) continue;
            const uint32_t start=run.first+3*(run.count/6);
            const auto ids=mesh.indices+start;
            const auto a=vertex(p,fit[ids[0]]),b=vertex(p,fit[ids[1]]),c=vertex(p,fit[ids[2]]);
            const auto q=a*.29+b*.52+c*.19;
            SCPoint at{};
            SCPaintHit sample{int32_t(start/3),.52f,.19f};
            require(sc_paint_project(surface.get(),&p,sample,&at),"valid projection");
            require(std::hypot(at.x-q.x,at.y-q.y)<.0002,"CPU projection matches posed vertex blend");
            ++projections;
            SCPaintHit hit{};
            if (!sc_paint_pick(surface.get(),&p,at.x,at.y,&hit)) continue;
            SCPoint visible{};
            require(sc_paint_project(surface.get(),&p,hit,&visible) &&
                    std::hypot(visible.x-at.x,visible.y-at.y)<.0001,"picked address projects to cursor");
            auto j=mesh.indices+3*hit.triangle;
            const double depth=vertex(p,fit[j[0]]).z*(1-hit.u-hit.v)+vertex(p,fit[j[1]]).z*hit.u+
                               vertex(p,fit[j[2]]).z*hit.v;
            require(depth>=q.z-.0001,"picker takes nearest visible surface");
            auto d=brush(hit,found%4,0xefa144,found%4);
            d.mirror=found%2;
            strokes.push_back(d);
            ++hits;++found;
        }
        if (clip==SCIdle) require(hits>0,"visible idle coat");
    }
    require(found>=6,"surface remained pickable while moving");
    require(sc_paint_apply(surface.get(),strokes.data(),int(strokes.size()),out.data(),mesh.vertexCount),
            "apply collected marks");
    require(covered(out)>0,"painted vertices");
    checkInk(out);
    for (int part=3;part<mesh.partCount;++part) {
        const auto &run=mesh.parts[part];
        if ((part==4 || part==5) && mesh.paints[run.paint].kind==SCPaintDyed) continue;
        for (uint32_t i=run.first;i<run.first+run.count;++i)
            if (alpha(out,mesh.indices[i])) require(false,"eyes, mouth, nose and pads protected");
    }
    require(std::memcmp(fit.data(),mesh.vertices,fit.size()*sizeof(SCVertex))==0 &&
            sc_paint_topology(m.get())==original,"source and fitted body untouched");
    // The facial handle coordinates are independent of the paint ray.
    // Neither an extreme socket fit nor a shrunken muzzle may turn an
    // existing eye or nose into a new patch of editable coat.
    for (int x : {-100,0,100}) {
        std::copy_n(mesh.vertices,mesh.vertexCount,fit.data());
        const SCCreatorFace sculpt{x,x,x,x,x,x,x,x,x};
        require(sc_creator_face(m.get(),sculpt,fit.data(),mesh.vertexCount),"sculpt head");
        Surface face(sc_paint_make(m.get(),fit.data(),mesh.vertexCount),sc_paint_free);
        require(face && sc_paint_apply(face.get(),strokes.data(),int(strokes.size()),out.data(),mesh.vertexCount),
                "saved paint survives socket edits");
        SCPortrait p{};
        sc_model_portrait(m.get(),SCIdle,.07,0,196,&p);
        sc_creator_face_pose(m.get(),sculpt,&p);
        SCFacePoints anchors{};
        require(sc_creator_face_points(m.get(),fit.data(),mesh.vertexCount,&p,&anchors),"project handles");
        for (auto point : {anchors.eyes[0],anchors.eyes[1],anchors.nose}) {
            SCPaintHit h{};
            require(!sc_paint_pick(face.get(),&p,point.x,point.y,&h),"protect eyes and nose");
            ++features;
        }
    }
    std::copy_n(mesh.vertices,mesh.vertexCount,fit.data());
    require(sc_shape_body(m.get(),{45,20,30,60,15,28,70},fit.data(),mesh.vertexCount),"fit proportions");
    require(sc_groom(m.get(),{1,1,0,-1,70},fit.data(),mesh.vertexCount),"fit groom");
    Surface shaped(sc_paint_make(m.get(),fit.data(),mesh.vertexCount),sc_paint_free);
    require(shaped && sc_paint_apply(shaped.get(),strokes.data(),int(strokes.size()),out.data(),mesh.vertexCount),
            "reapply saved addresses on fitted body");
    require(covered(out)>0,"marks survive fitted copy");
    if (m->dog) {
        SCMuzzleMesh cut{};
        std::unique_ptr<SCMuzzle,decltype(&sc_muzzle_free)> muzzle(
            sc_muzzle_make(m.get(),fit.data(),mesh.vertexCount,&cut),sc_muzzle_free);
        if (muzzle) {
            Pixels split(4*cut.vertexCount);
            require(sc_muzzle_paint(muzzle.get(),out.data(),mesh.vertexCount,split.data(),cut.vertexCount),
                    "transfer color to the split head");
            checkInk(split);
            std::vector<bool> skin(cut.vertexCount);
            for (int i=0;i<cut.headCount;++i) skin[cut.indices[i]]=true;
            for (int i=0;i<cut.vertexCount;++i)
                if (!skin[i]) require(!alpha(split,i),"lining and tongue stay unpainted");
        }
    }
}
} // namespace

int main(int argc,char **argv) {
    synthetic();
    detailRaster();
    for (int i=1;i<argc;++i) exercise(argv[i]);
    std::printf("Surface paint PASS: %d checks, %d posed projections, %d protected facial points, %d catalog pets.\n",checks,projections,features,argc-1);
}
