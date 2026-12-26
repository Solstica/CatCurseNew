#include "pounce.h"
#include <cassert>
#include <cstdio>
int main(){
    using namespace cat;
    Pounce h;
    h.last.x=180;h.last.y=226;h.last.scale=1.9;h.last.pose.root.yaw=1.1;
    h.down(215,226,0);bool shortTap=h.up(216,227,45);assert(shortTap);
    h.down(215,226,100);
    CatRig rig;Canvas2D c;c.resize(800,360);
    CatRig::DrawOpts o;o.coat=CatCoat::Calico;
    for(int i=0;i<96;i++){
        double now=100+i*1000./30;
        double v=Pounce::ease((i-4)/26.);
        if(i<=60)h.move(215+453*v,226+12*v,now);
        if(i==60){bool tap=h.up(668,238,now);assert(!tap);}
        if(i>60)h.move(400,95,now);
        if(h.busy())h.last=h.frame(now,1./30);
        auto f=h.last;
        if(i<60)assert(f.x==180 && f.y==226);
        if(i==50)assert(f.pose.pelvis.y>30&&f.pose.head.y<25);
        c.resetState();c.clear();
        for(int j=0;j<800*360;j++)c.pixels()[j]=0xff304253;
        o.x=f.x;o.y=f.y;o.scale=f.scale;
        h.wind(c,f,now);rig.draw(c,f.pose,o);
        c.setFillStyle(RGBA::fromHex(0xB6EA92));c.beginPath();
        for(int k=0;k<32;k++){
            double x=215+453*v+6*std::cos(k*TAU/32.),y=226+12*v+6*std::sin(k*TAU/32.);
            if(k)c.lineTo(x,y);else c.moveTo(x,y);
        }
        c.closePath();c.fill();
        fwrite(c.pixels(),4,800*360,stdout);
    }
    assert(!h.busy()&&h.tx==668&&h.ty==238);
    assert(std::abs(h.last.x+36*h.last.scale*std::sin(h.aim)-668)<.01);
}
