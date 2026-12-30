// A thin sheet conforms to the posed exterior of the actual animal. Cache
// topology and bind contributions once. Drawing requires no allocations.
#include "ShadowCore.h"
#include "Model.hpp"
#include "Underwalk.hpp"
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <memory>
#include <vector>

namespace {
constexpr int width=384, height=320, pixels=width*height;
constexpr int radius=6, inset=radius+2;
struct Point { float x,y,z; };
struct Triangle { uint16_t a,b,c,soft; };
struct Influence {
    float x,y,z,w;
    int joint;
};
struct Node { int start,end; };

// Combine rest-space vertices close enough to lie within a few texels.
// Keep a separate homogeneous sum for every joint. Skinning the resulting
// node therefore gives the mean of the original animated positions, even
// at an ear hinge or a paw where the weights vary sharply.
struct Cell {
    int n=0,total=0;
    Influence weights[16]{};
    bool include(const SCVertex &v,int bones) {
        int sum=0;
        for(int k=0;k<4;++k) {
            int w=v.weights[k],bone=v.bones[k];
            if (!w) continue;
            if (bone>=bones) return false;
            int j=0;
            while (j<n && weights[j].joint!=bone) ++j;
            if (j==n) {
                if (n==16) return false;
                weights[n++].joint=bone;
            }
            auto &m=weights[j];
            m.x+=v.position[0]*w;
            m.y+=v.position[1]*w;
            m.z+=v.position[2]*w;
            m.w+=w;
            sum+=w;
        }
        total+=sum;
        return sum==255;
    }
};
struct Bucket { uint64_t key=0; int index=0; };
struct Group {
    static constexpr unsigned capacity=32768;
    std::vector<Bucket> table;
    std::vector<Cell> cells;
    std::vector<int> lookup;
    explicit Group(int n):table(capacity),lookup(n,-1) {cells.reserve(8192);}
    int insert(const SCMesh &mesh,unsigned i,int shell) {
        if (i>=unsigned(mesh.vertexCount)) return -1;
        auto &slot=lookup[i];
        if (slot>=0) return slot;
        const auto &v=mesh.vertices[i];
        const float detail=shell==0 ? 12.f : shell==1 ? 52.f:19.f;
        uint64_t key=shell+1;
        for(float p:v.position) {
            if (!(std::abs(p)<12.f)) return -1;
            // At tail resolution an extreme custom point can lie outside
            // the ten-bit cell range even within the general model bound.
            const float q=std::floor(p*detail+.5f);
            if (!(q>=-512.f && q<512.f)) return -1;
            key=(key<<10)|unsigned(512.f+q);
        }
        unsigned j=unsigned((key*0x9e3779b97f4a7c15ULL)>>(64-15));
        while(table[j].key && table[j].key!=key) j=(j+1)&(capacity-1);
        if (!table[j].key) {
            if (cells.size()>=capacity/2) return -1;
            table[j]={key,int(cells.size())};
            cells.emplace_back();
        }
        slot=table[j].index;
        if (!cells[slot].include(v,mesh.boneCount)) return -1;
        return slot;
    }
};
struct Matrix {
    float a[3][4];
    Point apply(const Influence &m) const {
        const auto row=[&](int i) {return a[i][0]*m.x+a[i][1]*m.y+a[i][2]*m.z+a[i][3]*m.w;};
        return {row(0),row(1),row(2)};
    }
};
struct Footprint {
    int x0=width,x1=0,y0=height,y1=0;
    void include(Point p) {
        x0=std::min(x0,int(p.x)/2);
        x1=std::max(x1,int(p.x)/2+1);
        y0=std::min(y0,int(p.y)/2);
        y1=std::max(y1,int(p.y)/2+1);
    }
};
} // namespace

struct SCPaperMesh {
    const SCModel *actor=nullptr;
    std::vector<Influence> weights;
    std::vector<Node> nodes;
    std::vector<Triangle> faces;
    std::vector<Point> pose;
    float depth[pixels];
    uint8_t mask[pixels];

