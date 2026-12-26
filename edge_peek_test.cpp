#include "habits.h"
#include "surface.h"
#include <cassert>
#include <cstdio>
#include <cstring>
#include <vector>
using namespace cat;
static const double W=640,H=400;
static Pounce::Frame sample(EdgeSide s,int corner=0,double scale=.78){
    Pounce::Frame f;f.x=W*.5;f.y=H*.68;f.scale=scale;f.hotX=W*.5;f.hotY=H*.5;
    if(s==EdgeSide::Left||s==EdgeSide::Right){
        f.hotX=s==EdgeSide::Left?0.:W-1.;if(corner)f.hotY=corner<0?0:H-1.;
        f.x= s==EdgeSide::Left?90:W-90;
        f.y=corner<0?90:corner>0?H-40:H*.5;
    }else{
        f.hotY=s==EdgeSide::Top?0.:H-1.;if(corner)f.hotX=corner<0?0:W-1.;
        f.y=s==EdgeSide::Top?105:H-65;
        f.x=corner<0?80:corner>0?W-80:W*.5;
    }
    f.pose=CatPose::rest();f.pose.root.yaw=.4;return f;
}
static void draw(Canvas2D& c,CatRig& rig,const EdgePeek& a,const Pounce::Frame& f,CatCoat coat=CatCoat::Calico){
    if(a.hidden())return;
    CatRig::DrawOpts o;o.x=f.x;o.y=f.y;o.scale=f.scale;o.coat=coat;
    o.eyeAlpha=a.eyeAlpha();o.hideFangs=a.hideFangs();
    if(a.peeking()){
        c.save();c.translate(f.x,f.y);c.rotate(a.rotation());c.translate(-f.x,-f.y);
        o.shadow=false;o.fx=false;rig.draw(c,f.pose,o);c.restore();
    }else rig.draw(c,f.pose,o);
}
struct Target{
    Canvas2D c;RasterScratch scratch;std::vector<uint32_t> data;int n=0;
    Target(){c.setScratch(&scratch);}
    void ensureSize(int w,int){if(n!=w){n=w;data.assign(n*n,0);c.resize(n,n,data.data());}}
    auto bits(){return data.data();} auto& canvas(){return c;}
};
struct Layout{int dip,ax,ay;};
static Layout layout(double sc){return sc==.55?Layout{200,100,127}:sc==.78?Layout{240,120,152}:Layout{300,150,190};}
int main(int argc,char**argv){
    bool preview=argc>1&&!std::strcmp(argv[1],"--preview");
    CatRig rig;
    if(preview){
        int sideIndex=argc>2?atoi(argv[2]):0;
        EdgeSide sides[]={EdgeSide::Left,EdgeSide::Right,EdgeSide::Top,EdgeSide::Bottom};
        auto side=sides[sideIndex%4];Canvas2D c;c.resize(int(W),int(H));
        auto f=sample(side,0,1.16);EdgePeek a;a.start(f,side,W,H,0);
        for(int i=0;i<200;i++){
            double now=i*1000./24.;
            if(now>=6300){f.hotX=W*.5;f.hotY=H*.58;}
            a.advance(f,now,now<6300.);
            c.resetState();c.clear();std::fill_n(c.pixels(),int(W*H),0xff314453u);
            draw(c,rig,a,f);
            for(int dy=-2;dy<=2;dy++)for(int dx=-2;dx<=2;dx++){
                int x=int(f.hotX)+dx,y=int(f.hotY)+dy;
                if(x>=0&&x<W&&y>=0&&y<H&&dx*dx+dy*dy<=5)c.pixels()[y*int(W)+x]=0xffb5ee82u;
            }
            fwrite(c.pixels(),4,int(W*H),stdout);
        }
        return 0;
    }
    {
        EdgeBox m{0,0,1920,1080};
        std::vector<EdgeBox> monitors{{-1280,-300,0,700},m,{1920,300,3200,1200},{0,-1000,1000,0}};
        assert(OuterEdges::choose(m,0,300,6,monitors)==EdgeSide::None);
        assert(OuterEdges::choose(m,0,950,6,monitors)==EdgeSide::Left);
        assert(OuterEdges::choose(m,1919,500,6,monitors)==EdgeSide::None);
        assert(OuterEdges::choose(m,1919,200,6,monitors)==EdgeSide::Right);
        assert(OuterEdges::choose(m,400,0,6,monitors)==EdgeSide::None);
        assert(OuterEdges::choose(m,1200,0,6,monitors)==EdgeSide::Top);
        assert(OuterEdges::choose(m,0,0,6,monitors)==EdgeSide::None);
        assert(OuterEdges::choose(m,1919,0,6,monitors)==EdgeSide::Right);
        assert(OuterEdges::choose(m,1908,280,12,monitors)==EdgeSide::Right);
        assert(OuterEdges::choose(m,1906,280,12,monitors)==EdgeSide::None);
    }
    int frames=0,hidden=0,peekFrames=0,returned=0,checks=0,fail=0;
    for(auto side:{EdgeSide::Left,EdgeSide::Right,EdgeSide::Top,EdgeSide::Bottom})
    for(int corner:{-1,0,1})for(double sc:{.55,.78,1.16})for(double dpi:{1.,1.25,1.5,2.}){
        auto f=sample(side,corner,sc);EdgePeek a;a.start(f,side,W,H,0);
        const auto b=layout(sc);Target target;SpriteSurface surface;surface.configure(int(std::round(b.dip*dpi)));
        const auto coat=frames%3==0?CatCoat::Black:frames%3==1?CatCoat::Orange:CatCoat::Calico;
        bool lookL=false,lookR=false,yawn=false,closedEyes=false,seenHidden=false;
        for(int tick=0;tick<=165;tick++){
            double now=tick*40.;
            bool near=now<5920;
            if(!near){f.hotX=W*.5;f.hotY=H*.5;}
            auto prior=f;a.advance(f,now,near);++checks;
            if(a.phase==EdgePeek::Observe){lookL|=f.pose.head.yaw<-.5;lookR|=f.pose.head.yaw>.5;}
            if(a.phase==EdgePeek::Yawn&&f.pose.mouth.open>.7){yawn=true;closedEyes|=a.eyeAlpha()<.0001&&a.hideFangs();}
            if(a.phase==EdgePeek::Hidden)seenHidden=true;
            if(a.hidden()&&a.active())++hidden;
            if(!a.active()){++returned;break;}
            // Use exactly the application's physical placement and fallback,
            // after applying edge rotation about the ground anchor. Then
            // calculate visible pixels only within the clipped monitor.
            if(tick%4!=0&&a.phase!=EdgePeek::Yawn)continue;
            const auto box=layout(sc);
            auto l=std::lround((std::round(f.x)-box.ax)*dpi),t=std::lround((std::round(f.y)-box.ay)*dpi);
            bool ok=surface.render(target,now,[&](Canvas2D& c){
                c.save();c.scale(dpi,dpi);c.translate(-l/dpi,-t/dpi);draw(c,rig,a,f,coat);c.restore();
            });
            if(!ok){std::fprintf(stderr,"surface overflow %d %d %.2f %.2f phase=%d now=%.1f\n",int(side),corner,sc,dpi,a.phase,now);++fail;continue;}
            size_t vis=0,total=0;
            for(int y=0;y<target.n;y++)for(int x=0;x<target.n;x++)if((target.data[y*target.n+x]>>24)>=80){
                ++total;
                double xx=(l+surface.offset+x)/dpi,yy=(t+surface.offset+y)/dpi;
                vis+=xx>=0&&xx<W&&yy>=0&&yy<H;
            }
            if(a.hidden()&&total)++fail;
            if(a.phase==EdgePeek::Observe||a.phase==EdgePeek::Yawn){
                ++peekFrames;
                if(vis<50*dpi*dpi*sc*sc||vis>total||vis==total){
                    std::fprintf(stderr,"bad peak visibility %d %d %.2f %.2f phase=%d %zu/%zu\n",int(side),corner,sc,dpi,a.phase,vis,total);++fail;
                }
            }
            ++frames;
        }
        assert(lookL&&lookR&&yawn&&closedEyes&&seenHidden);
        assert(!a.active()&&f.x>=68*sc-.1&&f.x<=W-68*sc+.1&&f.y>=100*sc-.1&&f.y<=H-34*sc+.1);
    }
    // Early exit: no repeated head scene and fixed safe landing. An actual
    // last-frame pose/position is passed through at the moment of abort.
    for(auto side:{EdgeSide::Left,EdgeSide::Right,EdgeSide::Top,EdgeSide::Bottom})
    for(double stop:{100.,700.,1250.,2100.,3300.,4550.,5700.}){
        auto f=sample(side);EdgePeek a;a.start(f,side,W,H,0);
        for(double t=0;t<stop;t+=16.)a.advance(f,t,true);
        const auto before=f;const bool visible=!a.hidden();f.hotX=300;f.hotY=240;
        a.advance(f,stop,false);
        if(visible)assert(std::hypot(f.x-before.x,f.y-before.y)<1e-8);
        for(double t=stop+16.;t<stop+1200.;t+=16.)a.advance(f,t,false);
        assert(!a.active()&&std::isfinite(f.x)&&std::isfinite(f.y));++returned;
    }
    for(auto side:{EdgeSide::Left,EdgeSide::Right,EdgeSide::Top,EdgeSide::Bottom}){
        auto f=sample(side);EdgePeek a;a.start(f,side,W,H,0);
        for(double t=0;t<2600;t+=16.)a.advance(f,t,true);
        auto old=a.last;
        a.rebase(-800,-150,1.25,0,0,1.5,900,600,350,250,2600,true);
        assert(std::fabs(a.last.x*1.5-(-800+old.x*1.25))<1e-8);
        assert(std::fabs(a.last.y*1.5-(-150+old.y*1.25))<1e-8);
        assert(a.clip.l<0 && a.clip.t<0);
        f=a.last;f.hotX=350;f.hotY=250;
        for(double t=2600;t<3900;t+=16.)a.advance(f,t,false);
        assert(!a.active());
    }
    {
        Habits h;auto f=sample(EdgeSide::Left);
        for(double now=0;now<12000;now+=16.){
            f=sample(EdgeSide::Left);h.animate(f,now,now,W,H);
            if(now>7000)assert(h.current==Habits::Peek&&h.peek.hidden());
        }
        h.peek.interruptFrame(f);h.interrupt();assert(h.edgeLatched);
        for(double now=12000;now<15000;now+=40.){
            f=sample(EdgeSide::Left);h.animate(f,now,now-12000,W,H);assert(h.current!=Habits::Peek);
        }
        h.interrupt();f.hotX=100;f.hotY=200;h.animate(f,15010,0,W,H);assert(!h.edgeLatched);
        f=sample(EdgeSide::Left);h.animate(f,16000,600,W,H,{EdgeSide::None,EdgeSide::None});assert(h.current!=Habits::Peek);
    }
    fprintf(stderr,"outer-edge topology, %d samples, %d rendered, %d peeks, %d hidden, %d final returns; errors=%d\n",checks,frames,peekFrames,hidden,returned,fail);
    return fail?1:0;
}

