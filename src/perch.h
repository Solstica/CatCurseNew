#pragma once
#include "pounce.h"
namespace cat {
// All positions in the drawing monitor's logical coordinates (including a panel
// on a different monitor). Keep the destination and last PRESENTED pose apart
// so a return or reversal in mid-flight starts where the cat actually was.
struct Perch {
    bool active=false,returning=false,arrived=false;
    double sx=0,sy=0,x=0,y=0,tx=0,ty=0,started=0,seen=0,changed=0,duration=0;
    bool capture=true,havePose=false;
    // Return is a short local jump to the desktop, then an actual walk.
    bool landingReady=false,walking=false;
    double landX=0,landY=0,walkStarted=0,stride=0,walkYaw=0,settlingSince=-1;
    CatPose launchPose{},screenPose{};
    bool returnPointerKnown=false;
    double returnHotX=0,returnHotY=0,movingNearSince=-1.,pointerMovedAt=-1e9;
    static bool target(double l,double t,double r,double b,double ml,double mt,double mr,double mb,double scale,double& px,double& py,double minimumWidth=54.){
        double half=60*scale,high=98*scale;
        if(mr-ml<2*half||r-l<minimumWidth||b-t<14||r<=ml||l>=mr||t>=mb||b<=mt)return false;
        // Sit near the list's right edge, a few pixels beyond it if
        // the monitor permits. If it doesn't, use the rightmost safe anchor.
        const double desired=r+std::min(10.*scale,(r-l)*.1);
        px=std::clamp(desired,ml+half,mr-half);
        if(t-mt>high+12*scale)py=t-12*scale;
        else if(mb-b>high+12*scale)py=b+high;
        else return false;
        return true;
    }
    static double flightMs(double distance){
        return std::clamp(290.+.22*std::max(0.,distance-180.),290.,680.);
    }
    void begin(double now,bool preserve){
        sx=x;sy=y;started=now;duration=0;arrived=false;
        landingReady=walking=false;
        stride=0;settlingSince=-1;
        returnPointerKnown=false;movingNearSince=-1.;pointerMovedAt=-1e9;
        capture=!preserve || !havePose;
        if(!capture)launchPose=screenPose;
    }
    void visit(double now,double ax,double ay,double px,double py){
        if(!active||returning){
            bool wasActive=active;
            if(!active){x=ax;y=ay;havePose=false;}
            begin(now,wasActive);changed=now;active=true;returning=false;
            duration=flightMs(std::hypot(px-sx,py-sy));
        }
        if(std::hypot(tx-px,ty-py)>2)changed=now;
        tx=px;ty=py;seen=now;
    }
    void leave(double now){
        if(active&&!returning){begin(now,true);returning=true;}
    }
    bool still(double now)const{return active&&!returning&&arrived&&now-changed>2500&&std::hypot(x-tx,y-ty)<.2;}
    bool wantsActiveFrames(double now)const{
        return active&&(returning||!arrived||now-changed<290||std::hypot(x-tx,y-ty)>.45);
    }
    void rebase(double oldLeft,double oldTop,double oldDpi,double newLeft,double newTop,double newDpi){
        if(!active || oldDpi<=0 || newDpi<=0)return;
        auto rx=[&](double v){return (oldLeft+oldDpi*v-newLeft)/newDpi;};
        auto ry=[&](double v){return (oldTop +oldDpi*v-newTop )/newDpi;};
        sx=rx(sx);x=rx(x);tx=rx(tx);sy=ry(sy);y=ry(y);ty=ry(ty);landX=rx(landX);landY=ry(landY);
        returnPointerKnown=false;movingNearSince=-1.;pointerMovedAt=-1e9;
    }
    static double bounded(double v,double lo,double hi){return hi>=lo?std::clamp(v,lo,hi):(lo+hi)*.5;}
    void finishFrame(Pounce::Frame& f){f.x=x;f.y=y;screenPose=f.pose;havePose=true;f.grip={};}
    void animateReturn(Pounce::Frame& f,double now,double dt,double viewW,double viewH){
        const double sc=std::max(.1,f.scale);
        const double hx=f.hotX,hy=f.hotY;
        dt=std::clamp(dt,0.,.05);
        if(!landingReady){
            // Anchor the landing once: mouse movement redirects the walk,
            // not the airborne cat. Prefer down, with room for its feet.
            const double toward=std::clamp(hx-sx,-25*sc,25*sc);
            landX=sx+toward; landY=sy+43*sc;
            if(std::isfinite(viewH)&&viewH<1e20&&landY>viewH-28*sc)landY=sy-31*sc;
            // Do not snap an off-monitor anchor after a DPI/monitor rebase.
            if(sx>=0&&sx<=viewW)landX=bounded(landX,55*sc,viewW-55*sc);
            if(sy>=0&&sy<=viewH)landY=bounded(landY,95*sc,viewH-28*sc);
            walkYaw=std::hypot(landX-sx,landY-sy)>.01?std::atan2(landX-sx,(landY-sy)/CatRig::SE):launchPose.root.yaw;
            duration=410.;
            landingReady=true;
        }
        auto grounded=CatPose::rest();
        grounded.root.yaw=walkYaw;
        if(!walking){
            const double u=std::clamp((now-started)/duration,0.,1.);
            const double k=Pounce::ease(u),arc=4*u*(1-u);
            x=sx+(landX-sx)*k;y=sy+(landY-sy)*k;
            auto jump=grounded;
            jump.root.y=22*arc;
            jump.legFL.z=jump.legFR.z=20+10*arc;
            jump.legBL.z=jump.legBR.z=-18-6*arc;
            jump.shadow.alpha=1-.6*arc;
            f.pose=CatPose::lerp(CatPose::lerp(launchPose,jump,Pounce::ease(u/.27)),grounded,Pounce::ease((u-.72)/.28));
            finishFrame(f);
            if(u>=1){walking=true;walkStarted=now;stride=0;}
            return;
        }
        // Recompute a comfortable mouse-relative stopping point every frame.
        // Ground motion is bounded by speed, not remapped to an elapsed
        // percentage of a moving endpoint.
        if(returnPointerKnown&&std::hypot(hx-returnHotX,hy-returnHotY)>.08*sc)pointerMovedAt=now;
        returnHotX=hx;returnHotY=hy;returnPointerKnown=true;
        const bool pointerMoving=now-pointerMovedAt<=100.;
        double dx=hx-x,dy=hy-y,len=std::hypot(dx,dy);
        const double followGap=58*sc;
        const double ratio=len>followGap?(len-followGap)/len:0.;
        const double tx2=bounded(x+dx*ratio,45*sc,viewW-45*sc);
        const double ty2=bounded(y+dy*ratio,95*sc,viewH-28*sc);
        // If the monitor changed while returning, advance continuously from
        // the converted off-screen location before being inside new bounds.
        dx=tx2-x;dy=ty2-y;const double dist=std::hypot(dx,dy);
        if(dist>2*sc){settlingSince=-1;
            const double desired=std::atan2(dx,dy/CatRig::SE);
            walkYaw+=CatPose::wrap(desired-walkYaw)*(1-std::exp(-dt*13.));
            const double speed=(155*sc+95)*std::clamp(dist/(32*sc),.25,1.);
            const double step=std::min(dist,speed*dt);
            x+=dx/dist*step;y+=dy/dist*step;stride+=step;
        }else if(settlingSince<0)settlingSince=now;
        grounded.root.yaw=walkYaw;
        auto gait=CatClips::instance().eval(ClipId::Walk,std::fmod(stride/(42*sc),1.));
        gait.root.yaw=walkYaw;
        const double blend=Pounce::ease((now-walkStarted)/170.)*(settlingSince<0?1.:1.-Pounce::ease((now-settlingSince)/180.));
        f.pose=CatPose::lerp(grounded,gait,blend);
        finishFrame(f);
        if(settlingSince>=0&&now-settlingSince>=180.){f.pose=grounded;finishFrame(f);active=false;returning=false;walking=false;}
        // A continuous slow cursor movement must not lock the cat in the
        // candidate's exit gait after it has already walked close. Retain
        // the displayed gait pose; the normal controller's protected
        // adoption carries any remaining approach without a snap.
        if(pointerMoving&&now-walkStarted>=170.&&dist<=24.*sc&&
            std::hypot(hx-x,hy-y)<=followGap+24.*sc){
            if(movingNearSince<0.)movingNearSince=now;
            if(now-movingNearSince>=50.){active=false;returning=false;walking=false;}
        }else movingNearSince=-1.;
    }
    void animate(Pounce::Frame& f,double now,double dt,double viewW=1e30,double viewH=1e30){
        if(!active)return;
        if(capture){launchPose=f.pose;capture=false;}
        if(returning){animateReturn(f,now,dt,viewW,viewH);return;}
        double endX=tx,endY=ty;
        if(duration<=0)duration=flightMs(std::hypot(endX-sx,endY-sy));
        double u=std::clamp((now-started)/duration,0.,1.);
        auto sit=CatClips::instance().eval(ClipId::Sit,std::fmod(std::max(0.,now-started)/3600.,1.));
        sit.root.yaw=-.24;sit.head.pitch=.23;sit.head.yaw=.15*std::sin(now*.002);
        if(u<1||!arrived){
            double k=Pounce::ease(u);
            x=sx+(endX-sx)*k;y=sy+(endY-sy)*k;
            if(u>=1)arrived=true;
        }else{
            const double k=-std::expm1(-26.*std::max(0.,dt));
            x+=(tx-x)*k;y+=(ty-y)*k;
        }
        if(arrived){
            f.pose=sit;
        }else{
            auto bound=CatPose::rest();
            double dx=endX-sx,dy=endY-sy;
            bound.root.yaw=(std::hypot(dx,dy)>.1)?std::atan2(dx,dy/CatRig::SE):launchPose.root.yaw;
            const double arc=4*u*(1-u);
            bound.legFL.z=bound.legFR.z=22+12*arc;
            bound.legBL.z=bound.legBR.z=-19-8*arc;
            bound.root.y=arc*(26.+std::min(duration*.018,11.));bound.shadow.alpha=1-.75*arc;
            const auto& landPose=sit;
            f.pose=CatPose::lerp(CatPose::lerp(launchPose,bound,Pounce::ease(u/.28)),landPose,Pounce::ease((u-.62)/.38));
        }
        f.x=x;f.y=y;screenPose=f.pose;havePose=true;
    }
};
}
