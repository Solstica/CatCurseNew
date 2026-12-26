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
    // Edge animation semantics changed in V10.1; the dedicated
    // edge_peek_test checks the complete new appearance and real raster.
    for(double scale:{.55,.78,1.16})for(auto side:{EdgeSide::Left,EdgeSide::Right,EdgeSide::Top,EdgeSide::Bottom}){
        a={};auto f=frame(180,150,scale);
        if(side==EdgeSide::Left)f.hotX=0;
        if(side==EdgeSide::Right)f.hotX=w-1;
        if(side==EdgeSide::Top)f.hotY=0;
        if(side==EdgeSide::Bottom)f.hotY=h-1;
        for(double t=0;t<7000;t+=16.)a.animate(f,t,t,w,h);
        assert(a.current==Habits::Peek&&a.settledPeek(7000)&&a.peek.hidden());
        f.hotX=w/2;f.hotY=h/2;
        for(double t=7000;t<8000;t+=16.)a.animate(f,t,0,w,h);
        assert(a.current==Habits::None);
    }
    // Anchored tilt and manual actions must end in a standing pose at the
    // actual displayed anchor, not the invisible controller's sleep pose.
    a={};a.start(Habits::Tilt,0,true);auto f=frame(150,170,.78);
    a.animate(f,300,0,w,h);const double x=f.x,y=f.y;f=frame(260,190,.78);f.pose.root.y=20;
    a.animate(f,3000,0,w,h);
    assert(a.current==Habits::None&&std::fabs(f.x-x)<.001&&std::fabs(f.y-y)<.001&&f.pose.root.y==0);
    fprintf(stderr,"Habits V8: ordinary poses, scheduling, hidden edge/return and anchored return checks passed\n");
}
