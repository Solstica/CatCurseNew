#define main pixel_test
#include "surface_test.cpp"
#undef main
int main(){
    Target target;
    cat::SpriteSurface s;
    cat::CatRig rig;
    cat::CatRig::DrawOpts o;
    o.scale=.78;o.coat=cat::CatCoat::Calico;
    for(int n:{240,360,480}){
        s.configure(n);
        for(int i=0;i<12;++i){
            int phase=i%4;
            o.x=phase==1?42:120;o.y=152;
            auto q=cat::CatClips::instance().eval(cat::ClipId::Sit,.1);
            auto draw=[&](auto& c){c.save();c.scale(n/240.,n/240.);rig.draw(c,q,o);c.restore();};
            if(phase==3){rig.releaseGrid();target.sc=cat::RasterScratch{};}
            if(!s.render(target,(i/4)*3000+phase*750,draw))return 1;
            if((s.side==n)!=(phase!=0))return 2;
            cat::Canvas2D ref;ref.resize(n,n);ref.clear();draw(ref);
            for(int y=0;y<n;y++)for(int x=0;x<n;x++){
                int u=x-s.offset,v=y-s.offset;
                auto value=unsigned(u)<unsigned(s.side)&&unsigned(v)<unsigned(s.side)?target.bits()[v*s.side+u]:0u;
                if(value!=ref.pixels()[y*n+x])return 3;
            }
        }
    }
    printf("fallbacks=%u\n",s.fallbacks);
    return s.fallbacks==9?0:4;
}
