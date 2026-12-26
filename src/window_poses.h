#pragma once
#include "pounce.h"

namespace cat {

enum class ReactionKind { Hiss, Confused, Curious };

// A short override of the walking controller. World coordinates are monitor
// logical pixels. The exact displayed frame is captured so entry is continuous.
struct WindowReaction {
    ReactionKind kind=ReactionKind::Hiss;
    Pounce::Frame origin{};
    double started=0, tx=0, ty=0, sx=0, sy=0, ex=0, ey=0, yaw=0, face=0;
    double puff=0, hiss=0, faceArch=0, hissPhase=0;
    bool running=false;
    static double e(double x){return Pounce::ease(x);}
    static double bounded(double x,double lo,double hi){return hi>=lo?std::clamp(x,lo,hi):(lo+hi)*.5;}
    static double duration(ReactionKind kind) {
        switch(kind) {
            case ReactionKind::Hiss:return 1650.;
            case ReactionKind::Confused:return 1700.;
            default:return 2150.;
        }
    }
    bool active() const {return running;}
    void cancel(){running=false;puff=hiss=faceArch=hissPhase=0;}
    void start(ReactionKind choice,const Pounce::Frame& shown,double now,double targetX,double targetY,double w,double h){
        origin=shown;started=now;kind=choice;running=true;puff=hiss=faceArch=hissPhase=0;
        const double sc=shown.scale;
        tx=bounded(targetX,0,w);ty=bounded(targetY,0,h);
        const bool inX=shown.x>=0&&shown.x<=w,inY=shown.y>=0&&shown.y<=h;
        sx=inX?bounded(shown.x,72*sc,w-72*sc):shown.x;
        sy=inY?bounded(shown.y,100*sc,h-30*sc):shown.y;
        ex=sx;ey=sy;
        double dx=tx-sx,dy=ty-sy,dist=std::hypot(dx,dy);
        yaw=dist>1?std::atan2(dx,dy/CatRig::SE):shown.pose.root.yaw;
        // Stay three-quarter profile for the readable snarl.
        face=(dx>=0?1.05:-1.05);
        if(kind==ReactionKind::Curious && dist>1){
            // Approach by up to a short walk, not a teleport across a monitor.
            const double approach=std::min(86*sc,std::max(0.,dist-30*sc));
            ex=sx+approach*dx/dist;ey=sy+approach*dy/dist;
            if(inX)ex=bounded(ex,72*sc,w-72*sc);
            if(inY)ey=bounded(ey,100*sc,h-30*sc);
        }
    }
    // Writes the final grounded pose even if this call returns false.
    // Pointer coordinates in the incoming live frame are preserved.
    bool animate(Pounce::Frame& out,double now){
        if(!running)return false;
        const double a=std::clamp(now-started,0.,duration(kind)), t=a/duration(kind), sc=origin.scale;
        const double in=e(a/180.), settle=e((a-(duration(kind)-300.))/300.);
        auto rest=CatPose::rest(), q=rest;
        out.x=origin.x+(sx-origin.x)*in;
        out.y=origin.y+(sy-origin.y)*in;
        out.scale=sc;out.grip={};out.away=0;
        if(kind==ReactionKind::Hiss){
            const double alarm=e(a/260.)*(1-settle);
            const double blast=e((a-300.)/145.)*(1-e((a-1070.)/220.));
            const double trembling=std::sin(a*.037)*blast;
            q.root.yaw=face;q.root.squash=1+.12*alarm;
            // Draw legs together, lift rump and spine, lower head, pin ears.
            q.pelvis.y=25+16*alarm;q.pelvis.z=-15+5*alarm;
            q.chest.y=27+8*alarm;q.chest.z=13-4*alarm;
            q.head.y=50-13*alarm;q.head.z=22+8*alarm;
            // The actual second V9's ReactionAnim::defensive face channels.
            // The first V9's torso yaw/position and head anchor remain;
            // compensate the different parent yaw for the same world-facing head.
            const double faceTime=a*(1550./1650.);
            const double faceA=e((faceTime-60)/250)*e((1550.-faceTime)/380);
            const double faceH=e((faceTime-310)/150)*e((1550.-faceTime-170)/400);
            const double heading=std::fabs(tx-sx)<2 ? .42 : (tx>sx?1.24:-1.24);
            q.head.pitch=.13+.06*faceA;
            q.head.yaw=CatPose::wrap(heading-.64*std::sin(heading)-face);
            q.head.roll=0;
            q.earL.pitch=q.earR.pitch=1.30*faceA;
            q.earL.splay=q.earR.splay=-.92*faceA;
            q.eyes.open=1-.62*faceA;
            q.eyes.lookX=.24*std::sin(heading);
            q.tail.lift=.61+1.15*alarm;q.tail.side=.18*alarm;
            q.tail.curlUp=.7-.95*alarm;q.tail.curlSide=.17*trembling;
            for(int i=0;i<4;i++){auto& l=q.leg(i);l.z=(i<2?1:-1)*(17-3*alarm);l.x=(i%2?-1.:1.)*(10+1.5*alarm);}
            q.mouth.open=faceH*(.88+.10*std::sin(faceTime*.055));
            puff=alarm;faceArch=faceA;hiss=faceH;hissPhase=faceTime*.009;
            out.x-=std::sin(face)*5*sc*alarm;
            rest.root.yaw=face;
        }else if(kind==ReactionKind::Confused){
            q=CatClips::instance().eval(ClipId::Sit,0.12);
            const double pose=e(a/300.)*(1-settle);
            const double tilt=e((a-160.)/210.)*(1-e((a-740.)/200.))-.77*e((a-900.)/210.)*(1-e((a-1300.)/220.));
            q.root.yaw=.25*face;q.head.yaw=.24*face;
            q.head.roll=.52*tilt;q.head.pitch=-.14*pose;
            q.eyes.open=1+.12*pose;q.eyes.lookX=.32*tilt;
            q.earL.pitch=.32*std::max(0.,tilt);q.earR.splay=.31*std::max(0.,-tilt);
            q.tail.side=.68;q.tail.lift=.26;
            rest.root.yaw=q.root.yaw;
        }else{
            const double travel=e((a-190.)/930.);
            out.x+=(ex-sx)*travel;out.y+=(ey-sy)*travel;
            const double stepping=e((a-180.)/140.)*(1-e((a-980.)/140.));
            q=CatClips::instance().eval(ClipId::Walk,std::fmod(a/420.,1.));
            auto peering=CatPose::rest();peering.root.yaw=yaw;
            const double sniff=e((a-1110.)/250.)*(1-e((a-1850.)/220.)), breath=std::sin(a*.032)*sniff;
            peering.pelvis.y=24;peering.chest.y=25-4*sniff;
            peering.chest.z=13+5*sniff;peering.head.z=22+13*sniff+2*breath;
            peering.head.y=50-11*sniff+1.3*breath;
            peering.head.pitch=.18*sniff;peering.head.roll=.17*sniff;
            peering.earL.splay=-.12*sniff;peering.earR.pitch=-.18*sniff;
            peering.tail.lift=.9+.13*breath;peering.tail.curlSide=.16+.22*std::sin(a*.007);
            peering.eyes.open=1.04;peering.eyes.lookY=.16*sniff;
            q=CatPose::lerp(peering,q,(std::hypot(ex-sx,ey-sy)>1)?stepping:0.);
            q.root.yaw=yaw;
            rest.root.yaw=yaw;
        }
        q=CatPose::lerp(q,rest,settle);
        out.pose=CatPose::lerp(origin.pose,q,in);
        if(t>=1){cancel();return false;}
        return true;
    }
    void style(CatRig::DrawOpts& o,double) const{
        if(!running)return;
        o.eyeAlpha=1;o.hideFangs=false;o.furRaised=puff;o.faceArch=faceArch;o.hiss=hiss;o.hissPhase=hissPhase;
    }
};
}
