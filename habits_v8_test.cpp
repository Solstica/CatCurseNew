#include "habits.h"
#include <cassert>
#include <cstdio>
using namespace cat;

// Use the actual CPU rasterizer and an unclipped padded canvas.
int main(){
    auto frame=[](double x=180,double y=150,double scale=.78){
        Pounce::Frame f; f.x=x;f.y=y;f.hotX=x;f.hotY=y;f.scale=scale;return f;
    };
    const double w=360,h=300;
    {
        Habits a;
        const Habits::Action order[]={Habits::Wash,Habits::Groom,Habits::Yawn,
            Habits::Knead,Habits::TailWatch,Habits::Tilt,Habits::Loaf,Habits::BackSit};
        for(auto action:order){
            auto f=frame();a.animate(f,10000,1450,w,h);
            assert(a.current==action);
            a.animate(f,10100+Habits::duration(action),1500+Habits::duration(action),w,h);
            assert(a.current==Habits::None);
            a.motion(20000);
        }
        auto f=frame(); a.animate(f,30000,1450,w,h);
        a.animate(f,33000,4450,w,h);assert(a.current==Habits::None&&!a.done);
        a.animate(f,39499,10949,w,h);assert(a.current==Habits::None);
        a.animate(f,39500,10950,w,h);assert(a.current!=Habits::None);
        a.animate(f,44000,15450,w,h);assert(a.current==Habits::None&&a.done);
        a.animate(f,60000,31450,w,h);assert(a.current==Habits::None);
    }
    Habits a;
    auto sample=[&](Habits::Action type,double t,double dx=20,double dy=0){
        auto f=frame();f.hotX=f.x+dx;f.hotY=f.y+dy;
        a.start(type,0,true);
        a.animate(f,t*Habits::duration(type),0,w,h);
        return f.pose;
    };
    auto k1=sample(Habits::Knead,.25),k2=sample(Habits::Knead,.35);
    assert(k1.legFL.y>8&&k1.legFR.y<1&&k2.legFR.y>8&&k2.legFL.y<1);
    auto tail1=sample(Habits::TailWatch,.25),tail2=sample(Habits::TailWatch,.5);
    assert(tail2.legFL.y>12&&tail1.legFL.y<1&&tail1.head.yaw>1.5);
    auto tilt1=sample(Habits::Tilt,.3,20,0),tilt2=sample(Habits::Tilt,.5,-20,0);
    assert(std::fabs(tilt1.root.yaw-PI*.5)<.01&&std::fabs(tilt2.root.yaw+PI*.5)<.01);
    assert(tilt1.head.roll*tilt2.head.roll<0);
    a.motion(2000);assert(a.current==Habits::Tilt);
    auto loaf=sample(Habits::Loaf,.5);
    assert(loaf.eyes.open<.3&&loaf.legFL.curl==1&&loaf.legFR.curl==1&&loaf.pelvis.y<15);
    auto back1=sample(Habits::BackSit,.25),back2=sample(Habits::BackSit,.48),back3=sample(Habits::BackSit,.8);
    assert(std::fabs(std::fabs(back1.root.yaw)-PI)<.01&&std::fabs(back1.tail.side-back2.tail.side)>.5);
    assert(std::fabs(back3.tail.side-back2.tail.side)<1e-8&&std::fabs(back3.tail.curlSide-back2.tail.curlSide)<1e-8);
    constexpr int pad=120,W=600,H=540;
    Canvas2D c;c.resize(W,H);CatRig rig;CatRig::DrawOpts o;o.coat=CatCoat::Calico;
    const double px[8]={0,w-1,w/2,w/2,0,0,w-1,w-1};
    const double py[8]={h/2,h/2,0,h-1,0,h-1,0,h-1};
    for(double scale:{.55,.78,1.16})for(int edge=0;edge<8;++edge){
        a={};
        auto f=frame(px[edge],py[edge],scale);
        a.animate(f,1000,600,w,h);
        assert(a.current==Habits::Peek);
        for(int step=0;step<15;++step){
            f=frame(px[edge],py[edge],scale);
            a.animate(f,1300+step*173,900+step*173,w,h);
            assert(a.current==Habits::Peek);
            c.resetState();c.clear();
            o.x=pad+f.x;o.y=pad+f.y;o.scale=f.scale;
            rig.draw(c,f.pose,o);
            int l=W,r=0,t=H,b=0;
            for(int y=0;y<H;++y)for(int x=0;x<W;++x){
                if((c.pixels()[y*W+x]>>24)<=20)continue;
                l=std::min(l,x-pad);r=std::max(r,x-pad);
                t=std::min(t,y-pad);b=std::max(b,y-pad);
            }
            if(l<0||r>=w||t<0||b>=h)fprintf(stderr,"Clipped %.2f edge %d step %d bounds %d %d %d %d\n",scale,edge,step,l,t,r,b);
            assert(l>=0&&r<w&&t>=0&&b<h);
            if(edge==0) assert(l<28);
            if(edge==1) assert(r>w-28);
            if(edge==2) assert(t<24);
            if(edge==3) assert(b>h-24);
        }
        assert(a.settledPeek(4200));
        a.motion(4300);assert(a.current==Habits::Peek);
        f=frame();a.animate(f,4300,0,w,h);
        assert(a.current==Habits::Peek&&!a.settledPeek(4300));
        f=frame();a.animate(f,4600,300,w,h);
        assert(a.current==Habits::None&&std::fabs(f.x-180)<.01);
    }
    fprintf(stderr,"Habits V8: all pose, scheduling, edge hysteresis and 360 raster silhouette checks passed\n");
}
