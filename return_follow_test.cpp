#include "return_follow.h"
#include <cassert>
#include <cstdio>
#include <string>
using namespace cat;
static void samePose(const CatPose& a,const CatPose& b){
    double p[CatPose::TOTAL_FIELDS],q[CatPose::TOTAL_FIELDS];a.packAll(p);b.packAll(q);
    for(int j=0;j<CatPose::TOTAL_FIELDS;j++)assert(std::fabs(CatPose::isAngleField(j)?CatPose::wrap(p[j]-q[j]):p[j]-q[j])<1.e-6);
}
int main(){
    int samples=0;
    for(int hz:{30,60,144})for(double sc:{.55,.78,1.16})for(double d:{24.,220.,1200.}){
        ReturnFollow s; Pounce::Frame f;
        f.x=220;f.y=230;f.scale=sc;f.pose.root.yaw=-1.1;f.pose.head.roll=.42;
        auto initial=f;s.start(f,0);f.hotX=220+d;f.hotY=400;s.animate(f,0,1./hz,1920,1080);
        assert(f.x==initial.x&&f.y==initial.y);samePose(f.pose,initial.pose);
        double t=0;bool moving=false;
        while(s.active&&t<18000){
            auto p=f;t+=1000./hz;
            if(t<850){f.hotX=220+d+30*std::sin(t*.01);}
            else{f.hotX=220+d;f.hotY=400;}
            s.animate(f,t,1./hz,1920,1080);
            assert(std::hypot(f.x-p.x,f.y-p.y)<=ReturnFollow::maxRunSpeed*sc/hz+1.e-6);
            moving|=std::fabs(f.pose.legFL.z-initial.pose.legFL.z)>.5;
            assert(!f.pose.fx.zzz);++samples;
        }
        assert(!s.active&&moving&&f.away<1.e-5);
        CatController live(f.hotX,f.hotY,sc,false);live.setBounds(1920,1080);
        live.land(f.x,f.y,f.pose.root.yaw);live.pointerMove(f.hotX,f.hotY,t);
        auto got=live.update(1./hz,t+1000./hz);
        assert(std::hypot(f.x-got.x,f.y-got.y)<=2.5*sc);
    }
    // All edges and corners: a cat may stand on the normal outside-pointer
    // side of the paw gap, but never jumps to get there.
    for(double px:{0.,960.,1920.})for(double py:{0.,540.,1080.})for(double side:{-1.,1.}){
        if(px==960&&py==540)continue;
        ReturnFollow edge;Pounce::Frame q;q.x=side<0?-500:960;q.y=side<0?-200:540;q.scale=1.16;q.pose.root.yaw=.9;
        q.hotX=px;q.hotY=py;edge.start(q,0);
        double et=0;bool ran=false,walked=false;
        while(edge.active&&et<15000){
            auto old=q;et+=1000./60.;edge.animate(q,et,1./60,1920,1080);
            assert(std::hypot(q.x-old.x,q.y-old.y)<=ReturnFollow::maxRunSpeed*q.scale/60.+1.e-5);
            ran|=std::string(q.state)=="run";walked|=std::string(q.state)=="walk";
        }
        assert(!edge.active&&ran&&walked&&q.away<1.e-5);assert(q.x>=-1.e-6&&q.x<=1920+1.e-6&&q.y>=-1.e-6&&q.y<=1080+1.e-6);
    }
    ReturnFollow s;Pounce::Frame f;f.x=-80;f.y=220;f.hotX=1800;f.hotY=800;f.scale=.78;
    s.start(f,0);
    double t=0;
    for(int i=0;i<1200;i++){t+=16.;f.hotX=i%2?0:1920;f.hotY=i%2?0:1080;s.animate(f,t,.016,1920,1080);assert(s.active);}
    const double px=-1920+s.x*1.5,py=-90+s.y*1.5;
    s.rebase(-1920,-90,1.5,100,70,2.);
    assert(std::fabs(100+s.x*2.-px)<1.e-9&&std::fabs(70+s.y*2.-py)<1.e-9);
    f.x=s.x;f.y=s.y;auto last=f;s.cancel();s.start(last,t);f.hotX=900;f.hotY=100;s.animate(f,t,.016,1920,1080);
    assert(f.x==last.x&&f.y==last.y);samePose(f.pose,last.pose);
    // A mouse moving continuously at a reasonable slow speed must release
    // the special chase as soon as close, without requiring a pause.
    unsigned movingTransfers=0;
    for(int hz:{30,60,144})for(double sc:{.55,.78,1.16})for(double speed:{.045,.09}){
        ReturnFollow r;Pounce::Frame f;
        f.x=220.;f.y=380.;f.hotX=330.;f.hotY=380.;f.scale=sc;f.pose.root.yaw=PI*.5;
        r.start(f,0.);double t=0,dt=1./hz;f.hotY=380.;
        while(r.active&&t<6000.){
            const auto old=f;t+=dt*1000.;f.hotX=std::round(330.+speed*t);
            r.animate(f,t,dt,1920,1080);
            assert(std::hypot((f.x-old.x)/sc,(f.y-old.y)/(sc*CatRig::SE))
                    <=ReturnFollow::maxRunSpeed*dt+1.e-6);
        }
        assert(!r.active&&t<6000.);++movingTransfers;
        assert(std::hypot((f.hotX-f.x)/sc,(f.hotY-f.y)/(sc*CatRig::SE))
                <=ReturnFollow::reach+CatController::RECOVERY_RELEASE_GAP+.001);
        CatController live(f.hotX,f.hotY,sc,false);live.setBounds(1920,1080);
        live.adoptDisplayed(f,t);assert(live.recovering());
        t+=dt*1000.;live.pointerMove(std::round(330.+speed*t),380.,t);
        auto got=live.update(dt,t);
        assert(std::hypot((f.x-got.x)/sc,(f.y-got.y)/(sc*CatRig::SE))<=CatController::MAX_GROUND_SPEED*dt+1e-6);
        assert(!live.recovering());
    }
    assert(movingTransfers==18);
    printf("ReturnFollow %d bounded motion frames; 30/60/144 Hz, 3 sizes, 3 distances, unlimited pursuit, rebase, reentry and controller handoff; 18 continuously moving integer-pixel pointer transfers.\n",samples);
}
