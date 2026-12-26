#pragma once
#include "cat_controller.h"
namespace cat {
struct Pounce {
    using Frame=CatController::FrameOut;
    enum Phase { Free, Pending, Charge, Air, Recover } phase=Free;
    Frame anchor{}, release{}, last{};
    bool chargedTiming=true; // right-charge timing only; quick five-click hop retains legacy timing
    double downX=0,downY=0,tx=0,ty=0,start=0,launch=0,flight=0,yaw=0,aim=0,power=0;
    static double ease(double v){
        v=std::clamp(v,0.,1.);
        return v*v*(3-2*v);
    }
    // Symmetric beta(4,4) CDF, a C3 continuous time warp with zero
    // velocity/acceleration/jerk at both ends, peak 2.1875x average.
    // Reflect the polynomial for numerical stability near completion.
    static double flightProgress(double t){
        t=std::clamp(t,0.,1.);
        auto half=[](double u){return u*u*u*u*(35.+u*(-84.+u*(70.-20.*u)));};
        return t<=.5?half(t):1.-half(1.-t);
    }
    static double flightSpeed(double t){
        t=std::clamp(t,0.,1.);
        const double v=t*(1.-t);
        return 140.*v*v*v;
    }
    bool held() const{return phase==Pending||phase==Charge;}
    bool ignoreMouseAnimation(bool rightUp) const {
        return phase==Air || phase==Recover || (held() && !rightUp);
    }
    bool busy() const{return phase!=Free;}
    void down(double x,double y,double now){
        anchor=last; downX=tx=x;downY=ty=y;start=now;
        yaw=aim=anchor.pose.root.yaw;power=0;phase=Pending;
    }
    void move(double x,double y,double now){
        if(!held())return;
        tx=x;ty=y;
        if(phase==Pending && std::hypot(x-downX,y-downY)>=5){
            start=now; phase=Charge;
        }
        if(std::hypot(x-anchor.x,y-anchor.y)>2)
            aim=std::atan2(x-anchor.x,(y-anchor.y)/CatRig::SE);
    }
    Frame charge(double now,double dt){
        Frame f=anchor;f.hotX=tx;f.hotY=ty;
        if(phase==Pending)return f;
        const double t=(now-start)*.001;
        power=ease(t/.95);
        yaw+=CatPose::wrap(aim-yaw)*(1-std::exp(-dt*14));
        double beat=std::sin(TAU*(2.25*t+0.6*std::min(t,1.)*std::min(t,1.)));
        double amount=ease(t/.32);
        CatPose q;
        q.root.yaw=yaw;
        q.head.yaw=std::clamp(CatPose::wrap(aim-yaw),-.62,.62);
        q.head.y=43-21*power;
        q.head.pitch=.27*power;q.head.z=24+8*power;
        q.chest.y=24-11*power+.9*beat*amount;
        q.pelvis.y=24+10*power;
        q.pelvis.x=2.6*beat*amount;q.pelvis.roll=-.09*beat*amount;
        q.chest.roll=.08*beat*amount;
        q.tail.lift=(27+31*power)*DEG;q.tail.curlUp=14*DEG;
        q.tail.side=.21*std::sin(t*7);q.tail.curlSide=.35*std::sin(t*9);
        q.earL.splay=q.earR.splay=.25*power;
        q.eyes.open=1-.12*power;
        for(int i=0;i<4;i++){
            auto& foot=q.leg(i);
            double s=i%2?-1.:1.;
            double lift=std::max(0.,s*beat);
            if(i<2){
                foot.x=s*(10+4*power);
                foot.z=20+22*power+5*std::cos(t*TAU*2.25)*s*amount;
                foot.y=10*lift*amount;foot.curl=.32*lift*amount;
            }else{
                foot.z=-19-3*power;foot.y=2.2*amount*std::max(0.,-s*beat);
            }
        }
        f.pose=CatPose::lerp(anchor.pose,q,ease(t/.20));return f;
    }
    bool up(double x,double y,double now){
        if(!held())return false;
        move(x,y,now);
        if(phase==Pending){phase=Free;return true;}
        release=charge(now,.016);
        chargedTiming=true;
        launch=now;flight=std::clamp(175.+.26*std::hypot(tx-anchor.x,ty-anchor.y)+55*power,195.,490.);
        phase=Air;return false;
    }
    Frame frame(double now,double dt){
        if(held())return charge(now,dt);
        Frame f=release;
        double u=std::clamp((now-launch)/flight,0.,1.);
        // Use the same continuous progress for horizontal and vertical
        // flight. The release endpoint and ground recovery stay fixed.
        const double s=chargedTiming?flightProgress(u):u;
        double arc=4*s*(1-s),h=ease(u/.28);
        double endX=tx-36*f.scale*std::sin(aim),endY=ty-36*f.scale*std::cos(aim)*CatRig::SE;
        f.x=anchor.x+(endX-anchor.x)*s;
        f.y=anchor.y+(endY-anchor.y)*s;
        CatPose jump;
        jump.root.yaw=aim;
        jump.pelvis.y=24+4*arc;jump.chest.y=18+9*arc;
        jump.head.y=31+9*arc;jump.head.z=31;
        jump.legFL.z=jump.legFR.z=36+6*arc;
        jump.legBL.z=jump.legBR.z=-19-10*arc;
        jump.legFL.y=jump.legFR.y=4*arc;
        jump.tail.lift=.18+.3*(1-s);
        jump.tail.curlUp=.25;
        f.pose=CatPose::lerp(release.pose,jump,h);
        f.pose.root.y+=arc*(19+16*power);
        f.pose.shadow.alpha=1-.62*arc;f.pose.shadow.scale=1-.24*arc;
        if(u>=1){
            phase=Recover;
            double t=(now-launch-flight)/185.;
            double press=std::sin(PI*std::min(1.,t));
            f.pose.root.squash=1-.18*press;
            f.pose.fx.impactL=f.pose.fx.impactR=1-ease(t*1.6);
            CatPose idle;idle.root.yaw=aim;
            f.pose=CatPose::lerp(f.pose,idle,ease(t));
            if(t>=1)phase=Free;
        }
        return f;
    }
    void wind(Canvas2D& c,const Frame& f,double now) const{
        if(phase!=Charge||power<.04)return;
        c.save();c.translate(f.x,f.y);c.scale(f.scale,f.scale);
        const double sn=std::sin(yaw),cs=std::cos(yaw);
        for(int i=0;i<4;i++){
            double side=i%2?1.:-1.;
            double k=std::fmod((now-start)/415.+i*.27,1.);
            double x=side*(11+4*k),z=-23-18*k;
            double a=x*cs+z*sn,b=(z*cs-x*sn)*CatRig::SE-4-i/2*4-3*k;
            double len=7+10*power;
            c.setGlobalAlpha(.60*power*std::sin(PI*k));
            c.setStrokeStyle(RGBA::fromHex(0xD2F3FF));c.setLineWidth(1.65);
            c.beginPath();c.moveTo(a,b);
            c.quadraticCurveTo(a-len*sn*.5+side*3,b-len*cs*.18-2,a-len*sn+side*4,b-len*cs*CatRig::SE-7);
            c.stroke();
        }
        c.restore();
    }
};
}
