#include "perch.h"
#include "frame_pacing.h"
#include <cassert>
#include <cmath>
#include <cstdio>
using namespace cat;
static bool close(double a,double b,double eps=1e-6){return std::abs(a-b)<eps;}
static void samePose(const CatPose&a,const CatPose&b){
    double v[CatPose::TOTAL_FIELDS],w[CatPose::TOTAL_FIELDS];
    a.packAll(v);b.packAll(w);
    for (int i=0;i<CatPose::TOTAL_FIELDS;i++) assert(close(CatPose::isAngleField(i)?CatPose::wrap(v[i]-w[i]):v[i]-w[i],0.));
}
int main(){
    const auto us=[](double start,double issue,int hz){return frameDelay100ns(start,issue,hz)/10000.;};
    for(int hz:{30,60,144}){
        double t=10000;
        for(int frame=0;frame<1000;frame++){
            double render=2.+.3*(frame%9);
            double step=render+us(t,t+render,hz);
            assert(close(step,1000./hz,.000101));t+=step;
        }
        assert(close(t-10000,1e6/hz,.101));
    }
    assert(close(us(0,2400,60),1)); // one frame after a stall, not a queued backlog.
    assert(close(us(50,90,12),1000./12-40,.000101));
    assert(us(50,65,60)<us(50,60,60)); // input rearming does not postpone the target.
    assert(us(100,99,60)<16.667); // clock anomaly
    Perch v;Pounce::Frame f;f.x=80;f.y=200;f.scale=.78;f.pose.root.yaw=1.9;
    v.visit(0,80,200,1270,430);
    int intermediate=0;
    for(int tick=0;tick<50;++tick){
        f.x=80;f.y=200;
        const double now=tick*1000./60.;
        v.animate(f,now,1./60);
        if (now>0&&now<v.duration){++intermediate;assert(v.wantsActiveFrames(now));}
    }
    assert(intermediate>=26 && !v.wantsActiveFrames(900) && v.still(4000));
    assert(close(f.x,1270)&&close(f.y,430));
    v.visit(4300,0,0,1300,460);assert(v.wantsActiveFrames(4301)&&!v.still(4301));
    v.leave(4310);
    f.x=800;f.y=300;f.hotX=800;f.hotY=300;v.animate(f,4310,.016);
    assert(close(f.x,1270)&&close(f.y,430)&&v.wantsActiveFrames(4310));
    // Reverse a return before landing. First new sample must preserve every visible pose channel.
    f.x=800;f.y=300;f.hotX=800;f.hotY=300;v.animate(f,4410,.016);
    auto before=f;
    v.visit(4410,0.,0.,1020.,360.);
    Pounce::Frame changedSource;changedSource.x=138;changedSource.y=28;changedSource.pose.eyes.open=.01;
    v.animate(changedSource,4410,.016);
    assert(close(before.x,changedSource.x)&&close(before.y,changedSource.y));
    samePose(before.pose,changedSource.pose);
    const double oldScreenX=-1920+v.x*1.5, oldScreenY=-180+v.y*1.5;
    v.rebase(-1920,-180,1.5,100,80,2.);
    assert(close(oldScreenX,100+v.x*2.)&&close(oldScreenY,80+v.y*2.));
    v.leave(4450);
    for(int t=4450;t<17000;t+=10){
        f.x=310+std::sin(t*.005)*22;f.y=250;f.hotX=f.x;f.hotY=f.y;
        const auto current=f;
        v.animate(f,t,.010);
        if(!v.active){
            assert(std::hypot(f.x-current.hotX,f.y-current.hotY)<=64.);break;
        }
        assert(v.wantsActiveFrames(t));
    }
    assert(!v.active);
    printf("PASS: 3 simulated refresh caps x 1000 frames; overload, input rearm, adaptive airborne cadence (%d in-flight samples at 60 Hz), quiet/freeze, reversal/apex, negative-origin DPI rebase, live moving return.\n",intermediate);
}
