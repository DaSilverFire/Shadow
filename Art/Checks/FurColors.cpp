// Exercise rest-space fur controls on the actual bodies and creator coats.
// No renderer or audio device is required. Pass Assets/Cats/*.cat.
#include "Model.hpp"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <limits>

namespace {
using C = SCFurColors;
using Field = int32_t C::*;
constexpr Field fields[] = {
    &C::coat,&C::light,&C::dark,&C::head,&C::muzzle,&C::nose,&C::ears,&C::innerEars,
    &C::chest,&C::belly,&C::back,&C::frontLegs,&C::backLegs,&C::frontPaws,&C::backPaws,&C::tail
};
int geometricNoses;
int total, calls;
C defaults() {
    C c{};
    for (Field field : fields) c.*field = -1;
    return c;
}
int color(const SCVertex &v) {
    assert(v.uv[0]>=0 && v.uv[0]<=65535 && v.uv[1]>=0 && v.uv[1]<=255);
    assert(v.uv[0]==int(v.uv[0]) && v.uv[1]==int(v.uv[1]));
    return int(v.uv[0])*256+int(v.uv[1]);
}

void exercise(const SCModel *m, int look) {
    const auto &msh=m->mesh;
    const auto n=msh.vertexCount;
    std::vector<SCVertex> base(msh.vertices,msh.vertices+n);
    if (look) assert(sc_model_look(m, look, -1, base.data(), n));
    const auto bytes=base.size()*sizeof(SCVertex);
    auto output=base;
    const auto same=[&]{return std::memcmp(base.data(),output.data(),bytes)==0;};
    const auto valid=[&](C c){return sc_fur_colors(m,c,output.data(),n);};
    C c=defaults();
    assert(!sc_fur_colors(nullptr,c,output.data(),n));
    assert(!sc_fur_colors(m,c,nullptr,n));
    assert(!sc_fur_colors(m,c,output.data(),n-1));
    assert(!sc_fur_colors(m,c,output.data(),n+1));
    assert(valid(c)&&same());
    auto &fur=output[msh.indices[msh.parts[0].first]];
    fur.uv[1]=std::numeric_limits<float>::quiet_NaN();
    c.head=0xffffff;
    assert(!valid(c));
    output=base;
    c=defaults();
    for (Field field : fields) {
        for (int invalid : {-2,0x1000000,std::numeric_limits<int32_t>::max()}) {
            c.*field=invalid;
            assert(!valid(c)&&same());
        }
        c=defaults();
    }

    std::vector<int> part(n,-1);
    for (int i=0; i<msh.partCount; ++i) {
        const auto &run=msh.parts[i];
        const int material=msh.paints[run.paint].kind;
        for (uint32_t j=0;j<run.count;++j)
            part[msh.indices[run.first+j]]=material==SCPaintByAngle||material==SCPaintDyed ? i:-1;
    }
    for (int i=0;i<int(std::size(fields));++i) {
        output=base;
        c=defaults();
        c.*fields[i]=0x23e9bf;
        assert(valid(c));
        int changed=0;
        for (int v=0;v<n;++v) {
            const auto &old=base[v],&now=output[v];
            if (std::memcmp(&old,&now,sizeof(SCVertex))==0) continue;
            ++changed;
            assert(std::memcmp(old.position,now.position,sizeof(now.position))==0);
            assert(std::memcmp(old.normal,now.normal,sizeof(now.normal))==0);
            assert(std::memcmp(old.bones,now.bones,sizeof(now.bones))==0);
            assert(std::memcmp(old.weights,now.weights,sizeof(now.weights))==0);
            assert(color(old)!=color(now));
            const auto p=part[v];
            assert(p>=0 && p<=5);
            if (i==3 || i==4) assert(p==2);
            if (i==5 || p==3) assert(p==3 && i==5);
            if (i==6 || i==7) assert(p==2 || p==4 || p==5);
            if (i>=8 && i<15) assert(p==0);
            if (i==15) assert(p==1);
        }
        ++calls;
        // Cats and rabbits use a procedural nose instead of a separate mesh.
        if (i==5 && !m->dog) assert(changed==0);
        else {
            assert(changed>=40);
            if (i==5) ++geometricNoses;
        }
    }
    output=base;
    c=defaults();
    c.frontPaws=0xffffff;
    c.backPaws=0x000000;
    c.tail=0x6523ad;
    c.belly=0xcc6146;
    c.muzzle=0x76fff6;
    assert(valid(c)&&!same());
    // Verify bright front paws and black rear paws are independent even
    // on a pet that started out completely white or completely black.
    int fore=0,rear=0,tail=0;
    for (int v=0;v<n;++v) {
        if (part[v]==0 && output[v].position[2]<.20f) {
            const auto joint=output[v].bones[0];
            const int rgb=color(output[v]);
            if ((joint==19 || joint==22) && (rgb&255)>=200 && rgb==(rgb&255)*0x010101) ++fore;
            if ((joint==26 || joint==30) && color(output[v])==0x000000) ++rear;
        }
        if (part[v]==1 && color(output[v])!=color(base[v])) ++tail;
    }
    assert(fore>100 && rear>100 && tail>100);
    const auto once=output;
    output=base;
    assert(valid(c)&&std::memcmp(once.data(),output.data(),bytes)==0);
    if (!look && !std::strcmp(m->name,"Shadow")) {
        // Explicit patches on a solid coat form soft socks, bib and tips.
        output=base;
        c=defaults();
        c.light=0x6dd6ff;
        c.dark=0xee785e;
        assert(valid(c));
        int bib=0,socks=0,tips=0,lining=0;
        for(int i=0;i<n;++i) {
            if (part[i]<0) continue;
            const int rgb=color(output[i]);
            if (part[i]==0 && (rgb&255)>220 && ((rgb>>8)&255)>160) {
                if (output[i].position[2]>.60) ++bib;
                if (output[i].position[2]<.20) ++socks;
            }
            if (part[i]==1 && rgb!=0) ++tips;
            if (part[i]==2 && rgb!=0) ++lining;
        }
        assert(bib>50 && socks>100 && tips>20 && lining>50);
    }
    ++total;
}
} // namespace

int main(int argc,char **argv) {
    assert(argc>1);
    for (int i=1;i<argc;++i) {
        auto m=SCModel::open(argv[i]);
        assert(m);
        exercise(m.get(),0);
        for (int look=1;look<=sc_look_count();++look)
            if (!std::strcmp(sc_look_info(look).base,m->name)) exercise(m.get(),look);
    }
    std::printf("%d pets, %d bodies and looks, %d field checks, %d nose meshes and %d procedural noses.\n",
                argc-1,total,calls,geometricNoses,total-geometricNoses);
}
