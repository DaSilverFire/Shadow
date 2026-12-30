// Link with ShadowCore. Run with Assets/Cats/Lotus.cat and Assets/Cats/Kiwi.cat.
// Project the articulated tail triangles into a narrow XY grid. Test each
// visible paw, digit and pad vertex against its column via odd-even ray
// crossings. Keep the same 120 phases per gait for both motion families.
#include "ShadowCore.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cassert>
#include <vector>
using Point=std::array<double,3>;
Point operator-(Point a,Point b){for(int i=0;i<3;i++)a[i]-=b[i];return a;}
Point cross(Point a,Point b){return {a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]};}
double dot(Point a,Point b){return a[0]*b[0]+a[1]*b[1]+a[2]*b[2];}
constexpr int N=24;
int main(int argc,char **argv) {
    if (argc!=3) return 2;
    int failures=0;
    for(int k=1;k<argc;k++){
        auto m=sc_model_open(argv[k]);
        if (!m || sc_model_species(m)!=(k==1?SCSpeciesOtter:SCSpeciesFerret)) return 2;
        auto mesh=sc_model_mesh(m);auto tail=mesh.parts[1];
        const uint32_t begin=*std::min_element(mesh.indices+tail.first,mesh.indices+tail.first+tail.count);
        const uint32_t end=*std::max_element(mesh.indices+tail.first,mesh.indices+tail.first+tail.count)+1;
        std::vector<int> feet;
        std::vector<Point> v(mesh.vertexCount);
        std::array<std::vector<int>,N*N> bins;
        for(int i=0;i<mesh.vertexCount;++i) {
            int b=mesh.vertices[i].bones[0];
            if (b==26 || b==30 || b==19 || b==22) feet.push_back(i);
        }
        if (feet.size()<11000 || !tail.count || tail.count%3) return 2;
        std::printf("%s %zu foot vertices\n",argv[k],feet.size());
        for(int c:{SCWalk,SCRun,SCTiptoe,SCTrot,SCCanter}){
            int counts=0,worst=0,first=-1,worstFrame=0,worstBone=0;
            double minimum=100;
            constexpr int steps=120;
            for(int s=0;s<steps;s++){
                SCPortrait pose{};
                sc_model_portrait(m,c,double(s)/steps,-2.48,72,&pose);
                auto skin=[&](int i){
                    auto &pt=mesh.vertices[i];Point p{};
                    for(int b=0;b<4;b++)if(pt.weights[b]){
                        auto *row=pose.skin[pt.bones[b]];
                        for(int j=0;j<3;j++,row+=4)
                            p[j]+=pt.weights[b]*(row[0]*pt.position[0]+row[1]*pt.position[1]+row[2]*pt.position[2]+row[3])/255.;
                    }
                    return p;
                };
                for(auto& x:bins)x.clear();
                Point lo{100,100,100},hi{-100,-100,-100};
                for(unsigned j=begin;j<end;j++){
                    v[j]=skin(j);
                    for(int a=0;a<3;a++){lo[a]=std::min(lo[a],v[j][a]);hi[a]=std::max(hi[a],v[j][a]);}
                }
                minimum=std::min(minimum,lo[2]);
                auto index=[&](double x,int col){return std::clamp(int((x-lo[col])*N/(hi[col]-lo[col])),0,N-1);};
                for(unsigned i=tail.first;i<tail.first+tail.count;i+=3) {
                    auto a=v[mesh.indices[i]],b=v[mesh.indices[i+1]],c=v[mesh.indices[i+2]];
                    int x0=index(std::min({a[0],b[0],c[0]}),0),x1=index(std::max({a[0],b[0],c[0]}),0);
                    int y0=index(std::min({a[1],b[1],c[1]}),1),y1=index(std::max({a[1],b[1],c[1]}),1);
                    for(int x=x0;x<=x1;x++)for(int y=y0;y<=y1;y++) bins[y*N+x].push_back(i);
                }
                int hits=0,which=-1;
                for(int id:feet){
                    auto p=skin(id);
                    if(p[0]<lo[0] || p[1]<lo[1] || p[2]<lo[2] || p[0]>hi[0] || p[1]>hi[1] || p[2]>hi[2])continue;
                    int inside=0;
                    for(int j:bins[index(p[1],1)*N+index(p[0],0)]){
                        Point a=v[mesh.indices[j]],u=v[mesh.indices[j+1]]-a,v0=v[mesh.indices[j+2]]-a,r=p-a;
                        Point q0=cross({0.,0.,1.},v0),q1=cross(r,u);
                        double det=dot(u,q0);if(std::abs(det)<1.e-10)continue;
                        double x=dot(r,q0)/det,y=q1[2]/det,t=dot(v0,q1)/det;
                        inside+=(x>=0&&x<=1&&y>=0&&x+y<=1&&t>0);
                    }
                    if(inside%2){hits++;which=mesh.vertices[id].bones[0];}
                }
                if(hits>0){
                   if(first<0)first=s;
                   if(hits>worst){worst=hits;worstFrame=s;worstBone=which;}
                   counts++;
                }
            }
            std::printf("clip %d frame overlaps %d/%d first %d worst %d at %d/120 bone %d tail floor %.5f\n",c,counts,steps,first,worst,worstFrame,worstBone,minimum);
            if (counts>0 || !std::isfinite(minimum) || minimum<0.) ++failures;
            std::fflush(stdout);
        }
        sc_model_close(m);
    }
    return failures ? 1 : 0;
}
