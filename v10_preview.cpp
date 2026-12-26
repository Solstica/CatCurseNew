#include "perch.h"
#include <cstdio>
#include <cstring>
using namespace cat;
void background(Canvas2D& c){c.resetState();c.clear();std::fill_n(c.pixels(),c.width()*c.height(),0xff314453u);}
void rect(Canvas2D& c,double x,double y,double w,double h,uint32_t rgb){c.setFillStyle(RGBA::fromHex(rgb));c.beginPath();c.moveTo(x,y);c.lineTo(x+w,y);c.lineTo(x+w,y+h);c.lineTo(x,y+h);c.closePath();c.fill();}
void cursor(Canvas2D& c,double x,double y){c.setFillStyle(RGBA::fromHex(0xA6E3A1));c.beginPath();c.arc(x,y,4.5,0.,TAU);c.fill();}
int main(int argc,char** argv){
    bool pounce=argc>1&&std::strcmp(argv[1],"pounce")==0;
    CatRig rig;Canvas2D c;
    if(pounce){
        constexpr int w=560,h=270;
        c.resize(w,h*2);
        Pounce p0,p1;
        p0.last.x=78;p0.last.y=180;p0.last.scale=1.35;p0.last.pose.root.yaw=1.1;
        p0.down(100,180,0);p0.move(470,185,20);p0.up(470,185,1000);
        p1=p0;p0.chargedTiming=false;
        for(int i=0;i<42;++i){
            double t=i*16.6666667;double now=1000+t;
            background(c);
            for(int j=0;j<2;j++){
                auto& q=j==0?p0:p1;
                auto f=q.busy()?q.frame(now,1./60):q.last;
                q.last=f;CatRig::DrawOpts o;o.coat=CatCoat::Calico;o.x=f.x;o.y=f.y+j*h;o.scale=f.scale;
                rig.draw(c,f.pose,o);cursor(c,470,185+j*h);
            }
            fwrite(c.pixels(),4,w*h*2,stdout);
        }
    }else{
        constexpr int w=600,h=370;
        c.resize(w,h);
        Pounce::Frame base;base.x=95;base.y=285;base.scale=1.2;base.hotX=525;base.hotY=290;base.pose.root.yaw=1.1;
        Perch p;Pounce::Frame last=base;
        for(int i=0;i<126;++i){
            double now=i*1000./24.;bool showing=now>=250&&now<1450;
            // The "window" is synthetic, not an actual IME or live input.
            if(showing){
                double targetX=0,targetY=0;Perch::target(140,165,460,205,0,0,w,h,base.scale,targetX,targetY);
                p.visit(now,last.x,last.y,targetX,targetY);
            }else if(p.active&&!p.returning)p.leave(now);
            double u=Pounce::ease((now-2250)/420.);
            base.hotX=525+(160-525)*u;base.hotY=280+(300-280)*u;
            Pounce::Frame f=base;
            if(p.active){p.animate(f,now,1./24.,w,h);if(!p.active){base.x=f.x;base.y=f.y;base.pose=f.pose;}}
            last=f;
            background(c);
            if(showing){
                rect(c,140,165,320,40,0xD6DFE4);rect(c,147,172,306,26,0xF5F7F9);
                for(int j=0;j<5;j++)rect(c,154+61*j,179,44,10,j==0?0x95ABC0:0xCED8DE);
            }
            cursor(c,base.hotX,base.hotY);CatRig::DrawOpts o;o.coat=CatCoat::Calico;o.x=f.x;o.y=f.y;o.scale=f.scale;
            rig.draw(c,f.pose,o);fwrite(c.pixels(),4,w*h,stdout);
        }
    }
}
