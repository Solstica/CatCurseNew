#include "pounce.h"
#include <algorithm>
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace cat;
int main(){
    assert(Pounce::flightProgress(0)==0&&Pounce::flightProgress(1)==1);
    assert(Pounce::flightProgress(.5)==.5);
    assert(Pounce::flightSpeed(0)==0&&Pounce::flightSpeed(1)==0);
    assert(std::abs(Pounce::flightSpeed(.5)-2.1875)<1e-10);
    assert(Pounce::flightSpeed(.5)>30*Pounce::flightSpeed(.08));
    double prev=0,peak=0;
    for(int i=1;i<=1000;++i){
        const double t=i/1000.,s=Pounce::flightProgress(t);
        assert(s>prev);
        assert(std::abs(s+Pounce::flightProgress(1.-t)-1.)<1e-13);
        peak=std::max(peak,(s-prev)*1000);prev=s;
    }
    assert(peak>2.18&&peak<2.19);
    unsigned checked=0;
    for(double scale:{.55,.78,1.16})for(double dist:{90.,420.,1200.})for(int dir:{-1,1}) {
        Pounce p; p.last.x=600; p.last.y=230; p.last.scale=scale;
        p.down(600,230,0);p.move(600+dir*dist,280,10);assert(!p.up(600+dir*dist,280,1000));assert(p.chargedTiming);
        const double endX=p.tx-36*scale*std::sin(p.aim),endY=p.ty-36*scale*std::cos(p.aim)*CatRig::SE;
        auto f0=p.frame(p.launch,.001);assert(f0.x==600&&f0.y==230);
        const auto fa=p.frame(p.launch+p.flight*.01,.001);
        const auto fb=p.frame(p.launch+p.flight*.49,.001);
        const auto fc=p.frame(p.launch+p.flight*.51,.001);
        const auto fd=p.frame(p.launch+p.flight*.99,.001);
        const double total=std::hypot(endX-f0.x,endY-f0.y);
        assert(std::hypot(fa.x-f0.x,fa.y-f0.y)<total*.00001);
        assert(std::hypot(fc.x-fb.x,fc.y-fb.y)>total*.043);
        assert(std::hypot(fd.x-endX,fd.y-endY)<total*.00001);
        assert(f0.pose.root.y<.001&&fa.pose.root.y<.01&&fd.pose.root.y<.01);
        p.move(12,999,p.launch+p.flight*.60);
        assert(p.tx==600+dir*dist&&p.ty==280);
        const auto landing=p.frame(p.launch+p.flight,.001);
        assert(std::hypot(landing.x-endX,landing.y-endY)<1e-7&&landing.pose.root.y==0);
        p.frame(p.launch+p.flight+190,.001);assert(!p.busy());
        // Original five-click path still uses linear progress.
        p.phase=Pounce::Air;p.chargedTiming=false;
        auto quarter=p.frame(p.launch+.25*p.flight,.001);
        assert(std::abs(quarter.x-(f0.x+.25*(endX-f0.x)))<1e-7);
        ++checked;
    }
    printf("pounce speed: 1000 monotonic/symmetric samples, peak=%.6f average speed; %u flights and legacy hop verified\n",peak,checked);
}
