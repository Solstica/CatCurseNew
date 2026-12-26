#include "window_poses.h"
#include "surface.h"
#include <cassert>
#include <cstdio>
#include <cstdlib>
#include <memory>
using namespace cat;

struct Target{
    int side=0;Canvas2D c;
    void ensureSize(int w,int h){if(side!=w){side=w;c.resize(w,h);}}
    auto bits(){return c.pixels();} auto& canvas(){return c;}
};

int main(int argc, char** argv) {
    for(auto kind:{ReactionKind::Hiss,ReactionKind::Confused,ReactionKind::Curious}){
        WindowReaction a; Pounce::Frame f;
        f.x=160;f.y=170;f.hotX=200;f.hotY=120;f.scale=.78;
        f.pose.root.yaw=.32;
        a.start(kind,f,0,290,165,400,300);
        auto r=f; assert(a.animate(r,0));
        assert(r.x==f.x&&r.y==f.y&&r.pose.root.yaw==f.pose.root.yaw);
        if(kind==ReactionKind::Hiss){
            assert(a.animate(r,260));assert(a.puff>.99&&a.hiss==0);
            assert(r.pose.pelvis.y>=39&&r.pose.chest.z<10&&r.pose.earR.pitch>.96&&r.pose.earR.splay<-.65&&r.pose.mouth.open<.1);
            assert(a.animate(r,500));assert(a.hiss>.9&&r.pose.mouth.open>.74&&a.puff>.9);
            assert(std::abs(r.pose.eyes.open-.38)<.001 && std::abs(r.pose.earR.pitch-1.3)<.001);
            assert(std::abs(r.pose.earR.splay+.92)<.001);
            assert(std::abs(r.pose.root.yaw+r.pose.head.yaw-(1.24-.64*std::sin(1.24)))<.001);
            assert(std::abs(r.pose.mouth.open-(.88+.10*std::sin((500.*1550/1650)*.055)))<.001);
        }else if(kind==ReactionKind::Confused){
            assert(a.animate(r,560));double roll=r.pose.head.roll;
            assert(a.animate(r,1170));assert(roll>.45&&r.pose.head.roll<-.35);
        }else{
            assert(a.animate(r,600));assert(r.x>f.x+18&&r.x<a.ex);
            assert(a.animate(r,1530));assert(r.pose.head.z>32&&std::abs(r.x-a.ex)<.1);
        }
        r.hotX=18;r.hotY=31;
        assert(!a.animate(r,WindowReaction::duration(kind)));assert(!a.active());
        assert(r.hotX==18&&r.hotY==31&&r.pose.mouth.open<.001&&std::abs(r.x-a.ex)<.1);
        assert(!a.animate(r,9000));
        CatRig::DrawOpts opts;a.style(opts,9000);assert(opts.furRaised==0&&opts.hiss==0);
    }
    auto rf=std::make_unique<CatRig>(),rt=std::make_unique<CatRig>();
    unsigned frames=0;
    for(int size:{55,78,116})for(double dpi:{1.,1.5}){
        const int dim=size==55?200:size==78?240:300;
        const int ay=size==55?127:size==78?152:190;
        int logical=std::lround(dim*dpi);
        SpriteSurface surface;surface.configure(logical);
        Target target;Canvas2D full;full.resize(logical,logical);
        for(auto kind:{ReactionKind::Hiss,ReactionKind::Confused,ReactionKind::Curious})for(int side:{-1,1}){
            WindowReaction a;Pounce::Frame start;
            start.x=235;start.y=190;start.scale=size/100.;
            a.start(kind,start,0,235+side*120,160,470,360);
            for(int j=0;j<=52;j+=4){
                const double t=WindowReaction::duration(kind)*j/52.;
                auto f=start;a.animate(f,t);
                int l=std::lround((std::round(f.x)-dim/2)*dpi),top=std::lround((std::round(f.y)-ay)*dpi);
                CatRig::DrawOpts o;o.x=f.x;o.y=f.y;o.scale=f.scale;o.coat=CatCoat::Calico;
                a.style(o,t);
                auto paint=[&](Canvas2D& c,CatRig& rig){
                    c.save();c.scale(dpi,dpi);c.translate(-l/dpi,-top/dpi);
                    rig.draw(c,f.pose,o);c.restore();
                };
                full.resetState();full.clear();paint(full,*rf);
                assert(surface.render(target,t,[&](Canvas2D& c){paint(c,*rt);}));
                for(int y=0;y<logical;++y)for(int x=0;x<logical;++x){
                    const int xx=x-surface.offset,yy=y-surface.offset;
                    uint32_t v=(unsigned(xx)<unsigned(target.side)&&unsigned(yy)<unsigned(target.side))?target.bits()[yy*target.side+xx]:0;
                    assert(v==full.pixels()[y*logical+x]);
                    // Check no visible opaque pixels hit the full sprite boundary.
                    if(x==0||y==0||x==logical-1||y==logical-1)assert((v>>24)<32);
                }
                ++frames;
            }
        }
    }
    fprintf(stderr,"Window reactions: phase, pose, approach, completion and %u full-vs-cropped frame checks passed\n",frames);
    if(argc>1){
        // Actual CPU rasterizer samples: each frame has three columns.
        constexpr int w=245,h=200, count=64;
        Canvas2D canvas;canvas.resize(w*3,h);
        WindowReaction a[3];Pounce::Frame f;f.x=102;f.y=146;f.scale=1.05;f.pose.root.yaw=.0;
        a[0].start(ReactionKind::Hiss,f,0,160,120,w,h);
        a[1].start(ReactionKind::Confused,f,0,160,120,w,h);
        a[2].start(ReactionKind::Curious,f,0,222,146,w,h);
        for(int i=0;i<count;++i){
            const double t=i*40.;canvas.resetState();canvas.clear();
            for(int j=0;j<3;j++){
                auto b=f;
                // Hold exact ending frame after the action has completed.
                auto q=a[j];q.animate(b,t);
                CatRig::DrawOpts o;o.x=b.x+j*w;o.y=b.y;o.scale=b.scale;o.coat=CatCoat::Calico;
                q.style(o,t);rf->draw(canvas,b.pose,o);
            }
            fwrite(canvas.pixels(),sizeof(uint32_t),w*3*h,stdout);
        }
    }
}
