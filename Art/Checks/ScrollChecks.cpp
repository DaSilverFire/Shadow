#include "ShadowCore.h"
#include <cstdio>
#include <algorithm>
#include <cmath>
#include <cassert>
int main(int argc,char **argv) {
  int frames=0,bursts=0;
  double clearance=1e4,minSway=1e4,maxJump=0;
  auto settings=sc_defaults();
  settings.idleDelay=9;
  for(int k=1;k<argc;++k){
    auto model=sc_model_open(argv[k]);
    assert(model);
    for(double sign:{1.,-1.}) {
      SCInput in{};
      in.pointer={700,450};
      in.screen={-3000,-2000,9000,6000};
      in.scale=1;
      auto engine=sc_create(42);
      sc_use_model(engine,model);
      sc_cursor_mode(engine,2);
      double prev=0,first=-1,last=-1,a=1e5,b=-1e5;
      int runs=0;
      bool prior=false;
      for(int i=0;i<=426;i++){
        in.now=i/60.;
        in.scroll=i>=30&&i<222?sign*18.:0.;
        const auto out=sc_step(engine,settings,in);
        assert(out.hotspot.x==700&&out.hotspot.y==450);
        SCPortrait p{};
        sc_portrait(engine,&p);
        for(int j=0;j<p.boneCount;++j) for(float v:p.skin[j]) assert(std::isfinite(v));
        int stars=0;
        for(int j=0;j<p.markCount;++j) {
          auto &m=p.marks[j];
          if(m.kind==SCMarkStar){
            ++stars;
            SCPoint o=sc_tile_origin({},out.tile);
            clearance=std::min(clearance,std::min({m.at.x-o.x,m.at.y-o.y,o.x+out.tile-m.at.x,o.y+out.tile-m.at.y})-.7072*m.size);
          }
        }
        if(stars){
           if(!prior) {++runs; first=(i-222)/60.;}
           else maxJump=std::max(maxJump,std::abs(prev-p.head.x));
           prev=p.head.x;
           last=(i-222)/60.;
           a=std::min(a,p.head.x);
           b=std::max(b,p.head.x);
        }
        prior=stars;
        ++frames;
      }
      assert(runs==1 && first>=.16 && last-first>1.6 && !prior);
      bursts+=runs;
      minSway=std::min(minSway,b-a);
      if(k==1) printf("sign %.0f first %.3f last %.3f sway %.3f\n",sign,first,last,b-a);
      sc_destroy(engine);
    }
    sc_model_close(model);
  }
  printf("bodies %d frames %d bursts %d minSway %.3f maxHeadDX %.3f minMarkClearance %.3f\n",argc-1,frames,bursts,minSway,maxJump,clearance);
}
