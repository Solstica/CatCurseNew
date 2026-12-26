#include "habits.h"
#include <cstdio>
#include <cassert>
using namespace cat;
int main(){
    Habits a;
    for(int i=0;i<5;i++){bool r=a.click(100+i*160,120,120);assert(r==(i==4));}
    for(int i=0;i<50;i++)a.motion(i*28+1000);
    assert(a.current==Habits::None);
    Pounce p;p.down(0,0,0);p.move(60,80,20);
    assert(p.ignoreMouseAnimation(false)&&!p.ignoreMouseAnimation(true));
    p.up(60,80,30);
    for(int i=0;i<2;i++){
        assert(p.ignoreMouseAnimation(true)&&p.ignoreMouseAnimation(false));
        p.frame(30+p.flight+10+i*190,.016);
    }
    assert(!p.busy()&&!p.ignoreMouseAnimation(false));
    a.start(Habits::Yawn,0);assert(a.eyeAlpha(900)==0);
    Pounce::Frame test;test.hotX=1;test.hotY=50;
    a={};a.animate(test,1000,600,500,500);assert(a.current==Habits::Peek);
    for(int i=0;i<3;i++){
        a.interrupt();test.hotX=100;
        a.animate(test,3000,1600,500,500);assert(a.current==i+1);
        a.animate(test,6500,5100,500,500);assert(a.current==0);
    }
    fprintf(stderr,"state=%zu click count+time+coords=%zu\n",sizeof(a),sizeof(a.clicks)+3*sizeof(double));
    Canvas2D c;c.resize(480,360);CatRig rig;CatRig::DrawOpts o;o.coat=CatCoat::Calico;
    for(int k=1;k<=6;k++){
        if(k==4)continue; a={};a.start(k<=3?Habits::Action(k):Habits::Peek,0);a.edge=PI*.5;
        Pounce h;h.last.x=165;h.last.y=255;h.last.scale=2.25;h.last.pose.root.yaw=.45;
        h.down(320,255,0);h.phase=Pounce::Charge;h.up(320,255,0);h.flight=245;h.power=.34;
        double dur=k==6?780:a.duration(a.current);
        for(int j=0;j<dur*.03;j++){
            double now=j*1000./30;
            Pounce::Frame f;f.x=k==5?352:216;f.y=255;f.scale=2.25;f.hotX=k==5?479:260;f.hotY=k==4?188:255;f.pose.root.yaw=.45;
            if(k<6)a.animate(f,now,0,480,360);
            else{if(h.busy())h.last=h.frame(now,1./30);f=h.last;}
            c.resetState();c.clear();
            std::fill_n(c.pixels(),480*360,0xff314453u);
            o.x=f.x;o.y=f.y;o.scale=f.scale;
            o.eyeAlpha=a.eyeAlpha(now);o.hideFangs=a.current==Habits::Yawn;
            rig.draw(c,f.pose,o);
            if(k>=4){
                int x=k==6?320:k==5?472:260,y=k==4?188:255;
                for(int dy=-6;dy<=6;dy++)for(int dx=-6;dx<=6;dx++)if(dx*dx+dy*dy<=36)c.pixels()[(y+dy)*480+x+dx]=0xffb6ea92;
            }
            fwrite(c.pixels(),4,480*360,stdout);
        }
    }
}
