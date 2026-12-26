#include "cat_controller.h"
#include "return_follow.h"
#include "window_poses.h"
#include <cassert>
#include <cmath>
#include <cstdio>
#include <cstring>
using namespace cat;
static bool rest(const Pounce::Frame& f){return !std::strcmp(f.state,"sleep")||!std::strcmp(f.state,"lieDown")||!std::strcmp(f.state,"sit");}
static double gap(const Pounce::Frame& f){return std::hypot((f.hotX-f.x)/f.scale,(f.hotY-f.y)/(f.scale*CatRig::SE));}
static unsigned checked=0;
static void bounded(const Pounce::Frame& a,const Pounce::Frame& b,double seconds){
    const double d=std::hypot((b.x-a.x)/b.scale,(b.y-a.y)/(b.scale*CatRig::SE));
    assert(std::isfinite(d)&&d<=CatController::MAX_GROUND_SPEED*seconds+1e-4);++checked;
}
static void checkFresh(double sc,int fps,double distance){
    constexpr double w=2400,h=1200;const double d=1./fps;
    CatController c(distance+100,300,sc,false);c.setBounds(w,h);c.land(100,300,PI*.5);c.pointerMove(distance+100,300,0);
    Pounce::Frame old;old.x=100;old.y=300;old.scale=sc;old.pose.root.yaw=PI*.5;
    bool ran=false,reached=false;
    for(int i=1;i<=fps*12;i++){
        double t=i*d*1000;bool guarded=c.recovering();auto f=c.update(d,t);
        if(guarded||c.recovering())bounded(old,f,d);old=f;
        ran|=!std::strcmp(f.state,"run")||!std::strcmp(f.state,"walk");
        if(gap(f)>CatClips::REACH_Z+1.8+15)assert(!rest(f));
        if(gap(f)<CatClips::REACH_Z+1.8+3){reached=true;break;}
    }
    assert(ran&&reached&&!c.recovering());
}
int main(){
    for(double sc:{.55,.78,1.16})for(int fps:{30,60,144})for(double distance:{100.,600.,1400.})checkFresh(sc,fps,distance);
    // Individually exercise the original controller's special clips/paw and
    // yarn grip. They must not be replaced by the external chase overlay.
    for(auto id:{ClipId::PawLeft,ClipId::PawRight,ClipId::PawBoth,ClipId::Roll,ClipId::SpinFall,ClipId::Purr360,ClipId::Meow,ClipId::Stretch}){
        CatController c(300,450,.78,false);c.setBounds(1920,1080);
        Pounce::Frame prev=c.update(1./60,16);c.trigger(id);
        bool moving=false;
        for(int i=2;i<900;i++){
            double t=i*1000./60.;
            if(i==12)c.pointerMove(1550,650,t);
            if(i>=40&&i<=180)c.pointerMove(1300+180*std::sin(i*.027),650+120*std::cos(i*.027),t);
            if(i==181)c.pointerMove(1760,620,t);
            bool guarded=c.recovering();auto f=c.update(1./60.,t);
            if(guarded||c.recovering())bounded(prev,f,1./60.);
            moving|=!std::strcmp(f.state,"walk")||!std::strcmp(f.state,"run");
            prev=f;
        }
        assert(moving&&gap(prev)<CatClips::REACH_Z+1.8+10&&!c.recovering());
    }
    {
        CatController c(300,300,.78,false);c.setBounds(1920,1080);
        auto f=c.update(.016,16);assert(c.grab(30,15));
        bool gripping=false,walking=false;
        for(int i=2;i<650;i++){
            double t=i*16.;
            if(i<45)c.pointerMove(300+i*.5,300,t);
            if(i==45){c.drop();c.pointerMove(1500,600,t);}
            bool guarded=c.recovering();auto k=c.update(.016,t);
            if(guarded||c.recovering())bounded(f,k,.016);f=k;gripping|=k.grip.valid;
            if(i>45)walking|=!std::strcmp(k.state,"walk")||!std::strcmp(k.state,"run");
        }
        assert(gripping&&walking&&gap(f)<CatClips::REACH_Z+1.8+10&&!c.recovering());
    }
    // Rebase an in-flight ongoing controller and change scale while far:
    // the next physical ground frame must start from the same location.
    {
        CatController c(700,500,.78,false);c.setBounds(1800,1000);
        c.land(200,250,.8);auto f=c.update(.016,16);
        c.rebase(-1920,-80,1.25,0,0,1.5);c.setBounds(1900,920);c.pointerMove(130,330,32);
        auto k=c.update(.016,32);
        assert(std::hypot(k.x*1.5-(-1920+f.x*1.25),k.y*1.5-(-80+f.y*1.25))<=CatController::MAX_GROUND_SPEED*.016*k.scale*1.5+.001);
        c.setScale(1.16);auto b=c.update(.016,48);
        assert(std::hypot(b.x-k.x,b.y-k.y)<=CatController::MAX_GROUND_SPEED*.016*b.scale+.001);
    }
    // No special window animation may hand off to the last hidden frame;
    // this test uses the same visual state machine and chase as App.
    for(auto kind:{ReactionKind::Hiss,ReactionKind::Confused,ReactionKind::Curious}){
        Pounce::Frame f;f.x=130;f.y=320;f.hotX=150;f.hotY=330;f.scale=.78;
        WindowReaction q;q.start(kind,f,0,1550,600,1920,1080);
        double t=0;for(;q.active();t+=1000./60.){f.hotX=1700;f.hotY=600;q.animate(f,t);}
        ReturnFollow r;r.start(f,t);
        auto prev=f;bool reentered=false;
        for(int i=0;i<720&&r.active;++i){
            t+=1000./60.;
            f.hotX=i<90?1600+100*std::sin(i*.08):1700;f.hotY=i<90?550+60*std::sin(i*.04):650;
            r.animate(f,t,1./60.,1920,1080);bounded(prev,f,1./60.);prev=f;
            if(i==100&&!reentered){r.cancel();q.start(ReactionKind::Confused,f,t,900,360,1920,1080);auto first=f;q.animate(f,t);assert(f.x==first.x&&f.y==first.y);
                for(;q.active();t+=1000./60.)q.animate(f,t);
                r.start(f,t);prev=f;reentered=true;}
        }
        assert(!r.active&&reentered);
        CatController c(f.hotX,f.hotY,f.scale,false);c.setBounds(1920,1080);c.adoptDisplayed(f,t);c.pointerMove(f.hotX,f.hotY,t);
        auto next=c.update(1./60.,t+1000./60.);bounded(f,next,1./60.);assert(!rest(next));
    }
    // Actual handBack from App, including a mouse that jumps far BEFORE
    // the first controller frame. It must not accidentally use V10 pull.
    for(int hz:{30,60,144})for(double sc:{.55,.78,1.16}){
        double dt=1./hz,t=1000.;
        Pounce::Frame shown;shown.x=180.;shown.y=260.;shown.hotX=220.;shown.hotY=260.;shown.scale=sc;
        shown.pose.root.yaw=PI*.5;
        CatController c(shown.hotX,shown.hotY,sc,false);c.setBounds(2600,1080);
        c.adoptDisplayed(shown,t);assert(c.recovering());
        c.pointerMove(1700,460,t+dt*1000.);t+=dt*1000.;
        auto first=c.update(dt,t);bounded(shown,first,dt);assert(c.recovering());
        auto prev=first;
        for(int i=0;i<hz*14&&c.recovering();i++){
            t+=dt*1000.;
            // While walking, another small continuous target; then stop.
            if(i<hz)c.pointerMove(1700.+80.*i/hz,460.,t);
            auto f=c.update(dt,t);bounded(prev,f,dt);assert(!rest(f));prev=f;
        }
        assert(!c.recovering()&&gap(prev)<=CatClips::REACH_Z+1.8+CatController::RECOVERY_RELEASE_GAP+.001);
        // After arrival, a normal fast cursor move is not subject to
        // the special catch-up cap; it should regain the original response.
        const double nx=std::max(0.,prev.hotX-400.);
        t+=dt*1000.;c.pointerMove(nx,prev.hotY,t);
        bool regained=false;
        for(int i=0;i<hz/2;i++){
            const auto normal=c.update(dt,t);
            assert(!c.recovering());
            const double advance=std::hypot((normal.x-prev.x)/sc,(normal.y-prev.y)/(sc*CatRig::SE));
            regained|=advance>CatController::MAX_GROUND_SPEED*dt;
            prev=normal;t+=dt*1000.;
        }
        assert(regained);
    }
    printf("Controller/animation handoff continuity: %u bounded frames; 27 distance/scale/FPS cases, 8 direct clips/yarn, repeated actions, DPI/size transfer, 9 protected first frames and restored fast movement\n",checked);
}
