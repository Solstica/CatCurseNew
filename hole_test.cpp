#include "hole.h"
#include <cassert>
#include <cstdio>
using namespace cat;
int main(){
    HoleTrip a; Pounce::Frame f; f.scale=.78;f.x=240;f.y=230;f.hotX=300;f.hotY=250;
    assert(!a.maybeStart(f,0,0,640,480));
    assert(a.start(f,1000,640,480));assert(a.busy());
    auto base=f;
    auto at=[&](double t,double x,double y,double w=640,double h=480){
        auto p=base;p.hotX=x;p.hotY=y;a.animate(p,1000+t,.016,w,h);
        assert(std::isfinite(p.x)&&std::isfinite(p.y)&&std::isfinite(p.scale)&&p.scale>0);
        assert(p.hotX==x&&p.hotY==y);
        return p;
    };
    auto p=at(250,530,250);assert(a.phase==HoleTrip::Watching);
    assert(p.x==a.bodyX&&p.y==a.bodyY);
    const double yaw=p.pose.head.yaw;
    p=at(350,50,250);assert(yaw*p.pose.head.yaw<0);
    p=at(800,300,250);assert(a.phase==HoleTrip::Notice&&a.portal>0);
    p=at(1070,300,250);assert(a.phase==HoleTrip::Walking);
    p=at(1400,300,250);assert(std::hypot(p.x-a.holeX,p.y-a.holeY)<30);
    p=at(1690,300,250);assert(a.phase==HoleTrip::Sinking&&p.scale<base.scale);
    p=at(1840,300,250);assert(a.phase==HoleTrip::Hidden&&!a.catVisible());
    p=at(1910,310,250);assert(a.phase==HoleTrip::Falling&&a.catVisible()&&p.x==310);
    auto q=at(2050,510,290);assert(q.x>310&&q.x<510&&q.y>p.y&&q.pose.legFL.y!=p.pose.legFL.y);
    auto r=at(2066,100,30);assert(r.x<q.x&&r.x>100&&r.y>=q.y); // steer continuously, no upwards bounce
    q=at(2082,100,30);assert(q.x<r.x&&q.x>100&&q.y>=r.y);
    a.monitorChanged(3100);assert(a.busy());
    q=at(2110,80,200,480,380);assert(q.x==80);
    q=at(2700,479,379,480,380);assert(a.phase==HoleTrip::Landing&&q.x<479&&q.y<379);
    p=at(3000,5,5,480,380);assert(!a.busy()&&p.x==q.x&&p.y==q.y&&p.scale==base.scale);
    assert(!a.maybeStart(base,4200,0,640,480));
    assert(a.start(base,5000,640,480));a.monitorChanged(5010);assert(!a.busy());
    assert(!a.start(base,6000,100,70));
    HoleTrip chanceA,chanceB; chanceA.seed(12345u); chanceB.seed(12345u);
    assert(!chanceA.maybeStart(base,0,0,640,480)&&!chanceB.maybeStart(base,0,0,640,480));
    assert(chanceA.nextTrial==chanceB.nextTrial&&chanceA.nextTrial>=9000);
    bool chosen=false;
    for(int i=0;i<100&&!chosen;++i){
        double now=chanceA.nextTrial;
        assert(!chanceA.maybeStart(base,now-1,0,640,480));
        assert(!chanceA.maybeStart(base,now,2000,640,480));
        bool x=chanceA.maybeStart(base,now,0,640,480);
        bool y=chanceB.maybeStart(base,now,0,640,480);
        assert(x==y);chosen=x;
    }
    assert(chosen);chanceA.cancel(chanceA.nextTrial);assert(!chanceA.busy());
    assert(!chanceA.maybeStart(base,chanceA.cooldownUntil-1,0,640,480));
    for(double s:{.55,.78,1.16}){
        for(int corner=0;corner<4;++corner){
            a={};f.scale=s;f.x=corner%2?0:640;f.y=corner/2?0:480;f.hotX=f.x;f.hotY=f.y;
            assert(a.start(f,0,640,480));
            assert(a.holeX>=30*s&&a.holeX<=640-30*s);
            assert(a.holeY>=74*s&&a.holeY<=480-16*s);
            Canvas2D canvas; CatRig rig; CatRig::DrawOpts o;
            const int size=s<=.55?200:s<=.78?240:300;const int ay=s<=.55?127:s<=.78?152:190;
            canvas.resize(size,size);
            for(int j=0;j<=130;++j){
                const double t=j*1000./45;auto p=f;a.animate(p,t,1./45,640,480);
                canvas.resetState();canvas.clear();canvas.translate(size/2.-p.x,ay-p.y);
                a.drawPortal(canvas,t,false);
                o.x=p.x;o.y=p.y;o.scale=p.scale;
                if(a.catVisible()){canvas.save();canvas.setGlobalAlpha(a.catAlpha());rig.draw(canvas,p.pose,o);canvas.restore();}
                a.drawPortal(canvas,t,true);
                assert(!canvas.overflow());
                if(!a.busy())break;
            }
            assert(!a.busy());
        }
    }
    std::puts("hole state, live-pointer tracking, cooldown, switch, corner rendering passed");
}
