#include "perch.h"
#include "return_follow.h"
#include <cassert>
#include <cstdio>
#include <cmath>
using namespace cat;
static void close(double a,double b){assert(std::abs(a-b)<1e-6);}
static void samePose(const CatPose&a,const CatPose&b){
    double u[CatPose::TOTAL_FIELDS],v[CatPose::TOTAL_FIELDS];a.packAll(u);b.packAll(v);
    for(int i=0;i<CatPose::TOTAL_FIELDS;i++)close(CatPose::isAngleField(i)?CatPose::wrap(u[i]-v[i]):(u[i]-v[i]),0.);
}
static Pounce::Frame sleeping(double hotX,double hotY){
    Pounce::Frame f; f.x=12;f.y=12;f.scale=1.;
    f.hotX=hotX;f.hotY=hotY;
    f.pose=CatClips::instance().eval(ClipId::Sleep,.4);return f;
}
int main(){
  int walkSamples=0;
  for(int hz:{30,60,144}){
    Perch p;auto f=sleeping(500,450);
    p.visit(0,100,150,300,220);p.animate(f,400,1./hz,800,600);
    auto seated=f;p.leave(420);f=sleeping(500,450);p.animate(f,420,1./hz,800,600);
    close(f.x,seated.x);close(f.y,seated.y);samePose(f.pose,seated.pose);
    double t=420.;
    double highest=0,foot=0,footMax=0;bool redirected=false;int samples=0;
    double lastX=f.x,lastY=f.y;
    do{
      t+=1000./hz;auto before=f;
      f=sleeping(p.walking&&t>1150?115:500,p.walking&&t>1150?470:450);
      p.animate(f,t,1./hz,800,600);
      assert(std::isfinite(f.x)&&std::isfinite(f.y));
      if(p.walking||!p.active){
        ++samples; highest=std::max(highest,f.pose.root.y);
        if(samples>1)assert(std::hypot(f.x-lastX,f.y-lastY)<=250./hz+1e-6);
        footMax=std::max(footMax,std::abs(f.pose.legFL.z-foot));
        if(t>1150&&f.x<before.x)redirected=true;
        foot=f.pose.legFL.z;
      }else{
        assert(p.active&&p.wantsActiveFrames(t));assert(!p.still(t));
        assert(std::abs(f.x-300)<=26);assert(f.y>210&&f.y<270);
      }
      lastX=f.x;lastY=f.y;
      assert(t<6500.);
    }while(p.active);
    assert(samples>hz && redirected && footMax>1.);
    assert(std::hypot(f.x-f.hotX,f.y-f.hotY)<=61);
    assert(f.pose.root.y==0.&&f.pose.fx.zzz==0.);
    walkSamples+=samples;
  }
  // Input restarts both during the drop and after feet are on the ground.
  for(double restart:{720.,1400.}){
    Perch p;auto f=sleeping(600,400);
    p.visit(0,300,220,300,220);p.animate(f,350,.016,800,600);p.leave(400);
    for(double t=400;t<restart;t+=10){f=sleeping(600,400);p.animate(f,t,.01,800,600);}
    auto before=f;
    p.visit(restart,0,0,400,250);f=sleeping(0,0);p.animate(f,restart,.01,800,600);
    close(f.x,before.x);close(f.y,before.y);samePose(f.pose,before.pose);
    assert(p.active&&!p.returning);
  }
  // Cross-screen negative origin / DPI conversion during jump or walk:
  // physical last displayed position and fixed landing remain continuous.
  for(double moment:{620.,1200.}){
    Perch p;auto f=sleeping(500,400);
    p.visit(0,300,220,300,220);p.animate(f,350,.016,800,600);p.leave(400);
    for(double t=400;t<=moment;t+=10){f=sleeping(500,400);p.animate(f,t,.01,800,600);}
    auto physicalX=-800+p.x*1.25,physicalY=-100+p.y*1.25;
    auto targetX=-800+p.landX*1.25,targetY=-100+p.landY*1.25;
    p.rebase(-800,-100,1.25,0,0,1.5);
    close(physicalX,p.x*1.5);close(physicalY,p.y*1.5);
    close(targetX,p.landX*1.5);close(targetY,p.landY*1.5);
    double t=moment;int steps=0;
    while(p.active&&steps++<1100){t+=10;f=sleeping(330,350);p.animate(f,t,.01,800,600);}
    assert(!p.active && std::hypot(f.x-330,f.y-350)<=61.);
  }
  // Input can take over a generic special return in App from the actual
  // displayed position. Candidate exit then follows a moving mouse only
  // until near, before protected adoption into normal following.
  for(int hz:{30,60,144})for(double sc:{.55,.78,1.16})for(double speed:{.045,.09}){
    const double dt=1./hz;
    Pounce::Frame f;f.x=220.;f.y=350.;f.scale=sc;
    f.hotX=600.;f.hotY=350.;f.pose.root.yaw=.5;
    ReturnFollow r;r.start(f,0.);
    for(int i=1;i<=hz/3;i++)r.animate(f,i*dt*1000.,dt,2000,1080);
    const auto shown=f;r.cancel();
    Perch p;double t=400.;
    p.visit(t,shown.x,shown.y,410,290);p.animate(f,t,dt,2000,1080);
    close(f.x,shown.x);close(f.y,shown.y);samePose(f.pose,shown.pose);
    t+=720.;p.animate(f,t,dt,2000,1080);assert(p.arrived);p.leave(t);
    const double exitStart=t;
    while(p.active&&t-exitStart<7000.){
        const auto old=f;t+=dt*1000.;
        f.hotX=std::round(500.+speed*(t-exitStart));f.hotY=350.;
        p.animate(f,t,dt,2000,1080);
        if(p.walking&&old.pose.root.y==0.)assert(std::hypot(f.x-old.x,f.y-old.y)<=310.*dt+.001);
    }
    assert(!p.active&&t-exitStart<7000.);
    CatController live(f.hotX,f.hotY,sc,false);live.setBounds(2000,1080);
    live.adoptDisplayed(f,t);assert(live.recovering());
    t+=dt*1000.;live.pointerMove(std::round(500.+speed*(t-exitStart)),350.,t);
    auto next=live.update(dt,t);
    assert(std::hypot((next.x-f.x)/sc,(next.y-f.y)/(sc*CatRig::SE))<=CatController::MAX_GROUND_SPEED*dt+1.e-6);
    while(live.recovering()&&t-exitStart<9000.){
      f=next;t+=dt*1000.;live.pointerMove(std::round(500.+speed*(t-exitStart)),350.,t);
      next=live.update(dt,t);
      assert(std::hypot((next.x-f.x)/sc,(next.y-f.y)/(sc*CatRig::SE))<=CatController::MAX_GROUND_SPEED*dt+1.e-6);
    }
    assert(!live.recovering());
  }
  printf("Perch return: %d walk samples; 30/60/144 Hz; drop/redirect/reopen/monitor-DPI/handoff passed; eighteen moving integer-pixel exits and new-IME takeover.\n",walkSamples);
}
