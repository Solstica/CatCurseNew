// Linux/Windows offscreen regression using the real pointer controller, bones, DPI
// transform, size-adaptive DIB and the same alpha threshold on both revisions.
// The test samples settled edges at 0.9..10.0 s, not motion approaching the edge.
#include "habits.h"
#include "surface.h"
#include <cstdio>
#include <vector>
using namespace cat;
struct Target {
    Canvas2D c; RasterScratch sc; std::vector<uint32_t> data; int s=0;
    Target(){c.setScratch(&sc);}
    void ensureSize(int n,int){if(s!=n){s=n;data.assign(n*n,0);c.resize(n,n,data.data());}}
    auto bits(){return data.data();} auto& canvas(){return c;}
};
struct Layout{int dip,ax,ay;};
Layout layout(int s){return s==55?Layout{200,100,127}:s==78?Layout{240,120,152}:Layout{300,150,190};}
struct Vis{int in=0,total=0,failed=0;};
Vis capture(const Pounce::Frame& f,int size,double dpi,int ml,int mt,int mw,int mh,
            Target& target,SpriteSurface& surface,CatRig& rig,double now){
    const auto b=layout(size);
    int left=ml+std::lround((std::round(f.x)-b.ax)*dpi),top=mt+std::lround((std::round(f.y)-b.ay)*dpi);
    double lx=(left-ml)/dpi,ly=(top-mt)/dpi;
    bool ok=surface.render(target,now,[&](auto& c){
        c.save();c.scale(dpi,dpi);c.translate(-lx,-ly);
        CatRig::DrawOpts o;o.x=f.x;o.y=f.y;o.scale=f.scale;o.hasView=true;
        o.view[2]=mw/dpi;o.view[3]=mh/dpi;o.coat=CatCoat::Calico;
        rig.draw(c,f.pose,o);c.restore();
    });
    if(!ok)return {0,1,1};
    Vis v;
    for(int y=0;y<target.s;y++)for(int x=0;x<target.s;x++)if((target.data[y*target.s+x]>>24)>=80){
        const int X=left+surface.offset+x,Y=top+surface.offset+y;
        ++v.total;
        v.in+=X>=ml&&X<ml+mw&&Y>=mt&&Y<mt+mh;
    }
    return v;
}
int main(){
    CatRig rig;
    int snapshots=0,missing=0,bad=0,culled=0,released=0;
    double worst=1,edgeWorst[8]={1,1,1,1,1,1,1,1};
    const char* names[]={"L","R","T","B","LT","RT","LB","RB"};
    constexpr int w=1440,h=960,ml=-1440,mt=-120;
    for(int size:{55,78,116})for(double dpi:{1.,1.25,1.5,2.})for(int edge=0;edge<8;++edge){
        const int px[]={0,w-1,w/2,w/2,0,w-1,0,w-1},py[]={h/2,h/2,0,h-1,0,0,h-1,h-1};
        const double sc=size*.01;CatController ctrl(w*.5/dpi,h*.5/dpi,sc,false);
        ctrl.setBounds(w/dpi,h/dpi);ctrl.pointerMove(px[edge]/dpi,py[edge]/dpi,0);
        Habits a;SpriteSurface surface;surface.configure(std::lround(layout(size).dip*dpi));Target target;
        for(int tick=0;tick<=621;tick++){
            double now=tick*1000./60.;
            if(tick==601){a.motion(now);ctrl.pointerMove(w*.5/dpi,h*.5/dpi,now);}
            auto f=ctrl.update(1./60.,now);
            a.animate(f,now,tick<=600?now:now-601*1000./60.,w/dpi,h/dpi);
            if(tick==621){if(a.current==Habits::Peek)++bad;else ++released;}
            if(tick!=54&&tick!=92&&tick!=164&&tick!=233&&tick!=324&&tick!=469&&tick!=600)continue;
            ++snapshots;auto m=capture(f,size,dpi,ml,mt,w,h,target,surface,rig,now);
            if(a.current!=Habits::Peek)++missing;
            double ratio=m.total?double(m.in)/m.total:0.;
            if(ratio<.995 || m.failed)++bad;
            worst=std::min(worst,ratio);edgeWorst[edge]=std::min(edgeWorst[edge],ratio);culled+=m.failed;
        }
    }
    std::printf("settled snapshots=%d; missing Peek=%d; min visible alpha>=80: %.4f%%; full-DIB failures=%d; releases=%d; failed=%d\n",snapshots,missing,100*worst,culled,released,bad);
    for(int i=0;i<8;i++)std::printf("%s=%.3f%% ",names[i],edgeWorst[i]*100);
    std::puts("");
    return bad||missing?1:0;
}
