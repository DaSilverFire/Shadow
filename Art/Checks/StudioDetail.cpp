// Offline stock-model audit, including animated accessories, mirror-asymmetric
// face edits and legacy no-op equivalence. Pass Assets/Cats/*.cat.
#include "Model.hpp"
#include <cstdio>
#include <cstdlib>
#include <cstring>

namespace {
const char *pet="";
int iteration=0, tested=0, meshes=0, samples=0, marks=0;
void check(bool ok,const char *label) {
    ++tested;
    if (ok) return;
    std::fprintf(stderr,"%s, case %d failed: %s\n",pet,iteration,label);
    std::exit(1);
}
using shadow::V3;
using shadow::length;
using shadow::dot;
using shadow::cross;
V3 read(const float *a) {return {a[0],a[1],a[2]};}
void verify(const SCMemeMesh &mesh) {
    ++meshes;
    check(mesh.vertices && mesh.vertexCount>0 && mesh.vertexCount<310000,"vertex count");
    check(mesh.indices && mesh.indexCount>0 && mesh.indexCount%3==0,"indices");
    for (int i=0;i<mesh.vertexCount;++i) {
        const auto &q=mesh.vertices[i];
        int total=0;
        for (int k=0;k<4;++k) {
            check(q.bones[k]<59,"invalid joint");
            total+=q.weights[k];
        }
        check(total==255,"invalid weights");
        check(std::abs(length(read(q.normal))-1)<.0002,"normal length");
        check(length(read(q.position))<4.5,"bind bounds");
        check(q.uv[0]>=0 && q.uv[0]<=65535 && q.uv[1]>=0 && q.uv[1]<=255,"pigment");
    }
    for (int i=0;i<mesh.indexCount;i+=3) {
        auto *t=mesh.indices+i;
        for (int j=0;j<3;++j) check(t[j]<uint32_t(mesh.vertexCount),"out of range triangle");
        auto a=read(mesh.vertices[t[0]].position);
        auto b=read(mesh.vertices[t[1]].position);
        auto c=read(mesh.vertices[t[2]].position);
        check(length(cross(b-a,c-a))>1.e-12,"degenerate");
    }
}
void probe(const SCModel &m) {
    auto &src=m.mesh;
    const int n=src.vertexCount;
    const size_t bytes=sizeof(SCVertex)*n;
    std::vector<SCVertex> v(src.vertices,src.vertices+n);
    SCStudioDetail d{};
    d.hairColor=d.furColor=d.browColor=-1;
    check(sc_detail_fit(&m,d,v.data(),n)==1 && std::memcmp(v.data(),src.vertices,bytes)==0,"zero changed mesh");
    check(!sc_detail_fit(&m,d,const_cast<SCVertex *>(src.vertices),n),"writable bind");
    SCWearPart parts[]={{1,0,0x554e9c,0,0,0,100,0},{2,0,0x4f3271,0,0,0,100,0},
                       {3,0,0xe16858,0,0,0,100,0},{3,2,0xffdb8f,0,0,0,100,0},{4,0,0xff6944,0,0,0,100,0}};
    SCDecal stickers[]={{1,2,0,37,114,0xffdf88},{2,1,0,10,95,0x78293b},
                        {3,0,0,-66,118,0x423486},{4,3,10,-28,116,0xfcfaf3}};
    for (int i=1;i<=5;++i) {
        iteration=i;
        std::memcpy(v.data(),src.vertices,bytes);
        const int sign=(i%2?1:-1);
        d.eyeL=i;d.eyeR=6-i;d.pupil=i%5;d.brow=1+i%4;d.lash=1+i%3;
        d.earL=i%5;d.earR=(i+2)%5;d.lengthL=sign*100;d.lengthR=-d.lengthL;
        d.tiltL=-sign*100;d.tiltR=-d.tiltL;
        d.fur=100;d.earTufts=100;d.cheekTufts=100;
        d.mane=i%4;d.hair=i%5;d.bounce=100;
        SCFaceParts f{1,i%3+1,3,0xde785d,0x58bad2,-1,-1,{}};
        if (i==4) f.sculpt={100,80,-83,80,100,100,100,34,-70};
        if (i==5) f.sculpt={-100,-75,100,30,-100,100,-100,-32,84};
        check(sc_creator_face(&m,f.sculpt,v.data(),n)==1,"face sculpt");
        check(sc_detail_fit(&m,d,v.data(),n)==1,"ear fit");
        for (int k=0;k<n;++k) {
            const auto &a=src.vertices[k],&b=v[k];
            check(!std::memcmp(a.weights,b.weights,4) && !std::memcmp(a.bones,b.bones,4),"changed binding");
            if (a.bones[0]>=17 || a.position[2]<.26) check(!std::memcmp(&a,&b,sizeof(SCVertex)),"paw or tail changed");
            check(length(read(a.position)-read(b.position))<.66,"deformation");
        }
        SCMemeMesh face{},wear{};
        auto *eyes=sc_detail_face(&m,f,d,v.data(),n,&face);
        auto *garment=sc_detail_wear(&m,parts,5,v.data(),n,d,stickers,4,&wear);
        check(eyes!=nullptr,"3D face");
        check(garment!=nullptr,"accessories");
        verify(face);verify(wear);
        SCVertex mark{};
        check(sc_detail_decal_anchor(garment,0,&mark)==1,"hat ink");
        check(!sc_detail_decal_anchor(garment,-1,&mark) && !sc_detail_decal_anchor(garment,4,&mark),"index rejected");
        for (int j=0;j<4;++j) marks+=sc_detail_decal_anchor(garment,j,&mark);
        for (int clip:{SCIdle,SCWalk,SCRun,SCPurr,SCSleep,SCMeow}) for (int turn=0;turn<8;++turn) {
            ++samples;
            SCPortrait p{};
            sc_model_portrait(&m,clip,.11*turn,turn*.785398163397,96,&p);
            sc_creator_face_pose(&m,f.sculpt,&p);
            sc_face_pose(&m,f,&p);
            const auto body=p;
            sc_detail_pose(&m,d,&p);
            check(p.boneCount==59,"kit palette size");
            check(!std::memcmp(p.skin,body.skin,49*12*sizeof(float)),"overwrote original palette");
            for (int k=49;k<59;++k) for (float value:p.skin[k]) check(std::isfinite(value),"finite transform");
            if (turn==0 && clip==SCIdle) {
                SCVertex a{};
                check(sc_detail_decal_anchor(garment,0,&a),"missing anchor");
                auto *row=p.skin[a.bones[0]];
                auto r=read(a.position);
                double y=dot(read(row+4),r)+row[7],z=dot(read(row+8),r)+row[11];
                SCPoint q{p.span*(dot(read(row),r)+row[3]),-p.span*(y*std::sin(p.elevation)+z*std::cos(p.elevation))},out{};
                check(sc_detail_pick(garment,&p,1,1,q,&out)==1 && std::abs(out.x)<15 && std::abs(out.y-37)<18,"decal projection");
            }
        }
        sc_wear_free(garment);sc_face_free(eyes);
    }
    d.pupil=5;
    check(!sc_detail_valid(d,nullptr,0),"pupil range");
    d.pupil=2;stickers[1].color=0x1000000;
    check(!sc_detail_valid(d,stickers,4),"RGB range");
    check(!sc_detail_valid(d,stickers,33),"decal limit");
    check(!sc_detail_valid(d,nullptr,1),"null decals");
}
}
int main(int argc,char **argv) {
    check(argc>1,"pass .cat files");
    for (int i=1;i<argc;++i) {
        pet=argv[i];iteration=0;
        auto m=SCModel::open(pet);
        check(bool(m),"open");probe(*m);
    }
    std::printf("StudioDetail PASS %d templates, %d meshes, %d projected poses, %d painted anchors, %d assertions\n",
                argc-1,meshes,samples,marks,tested);
}
