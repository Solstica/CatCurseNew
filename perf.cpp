#include "cat_controller.h"
#include <cstdio>
#include <ctime>
int main(){
    cat::CatRig rig; cat::Canvas2D c; cat::CatRig::DrawOpts o;
    cat::RasterScratch scratch; c.setScratch(&scratch);
#ifdef LITE2
    c.resize(360,360);
#else
    c.resize(224,224);c.viewport(360,360,68,68);
#endif
    o.x=120;o.y=152;o.scale=0.78;
    for(int k=0;k<3;k++){
        o.coat=cat::CatCoat(k);
        clock_t t=0;
        for(int j=0;j<340;j++){
            if(j==20)t=clock();
            c.resetState();c.clear();c.scale(1.5,1.5);
            auto pose=cat::CatClips::instance().eval(cat::ClipId(j%16),((j/16)%11)*0.083);
            rig.draw(c,pose,o);
#ifndef LITE2
            if(c.overflow())return 2;
#endif
        }
        printf("%d %.4f %llu %zu\n",k,1000.*(clock()-t)/CLOCKS_PER_SEC/320,rig.storage(),scratch.cover.capacity()*4+scratch.clipMask.capacity());
    }
}
