// Each decoration is clipped directly to the triangle surface of a complete
// mount. The same weighted vertices drive its cursor hit test and animation.
namespace {
void panelBounds(StudioCanvas &p,const SCWearKit &kit) {
    double x1=10,x2=-10,z1=10,z2=-10;
    for (auto k=p.start;k<p.end;++k) {
        V3 a=point(kit.vertices[kit.indices[k]]);
        x1=std::min(x1,a.x);x2=std::max(x2,a.x);
        z1=std::min(z1,a.z);z2=std::max(z2,a.z);
    }
    p.x=(x1+x2)*.5;p.z=(z1+z2)*.5;
    p.w=std::max(.0001,(x2-x1)*.005);
    p.h=std::max(.0001,(z2-z1)*.005);
}
struct PaintVertex {
    V3 weights;
    double x,z;
};
double area(SCPoint p,SCPoint a,SCPoint b) {
    return (p.x-a.x)*(b.y-a.y)-(p.y-a.y)*(b.x-a.x);
}
SCVertex interpolate(const SCVertex *v,const uint32_t *tri,V3 weights,int rgb,double relief) {
    V3 p{},n{};
    double influences[SCBoneLimit]{};
    double w[]={weights.x,weights.y,weights.z};
    for (int i=0;i<3;++i) {
        const SCVertex &a=v[tri[i]];
        p=p+point(a)*w[i];
        n=n+V3{a.normal[0],a.normal[1],a.normal[2]}*w[i];
        for (int j=0;j<4;++j) influences[a.bones[j]]+=a.weights[j]*w[i];
    }
    if (length(n)<1.e-9) n={0,-1,0};
    n=unit(n);p.y-=relief;
    SCVertex out{{float(p.x),float(p.y),float(p.z)},{float(n.x),float(n.y),float(n.z)},
                 {float(rgb>>8),float(rgb&255)},{},{}};
    int remaining=255;
    for (int j=0;j<4 && remaining;++j) {
        int joint=int(std::max_element(influences,influences+SCBoneLimit)-influences);
        int amt=std::clamp(int(std::round(influences[joint])),0,remaining);
        if (j==3) amt=remaining;
        if (!amt) {out.weights[0]+=uint8_t(remaining);break;}
        out.bones[j]=uint8_t(joint);
        out.weights[j]=uint8_t(amt);remaining-=amt;
        influences[joint]=0;
    }
    return out;
}

int clipEdge(const PaintVertex *src,int n,PaintVertex *dst,SCPoint a,SCPoint b) {
    int count=0;
    auto prev=src[n-1];
    double u=area({prev.x,prev.z},a,b);
    for (int i=0;i<n;++i) {
        auto cur=src[i];
        double v=area({cur.x,cur.z},a,b);
        if ((u>0 && v<0) || (u<0 && v>0)) {
            double t=u/(u-v);
            dst[count++]={prev.weights*(1-t)+cur.weights*t,prev.x+(cur.x-prev.x)*t,prev.z+(cur.z-prev.z)*t};
        }
        if (v<=0) dst[count++]=cur;
        prev=cur;u=v;
    }
    return count;
}
struct InkShape {
    std::array<SCPoint,24> edge{};
    int n;
    bool fan;
    explicit InkShape(int type):n(type==2?10:20),fan(type==1 || type==2) {
        for (int i=0;i<n;++i) {
            double a=i*tau/n;
            auto x=std::cos(a),z=std::sin(a);
            switch (type) {
                case 1:
                    edge[i]={x*(.11+.89*x*x),.13+(13*z+5*std::cos(2*a)+2*std::sin(3*a)-std::cos(4*a))/16}; break;
                case 2:{
                    double b=a+.25*tau;
                    double r=i%2?.52:1.;
                    edge[i]={r*std::cos(b),r*std::sin(b)};break;
                }
                case 3: edge[i]={1.64*soft(x,.43),.29*soft(z,.43)}; break;
                default: edge[i]={x,z};break;
            }
        }
    }
};
// Large overlapping collections of pins can otherwise amplify a single
// sticker onto thousands of hidden back surfaces. When the geometry budget
// is reached, bake ink into the existing vertex pigments in draw order.
void bakeMarks(SCWearKit &kit,const SCDecal *marks,int count) {
    for (int i=0;i<count;++i) {
        const auto &d=marks[i];
        const auto &p=kit.panel[d.mount];
        kit.anchor[i]={};
        if (p.start>=p.end) continue;
        const double r=std::clamp(std::min(p.w,p.h)*45.,.030,.083)*d.size*.01;
        const double x=p.x+d.x*p.w*p.side,z=p.z+d.y*p.h;
        InkShape stamp(d.shape);
        double best=1.e10;
        for (auto k=p.start;k<p.end;++k) {
            auto &v=kit.vertices[kit.indices[k]];
            auto a=point(v);
            if (v.normal[1]*p.side>.01) continue;
            SCPoint at{(a.x-x)/r,(a.z-z)/r};
            if (std::abs(at.x)>1.65 || std::abs(at.y)>1.13) continue;
            bool inside=false;
            for (int h=0,prev=stamp.n-1;h<stamp.n;prev=h++) {
                auto u=stamp.edge[h],b=stamp.edge[prev];
                if ((u.y>at.y)!=(b.y>at.y) && at.x<(b.x-u.x)*(at.y-u.y)/(b.y-u.y)+u.x)
                    inside=!inside;
            }
            if (!inside) continue;
            v.uv[0]=float(d.color>>8);
            v.uv[1]=float(d.color&255);
            const double score=at.x*at.x+at.y*at.y+.15*p.side*a.y;
            if (score<best) {best=score;kit.anchor[i]=v;}
        }
    }
}
bool addDecals(SCWearKit &kit,const SCDecal *marks,int count) {
    const auto baseSize=kit.vertices.size(),baseIndices=kit.indices.size();
    for (int j=0;j<count;++j) {
        auto d=marks[j];
        const auto &p=kit.panel[d.mount];
        if (p.start>=p.end) continue;
        double radius=std::clamp(std::min(p.w,p.h)*45.,.030,.083)*d.size*.01;
        const double x=p.x+d.x*p.w*p.side,z=p.z+d.y*p.h;
        const double lift=(.0018+.00020*j)*p.side;
        const double wide=d.shape==3?1.65:1.;
        InkShape stamp(d.shape);
        double closest=1.e10;
        for (uint32_t i=p.start;i<p.end;i+=3) {
            auto *idx=kit.indices.data()+i;
            const auto a=point(kit.vertices[idx[0]]),b=point(kit.vertices[idx[1]]),c=point(kit.vertices[idx[2]]);
            if ((std::min({a.x,b.x,c.x})>x+radius*wide) || (std::max({a.x,b.x,c.x})<x-radius*wide) ||
                (std::min({a.z,b.z,c.z})>z+radius*1.13) || (std::max({a.z,b.z,c.z})<z-radius*1.13)) continue;
            const auto n=unit(cross(b-a,c-a));
            if (-n.y*p.side<.025) continue;
            for (int w=0;w<(stamp.fan?stamp.n:1);++w) {
                std::array<PaintVertex,32> one{},two{};
                one[0]={{1,0,0},(a.x-x)/radius,(a.z-z)/radius};
                one[1]={{0,1,0},(b.x-x)/radius,(b.z-z)/radius};
                one[2]={{0,0,1},(c.x-x)/radius,(c.z-z)/radius};
                int n=3;
                auto *src=one.data(),*dst=two.data();
                const SCPoint wedge[3]={{0,0},stamp.edge[w],stamp.edge[(w+1)%stamp.n]};
                auto *boundary=stamp.fan?wedge:stamp.edge.data();
                int edges=stamp.fan?3:stamp.n;
                for (int k=0;k<edges && n>=3;++k) {
                    n=clipEdge(src,n,dst,boundary[k],boundary[(k+1)%edges]);
                    std::swap(src,dst);
                }
                if (n<3) continue;
                uint32_t start=uint32_t(kit.vertices.size());
                if (start>baseSize+96000) {
                    kit.vertices.resize(baseSize);
                    kit.indices.resize(baseIndices);
                    bakeMarks(kit,marks,count);
                    return true;
                }
                for (int k=0;k<n;++k) {
                    auto const &e=src[k];
                    auto v=interpolate(kit.vertices.data(),kit.indices.data()+i,e.weights,d.color,lift);
                    double score=e.x*e.x+e.z*e.z+.15*p.side*v.position[1];
                    if (score<closest) {closest=score;kit.anchor[j]=v;}
                    kit.vertices.push_back(v);
                }
                for (int k=1;k<n-1;++k) {
                    const auto a1=point(kit.vertices[start]);
                    const auto b1=point(kit.vertices[start+k]);
                    const auto c1=point(kit.vertices[start+k+1]);
                    if (length(cross(b1-a1,c1-a1))>1.e-10) kit.indices.insert(kit.indices.end(),{start,start+k,start+k+1});
                }
            }
        }
    }
    return true;
}

V3 projectWear(const SCVertex &v,const SCPortrait &pose,double width) {
    V3 p=point(v),a{};
    if ((v.bones[0]>=5 && v.bones[0]<=16) || v.bones[0]>=48) p.x*=width;
    for (int k=0;k<4;++k) {
        if (!v.weights[k]) continue;
        auto *m=pose.skin[v.bones[k]];
        auto at=[&](int i){return p.x*m[i]+p.y*m[i+1]+p.z*m[i+2]+m[i+3];};
        a=a+V3{at(0),at(4),at(8)}*(v.weights[k]/255.);
    }
    const double c=std::cos(pose.yaw),s=std::sin(pose.yaw),y=s*a.x+c*a.y;
    const double ce=std::cos(pose.elevation),se=std::sin(pose.elevation);
    return {pose.span*(c*a.x-s*a.y),-pose.span*(ce*a.z+se*y),se*a.z-ce*y};
}
} // namespace

