#pragma once
#include "pounce.h"

namespace cat {

// Return to the normal CatController's paw-reach gap after a foreground
// animation. Work from the last actual displayed position, never its hidden
// controller estimate. A new foreground action may take over at any frame.
struct ReturnFollow {
    using Frame=Pounce::Frame;
    static constexpr double reach=CatClips::REACH_Z+1.8;
    static constexpr double maxRunSpeed=410.; // model units per second
    static constexpr double maxWalkSpeed=170.;
    bool active=false;
    double x=0,y=0,yaw=0,phase=0,started=0,settled=-1,runBlend=0,gait=0;
    CatPose entry{};
    bool hasPointer=false;
    double lastHX=0,lastHY=0,movingNearSince=-1,pointerMovedAt=-1e9;
    void start(const Frame& shown,double now){
        active=true;x=shown.x;y=shown.y;yaw=shown.pose.root.yaw;
        phase=runBlend=gait=0;started=now;settled=-1;entry=shown.pose;
        hasPointer=false;movingNearSince=-1;pointerMovedAt=-1e9;
    }
    void cancel(){active=false;settled=-1;movingNearSince=-1;hasPointer=false;pointerMovedAt=-1e9;}
    void rebase(double oldLeft,double oldTop,double oldDpi,double newLeft,double newTop,double newDpi){
        if(!active||!(oldDpi>0)||!(newDpi>0))return;
        x=(oldLeft+oldDpi*x-newLeft)/newDpi;
        y=(oldTop+oldDpi*y-newTop)/newDpi;
        settled=-1;movingNearSince=-1;hasPointer=false;pointerMovedAt=-1e9;
    }
    // f carries the live mouse position and current size. The call that
    // finishes still writes the visible final frame, suitable for handBack.
    void animate(Frame& f,double now,double dt,double viewW=1e30,double viewH=1e30){
        if(!active)return;
        dt=std::clamp(dt,0.,.05);
        const double sc=std::max(.1,f.scale), sy=sc*CatRig::SE;
        const double hx=std::clamp(f.hotX,0.,viewW),hy=std::clamp(f.hotY,0.,viewH);
        if(hasPointer&&std::hypot((hx-lastHX)/sc,(hy-lastHY)/sy)>.08)pointerMovedAt=now;
        lastHX=hx;lastHY=hy;hasPointer=true;
        // Actual Windows cursor positions are integer pixels. At high
        // refresh a slow-moving mouse may be unchanged for several frames.
        const bool pointerMoving=now-pointerMovedAt<=100.;
        const double dx=(hx-x)/sc,dy=(hy-y)/sy;
        const double len=std::hypot(dx,dy);
        double desired=len>.25?std::atan2(dx,dy):yaw;
        // If the radial paw-gap target lies outside this monitor, prefer
        // its reflected in-screen side. The displayed position itself is
        // never clamped (including cross-monitor negative coordinates).
        double sn=std::sin(desired),cs=std::cos(desired);
        if(hx-reach*sc*sn<0. || hx-reach*sc*sn>viewW)sn=-sn;
        if(hy-reach*sy*cs<0. || hy-reach*sy*cs>viewH)cs=-cs;
        desired=std::atan2(sn,cs);
        const double ex=dx-reach*sn,ey=dy-reach*cs;
        const double dist=std::hypot(ex,ey);
        // Face the direction of travel for a long run across the edge,
        // then turn to face the pointer for the handoff.
        const double travelYaw=dist>reach*2.?std::atan2(ex,ey):desired;
        const double turn=CatPose::wrap(travelYaw-yaw);
        const bool initial=now<=started;
        if(!initial)yaw=CatPose::wrap(yaw+std::clamp(turn,-12.*dt,12.*dt));
        // Radial desired anchor is the normal controller's 41.8 model-unit
        // gap. Far targets use a running cycle; nearby targets walk or backstep.
        const double run=std::clamp((dist-55.)/115.,0.,1.);
        runBlend+=(run-runBlend)*(1.-std::exp(-dt*10.));
        const double speed=std::min(maxWalkSpeed+(maxRunSpeed-maxWalkSpeed)*run,
                                    12.+dist*8.);
        const double step=initial?0.:std::min(dist,speed*dt);
        if(dist>1e-9){x+=sc*step*ex/dist;y+=sy*step*ey/dist;}
        const double moving=dt>1e-9?step/dt:0.;
        const double gaitGoal=std::clamp(moving/70.,0.,1.);
        gait+=(gaitGoal-gait)*(1.-std::exp(-dt*13.));
        phase=std::fmod(phase+step/(40.+22.*runBlend),1.);
        // Near the normal anchor and matching direction, smoothly finish the
        // gait into the actual Idle clip. No time limit on distant pursuit.
        if(!initial&&dist<=1.5&&std::fabs(turn)<.035) {
            if(settled<0)settled=now;
        }else settled=-1;
        const double finish=settled>=0?Pounce::ease((now-settled)/180.):0.;
        auto idle=CatClips::instance().eval(ClipId::Idle,0.);
        idle.root.yaw+=yaw;
        auto walk=CatClips::instance().eval(ClipId::Walk,phase);
        auto sprint=CatClips::instance().eval(ClipId::Run,phase);
        auto stride=CatPose::lerp(walk,sprint,runBlend);
        stride.root.yaw+=yaw;
        auto pose=CatPose::lerp(idle,stride,gait*(1.-finish));
        pose=CatPose::lerp(entry,pose,Pounce::ease((now-started)/150.));
        f.pose=pose;f.x=x;f.y=y;f.grip={};
        f.away=std::hypot(hx-x-reach*sc*std::sin(yaw),hy-y-reach*sy*std::cos(yaw));
        f.state=finish>0.95?"idle":runBlend>.4?"run":"walk";
        if(finish>=1. && f.away<=2.*sc){active=false;f.pose=idle;f.state="idle";}
        // A slowly moving pointer may keep the ideal anchor offset >1.5
        // forever. Once in safe handback range, don't force the user to
        // stop moving the mouse to regain normal responsive follow. Keep
        // the actual gait pose and anchor; CatController::adoptDisplayed
        // protects its next rendered frame.
        const double handoffGap=std::hypot((hx-x)/sc,(hy-y)/sy);
        if(!initial&&pointerMoving&&now-started>=150.&&
            dist<=CatController::RECOVERY_RELEASE_GAP&&
            handoffGap<=reach+CatController::RECOVERY_RELEASE_GAP&&std::fabs(turn)<.35){
            if(movingNearSince<0) movingNearSince=now;
            if(now-movingNearSince>=50.)active=false;
        }else movingNearSince=-1;
    }
};
}
