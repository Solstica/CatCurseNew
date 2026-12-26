#include "cat_controller.h"
#include "surface.h"
#include <cstdio>
#include <chrono>
struct Target {
    cat::Canvas2D c;
    cat::RasterScratch sc;
    std::vector<uint32_t> data;
    int side=0;
    Target(){ c.setScratch(&sc); }
    void ensureSize(int n,int){if(side!=n){side=n;data.assign(n*n,0xdeadbeef);c.resize(n,n,data.data());}}
    auto bits(){return data.data();}
    auto& canvas(){return c;}
};
int main(){
using namespace cat;
CatRig rig; CatRig::DrawOpts o;
for(int coat=0;coat<3;++coat)for(int n:{240,360,480}){
    Target t;SpriteSurface s;s.configure(n);o.coat=CatCoat(coat);
    std::vector<uint32_t> full(n*n);
    int large=0;
    for(int j=0;j<180;++j){
        auto pose=CatClips::instance().eval(ClipId(j%16),(j/16)*0.083);
        o.scale=.78;o.x=120+j%5*.1;o.y=152;
        if(!s.render(t,j*20,[&](auto& c){c.save();c.scale(n/240.,n/240.);rig.draw(c,pose,o);c.restore();}))return 2;
        std::fill(full.begin(),full.end(),0);
        for(int y=0;y<s.side;++y)std::copy_n(t.bits()+y*s.side,s.side,full.data()+(y+s.offset)*n+s.offset);
        fwrite(full.data(),4,n*n,stdout);
        large+=s.side==n;
    }
    fprintf(stderr,"%d %d small=%d full=%d retry=%u scratch=%zu grid=%llu\n",coat,n,s.small,large,s.fallbacks,t.sc.cover.capacity()*4+t.sc.clipMask.capacity(),rig.storage());
}
return 0;
}