int32_t sc_detail_pick(const SCWearKit *kit,const SCPortrait *pose,double width,
                       int32_t mount,SCPoint at,SCPoint *ink) {
    if (!kit || !pose || !ink || mount<1 || mount>4 || pose->boneCount<48 ||
        pose->boneCount>SCBoneLimit || !std::isfinite(at.x+at.y+pose->yaw+pose->span+pose->elevation) ||
        !(pose->span>0 && width>.1 && width<3)) return 0;
    const auto &panel=kit->panel[mount];
    if (panel.start>=panel.end) return 0;
    double best=-1.e10;
    SCPoint out{};
    bool found=false;
    for (uint32_t i=panel.start;i<panel.end;i+=3) {
        const auto *idx=kit->indices.data()+i;
        auto v=[&](int n)->const SCVertex& {return kit->vertices[idx[n]];};
        if (v(0).bones[0]>=pose->boneCount || v(1).bones[0]>=pose->boneCount || v(2).bones[0]>=pose->boneCount) return 0;
        const auto a=projectWear(v(0),*pose,width),b=projectWear(v(1),*pose,width),c=projectWear(v(2),*pose,width);
        const double den=(c.y-a.y)*(b.x-a.x)-(c.x-a.x)*(b.y-a.y);
        if (!std::isfinite(den) || std::abs(den)<1.e-10) continue;
        double u=((at.x-a.x)*(c.y-a.y)-(at.y-a.y)*(c.x-a.x))/den;
        double w=((at.y-a.y)*(b.x-a.x)-(at.x-a.x)*(b.y-a.y))/den;
        if (u<-.00001 || w<-.00001 || u+w>1.00001) continue;
        double z=a.z*(1-u-w)+b.z*u+c.z*w;
        if (z<=best) continue;
        best=z;
        auto q=point(v(0)),r=point(v(1))-q,s=point(v(2))-q;
        found=-unit(cross(r,s)).y*panel.side>.025;
        auto uv=panel.coordinates(q+r*u+s*w);
        out={std::clamp(std::round(uv.x),-100.,100.),std::clamp(std::round(uv.y),-100.,100.)};
    }
    if (found) *ink=out;
    return int(found);
}
int32_t sc_detail_decal_anchor(const SCWearKit *kit,int32_t i,SCVertex *anchor) {
    if (!kit || !anchor || i<0 || i>=SCDecalLimit || !kit->anchor[i].weights[0]) return 0;
    *anchor=kit->anchor[i];return 1;
}