    bool prepare(const SCModel &body,const SCModel &animation) {
        auto &m=body.mesh;
        if (!m.indices || !m.parts || !m.vertices || m.partCount<1 || m.partCount>128 ||
            m.vertexCount<24 || m.vertexCount>180000 || m.indexCount<72 || m.indexCount>900000 ||
            m.boneCount!=48 || animation.rig.count!=m.boneCount) return false;
        actor=&animation;
        Group group(m.vertexCount);
        faces.reserve(14000);
        for(int j=0;j<m.partCount;++j) {
            auto &part=m.parts[j];
            // Stock models share one body material across fur, ears, nose
            // and tail. Omit eye glints, mouth inserts, pads and decals.
            if (part.paint!=0) continue;
            if (part.count%3 || uint64_t(part.first)+part.count>unsigned(m.indexCount)) return false;
            auto vertex=[&](int i){return group.insert(m,m.indices[part.first+i],j);};
            for(int k=0;k<int(part.count);k+=3) {
                int a=vertex(k),b=vertex(k+1),c=vertex(k+2);
                if (a<0 || b<0 || c<0) return false;
                if (a==b || b==c || a==c) continue;
                if (faces.size()>=48000) return false;
                faces.push_back({uint16_t(a),uint16_t(b),uint16_t(c),uint16_t(j==1 ? 16:0)});
            }
        }
        if (faces.empty()) return false;
        nodes.reserve(group.cells.size());
        weights.reserve(group.cells.size()*2);
        for(auto &cell:group.cells) {
            if (cell.total<=0) return false;
            const float fraction=1.f/cell.total;
            int first=int(weights.size());
            for(int i=0;i<cell.n;++i) {
                auto &v=cell.weights[i];
                weights.push_back({v.x*fraction,v.y*fraction,v.z*fraction,v.w*fraction,v.joint});
            }
            nodes.push_back({first,int(weights.size())});
        }
        pose.resize(nodes.size());
        return true;
    }
    bool skin(const SCPortrait &p,Footprint &box) {
        if (p.boneCount!=48 || !(p.span>0.)) return false;
        float c=std::cos(p.yaw),s=std::sin(p.yaw),ce=std::cos(p.elevation),se=std::sin(p.elevation);
        Matrix bones[48];
        for(int i=0;i<48;++i) {
            auto &m=bones[i];
            for(int j=0;j<4;++j) {
                float x=p.skin[i][j],y=p.skin[i][j+4],z=p.skin[i][j+8];
                float d=x*s+y*c;
                m.a[0][j]=float((x*c-y*s)*p.span*320.);
                m.a[1][j]=float((-z*ce-d*se)*p.span*320.);
                m.a[2][j]=float((z*se-d*ce)*p.span);
            }
        }
        // Screen x and y are at twice the output resolution. The four
        // coverage samples share one front-most depth per output texel.
        Point origin{float(384+320*p.anchor.x),float(384+320*p.anchor.y),0};
        for(size_t i=0;i<nodes.size();++i) {
            const auto n=nodes[i];
            auto xyz=origin;
            for(int j=n.start;j<n.end;++j) {
                auto &v=weights[j];
                auto q=bones[v.joint].apply(v);
                xyz.x+=q.x;xyz.y+=q.y;xyz.z+=q.z;
            }
            if (!(xyz.x>2*inset && xyz.x<2*(width-inset) && xyz.y>2*inset &&
                  xyz.y<2*(height-inset) && std::abs(xyz.z)<3.f)) return false;
            pose[i]=xyz;
            box.include(xyz);
        }
        return true;
    }
    void raster(Point a,Point b,Point c,uint16_t soft) {
        const float det=(b.x-a.x)*(c.y-a.y)-(b.y-a.y)*(c.x-a.x);
        if (det>=-.0001f) return;
        float dz=((b.z-a.z)*(c.y-a.y)-(b.y-a.y)*(c.z-a.z))/det;
        if (b.y<a.y) std::swap(a,b);
        if (c.y<a.y) std::swap(a,c);
        if (c.y<b.y) std::swap(b,c);
        float inv=1.f/(c.y-a.y);
        float ax=(c.x-a.x)*inv,az=(c.z-a.z)*inv;
        auto scan=[&](Point start,Point end) {
            int y0=int(start.y+.5f),y1=int(end.y+.5f);
            if (y0==y1) return;
            float bx=(end.x-start.x)/(end.y-start.y);
            for(int y=y0;y<y1;++y) {
                const float t=y+.5f;
                float l=a.x+(t-a.y)*ax,r=start.x+(t-start.y)*bx;
                int first=int(std::min(l,r)+.5f),last=int(std::max(l,r)+.5f);
                if (last==first) continue;
                float z=a.z+(t-a.y)*az+(first+.5f-l)*dz;
                int row=(y/2)*width, shift=(y&1)*2;
                for(int x=first;x<last;++x) {
                    int pixel=row+x/2;
                    auto m=mask[pixel];
                    if (z>depth[pixel]) {
                        m=uint8_t((m&15)|soft);
                        depth[pixel]=z;
                    }
                    mask[pixel]=uint8_t(m|(1u<<(shift+(x&1))));
                    z+=dz;
                }
            }
        };
        scan(a,b);
        scan(b,c);
    }
    // A thin membrane rolls down gently before it meets the desktop.
    // Keep a subpixel rim and measure distance in thirds of a texel.
    bool roll(const Footprint &b,float bias) {
        int covered=0;
        constexpr float alpha[]={0,.25f,.25f,.5f,.25f,.5f,.5f,.75f,.25f,.5f,.5f,.75f,.5f,.75f,.75f,1};
        for(int y=b.y0;y<b.y1;++y) {
            for(int x=b.x0;x<b.x1;++x) {
                int i=y*width+x;
                const int m=mask[i];
                if (!m) {depth[i]=0;continue;}
                ++covered;
                float c=alpha[m&15];
                float z=depth[i]-bias;
                depth[i]=c*((m&16) ? std::clamp(.264f+.72f*z,.227f,.493f):
                                      std::clamp(.187f+1.40f*z,.138f,.538f));
                int d=(m&15)==15 ? 110 : int(3*c);
                d=std::min(d,3+std::min(mask[i-1],mask[i-width]));
                d=std::min(d,4+std::min(mask[i-width-1],mask[i-width+1]));
                mask[i]=uint8_t(d);
            }
        }
        for(int y=b.y1-1;y>=b.y0;--y) {
            for(int x=b.x1-1;x>=b.x0;--x) {
                int i=y*width+x;
                if (!mask[i]) continue;
                int d=std::min(int(mask[i]),3+std::min(mask[i+1],mask[i+width]));
                d=std::min(d,4+std::min(mask[i+width-1],mask[i+width+1]));
                mask[i]=uint8_t(d);
                float u=std::min(1.f,d*.0108f);
                depth[i]+=.441f*u*(2-u);
            }
        }
        return covered>=64;
    }
    void impress(const Footprint &b,uint8_t *out) {
        // The ramp follows the silhouette while the middle of the sheet
        // retains the broad contours and overlapping depth of the posed fur.
        constexpr float k[]={.270f,.188f,.099f,.046f,.021f,.008f,.003f};
        float row[width]{};
        const int left=b.x0-radius,right=b.x1+radius;
        for(int y=b.y0;y<b.y1;++y) {
            int line=y*width;
            std::copy(depth+line+b.x0,depth+line+b.x1,row+b.x0);
            for(int x=left;x<right;++x) {
                float v=row[x]*k[0];
                for(int d=1;d<=radius;++d) v+=k[d]*(row[x-d]+row[x+d]);
                depth[line+x]=v;
            }
        }
        std::memset(out,0,pixels);
        for(int y=b.y0-radius;y<b.y1+radius;++y) {
            const int line=y*width;
            for(int x=left;x<right;++x) {
                int i=line+x;
                float v=depth[i]*k[0];
                for(int d=1;d<=radius;++d) v+=k[d]*(depth[i-d*width]+depth[i+d*width]);
                out[i]=uint8_t(std::clamp(v,0.f,1.f)*255.f+.5f);
            }
        }
    }
    bool draw(SCRoamFrame f,uint8_t *out) {
        if (!(f.size>0.) || !std::isfinite(f.age+f.direction+f.beat+f.pace+f.elapsed+f.size)) return false;
        SCPortrait p{};
        Footprint b;
        if (!shadow::underwalk::sample(*actor,f,p) || !skin(p,b)) return false;
        if (b.x0<2*radius || b.x1>width-2*radius || b.y0<2*radius || b.y1>height-2*radius)
            return false;
        std::memset(mask,0,sizeof(mask));
        for(int y=b.y0;y<b.y1;++y) std::fill(depth+y*width+b.x0,depth+y*width+b.x1,-4.f);
        for(const auto &face:faces) raster(pose[face.a],pose[face.b],pose[face.c],face.soft);
        for(int y=b.y0-2*radius;y<b.y0;++y)
            std::fill(depth+y*width+b.x0-radius,depth+y*width+b.x1+radius,0.f);
        for(int y=b.y1;y<b.y1+2*radius;++y)
            std::fill(depth+y*width+b.x0-radius,depth+y*width+b.x1+radius,0.f);
        if (!roll(b,.112f+.246f*(1.f-std::abs(float(std::sin(p.yaw)))))) return false;
        impress(b,out);
        return true;
    }
};

SCPaperMesh *sc_paper_mesh_make(const SCModel *body,const SCModel *actor) {
    if (!body) return nullptr;
    try {
        std::unique_ptr<SCPaperMesh> p(new SCPaperMesh);
        return p->prepare(*body,actor?*actor:*body) ? p.release() : nullptr;
    } catch (...) {
        return nullptr;
    }
}
void sc_paper_mesh_free(SCPaperMesh *p) { delete p; }
int32_t sc_paper_mesh_draw(SCPaperMesh *p,SCRoamFrame f,uint8_t *out,int32_t count) {
    return p && out && count>=pixels && p->draw(f,out) ? 1:0;
}
