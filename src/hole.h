#pragma once
#include "pounce.h"
#include <cstdint>

namespace cat {
// A self-contained, short-lived visual gag. No pointer or window operations.
struct HoleTrip {
    using Frame = Pounce::Frame;
    enum Phase { Free, Watching, Notice, Walking, Sinking, Hidden, Falling, Landing };
    Phase phase = Free;
    Frame entry{}, last{};
    double nextTrial = 0, cooldownUntil = 0, started = 0, fallStart = 0, fallDuration = 460;
    double landingStart = 0, bodyX = 0, bodyY = 0, holeX = 0, holeY = 0;
    double heading = 0, fade = 1, portal = 0;
    uint32_t rng = 0x4af592b1u;
    bool seeded = false;
    bool trackReady = false;
    double trackX=0, trackY=0, fallY=0, trackAt=0;
    static constexpr double watchMs=720, noticeMs=270, walkMs=470, sinkMs=330, hideMs=110, landMs=290;
    static double ease(double t) { return Pounce::ease(t); }
    static double mix(double a,double b,double k){return a+(b-a)*k;}
    static double bound(double x,double lo,double hi){return std::clamp(x,lo,std::max(lo,hi));}
    static bool usable(const Frame& f,double w,double h){
        return std::isfinite(f.scale)&&f.scale>0&&std::isfinite(f.x)&&std::isfinite(f.y)
            &&w>=200*f.scale&&h>=130*f.scale;
    }
    bool busy() const { return phase!=Free; }
    bool catVisible() const { return phase!=Hidden; }
    double catAlpha() const { return fade; }
    double random01(){
        rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5;
        return (rng>>8)/16777216.;
    }
    void seed(uint32_t value){rng=value?value:1;seeded=true;}
    void seedFromTime(double now){
        if(seeded)return;
        rng ^= static_cast<uint32_t>(std::fmod(std::max(0.,now)*1000.,4294967296.));
        if(!rng)rng=1;
        seeded=true;
    }
    bool maybeStart(const Frame& f,double now,double idle,double w,double h){
        if(busy()||now<cooldownUntil||idle>1800||!usable(f,w,h))return false;
        seedFromTime(now);
        if(nextTrial==0){nextTrial=now+9000+11000*random01();return false;}
        if(now<nextTrial)return false;
        nextTrial=now+9000+17000*random01();
        return random01()<.20 && start(f,now,w,h);
    }
    bool start(const Frame& f,double now,double w,double h){
        if(busy()||!usable(f,w,h))return false;
        seedFromTime(now);
        entry=last=f; started=now; phase=Watching; fade=1; portal=0;trackReady=false;
        const double s=f.scale;
        bodyX=bound(f.x,40*s,w-40*s);bodyY=bound(f.y,74*s,h-25*s);
        double dir=(bodyX-56*s<34*s)?1:(bodyX+56*s>w-34*s?-1:(random01()<.5?1:-1));
        holeX=bound(bodyX+dir*56*s,30*s,w-30*s);
        holeY=bound(bodyY+6*s,74*s,h-16*s);
        heading=std::atan2(holeX-bodyX,(holeY-bodyY)/CatRig::SE);
        cooldownUntil=now+50000+25000*random01();
        nextTrial=cooldownUntil+10000;
        return true;
    }
    void cancel(double now){
        phase=Free;fade=1;portal=0;
        cooldownUntil=std::max(cooldownUntil,now+15000);
        nextTrial=std::max(nextTrial,cooldownUntil+5000);
    }
    void monitorChanged(double now){
        if(phase==Falling){trackReady=false;return;}
        if(busy())cancel(now);
    }
    CatPose attentive(double now,const Frame& f) const {
        CatPose q=CatPose::rest();
        q.root.yaw=entry.pose.root.yaw;
        double aim=std::atan2(f.hotX-bodyX,(f.hotY-bodyY)/CatRig::SE);
        q.head.yaw=std::clamp(CatPose::wrap(aim-q.root.yaw),-1.30,1.30);
        q.head.pitch=std::clamp((f.hotY-bodyY)/(125*entry.scale),-.36,.42);
        q.head.roll=.14*std::sin((now-started)*.007);
        q.earL.pitch=.08;q.earR.splay=.12;
        q.eyes.lookX=.55*std::sin(q.head.yaw);
        q.tail.side=.12*std::sin((now-started)*.007);
        return q;
    }
    void animate(Frame& f,double now,double dt,double w,double h){
        if(!busy())return;
        if(!usable(f,w,h)){cancel(now);return;}
        (void)dt;
        const double t=std::max(0.,now-started),s=entry.scale;
        constexpr double noticeAt=watchMs, walkAt=noticeAt+noticeMs,
            sinkAt=walkAt+walkMs, hiddenAt=sinkAt+sinkMs, fallAt=hiddenAt+hideMs;
        const double bodyYaw=entry.pose.root.yaw;
        fade=1;portal=0;
        f.grip={};
        if(t<noticeAt){
            phase=Watching;const double k=ease(t/180.);
            f.x=mix(entry.x,bodyX,k);f.y=mix(entry.y,bodyY,k);
            f.pose=CatPose::lerp(entry.pose,attentive(now,f),k);
        }else if(t<walkAt){
            phase=Notice;const double k=ease((t-noticeAt)/noticeMs);
            f.x=bodyX;f.y=bodyY;
            auto q=attentive(now,f);
            q.root.yaw=bodyYaw+CatPose::wrap(heading-bodyYaw)*k*.55;
            q.head.yaw=CatPose::wrap(heading-q.root.yaw)*k+q.head.yaw*(1-k);
            q.head.pitch=.42*k;q.head.y-=4*k;
            q.earL.pitch=q.earR.pitch=-.22*k;
            f.pose=q;portal=k;
        }else if(t<sinkAt){
            phase=Walking;const double u=(t-walkAt)/walkMs,k=ease(u);
            f.x=mix(bodyX,holeX,k);f.y=mix(bodyY,holeY,k);
            auto q=CatClips::instance().eval(ClipId::Walk,std::fmod(u*1.24,1.));
            q.root.yaw=heading;q.head.pitch=.25;q.head.yaw=0;
            auto prep=CatPose::rest();prep.root.yaw=bodyYaw+CatPose::wrap(heading-bodyYaw)*.55;
            prep.head.yaw=CatPose::wrap(heading-prep.root.yaw);
            prep.head.pitch=.42;prep.head.y-=4;
            f.pose=CatPose::lerp(prep,q,ease(u/.24));
            portal=1;
        }else if(t<hiddenAt){
            phase=Sinking;const double u=(t-sinkAt)/sinkMs,k=ease(u);
            f.x=holeX;f.y=holeY+12*s*k;
            auto q=CatClips::instance().eval(ClipId::Walk,.24);
            q.root.yaw=heading;q.head.pitch=-.45*k;
            q.head.y-=7*k;q.root.squash=1-.30*k;q.root.y=-18*k;
            for(int i=0;i<4;++i){auto& leg=q.leg(i);leg.curl=.45*k;leg.z+=std::sin(TAU*u*3+i)*10*k;}
            q.shadow.alpha=1-k;
            f.pose=q;f.scale=s*(1-.72*k);fade=1-ease((u-.48)/.45);portal=1;
        }else if(t<fallAt){
            phase=Hidden;f.x=holeX;f.y=holeY;f.scale=s;fade=0;portal=1-ease((t-hiddenAt)/hideMs);
        }else{
            if(phase!=Falling&&phase!=Landing){
                fallStart=started+fallAt;
                fallDuration=bound(280+std::sqrt(std::max(0.,f.hotY))*13.,360.,740.);
                phase=Falling;
            }
            if(phase==Falling){
                const double u=bound((now-fallStart)/fallDuration,0.,1.);
                // Follow live pointer coordinates with a short, time-based
                // flight steering response. First appearance/new monitor starts
                // exactly above its current pointer. Prevent a rising mouse
                // from pulling the cat back upwards during a gravity-driven drop.
                const double targetX=bound(f.hotX,0.,w);
                const double targetY=bound(f.hotY+16*s,64*s,h-17*s);
                if(!trackReady){
                    trackX=targetX;trackY=targetY;fallY=mix(-10*s,trackY,u*u);
                    trackAt=now;trackReady=true;
                }else{
                    double elapsed=std::max(0.,now-trackAt);
                    double k=1-std::exp(-elapsed/45.);
                    trackX=mix(trackX,targetX,k);trackY=mix(trackY,targetY,k);
                    trackAt=now;
                    fallY=std::max(fallY,mix(-10*s,trackY,u*u));
                }
                double gx=bound(trackX,37*s,w-37*s);
                f.x=mix(trackX,gx,ease((u-.6)/.4));
                f.y=bound(fallY,-10*s,h-17*s);f.scale=s;
                auto q=CatPose::rest();
                q.root.yaw=.30*std::sin(u*5);q.root.pitch=.12+.14*std::sin(u*8);
                q.root.roll=.24*std::sin((now-fallStart)*.024);
                q.head.y=46;q.head.pitch=-.33;q.eyes.open=1;q.mouth.open=.43;
                q.tail.lift=1.25;q.tail.curlUp=.22;q.tail.side=.32*std::sin(u*12);
                for(int i=0;i<4;++i){
                    auto& leg=q.leg(i);
                    const double a=(now-fallStart)*.037+i*1.64;
                    leg.x=(i%2?-1.:1.)*(13+3*std::cos(a));
                    leg.y=12+8*std::sin(a);leg.z=(i<2?21:-20)+12*std::cos(a);
                    leg.curl=.35+.35*std::sin(a);
                }
                q.earL.splay=q.earR.splay=.45;
                q.shadow.alpha=0;f.pose=q;
                if(u>=1){phase=Landing;landingStart=now;last=f;}
            }
            if(phase==Landing){
                double u=bound((now-landingStart)/landMs,0.,1.);
                f.x=last.x;f.y=last.y;f.scale=s;
                auto q=CatPose::rest();
                q.root.yaw=last.pose.root.yaw;
                q.root.squash=1-.24*std::sin(PI*ease(u));
                q.root.y=-6*std::sin(PI*u);q.shadow.alpha=ease(u/.4);
                q.fx.impactL=q.fx.impactR=ease(u/.20)*(1-ease((u-.20)/.8));
                f.pose=CatPose::lerp(last.pose,q,ease(u/.34));
                f.pose.root.squash=q.root.squash;f.pose.root.y=q.root.y;
                f.pose.shadow.alpha=q.shadow.alpha;
                if(u>=1){phase=Free;fade=1;portal=0;}
                return;
            }
        }
        last=f;
    }
    void drawPortal(Canvas2D& c,double now,bool front) const{
        if(!busy()||portal<=.001)return;
        double s=entry.scale;
        c.save();c.translate(holeX,holeY);c.scale(s,s);
        double k=.48+.52*portal;
        c.scale(k,k);c.setGlobalAlpha(portal);
        if(!front){
            c.setFillStyle(RGBA::fromHex(0x192B46,120));
            c.beginPath();c.ellipse(0,1,27,12,0,0,TAU);c.closePath();c.fill();
            c.setFillStyle(RGBA::fromHex(0x76528C));
            c.beginPath();c.ellipse(0,0,24,10,0,0,TAU);c.closePath();c.fill();
            c.setFillStyle(RGBA::fromHex(0x181322));
            c.beginPath();c.ellipse(0,0,20,7.8,0,0,TAU);c.closePath();c.fill();
            c.setStrokeStyle(RGBA::fromHex(0xDBC3FF,215));c.setLineWidth(1.8);
            c.beginPath();c.ellipse(0,0,23,9,0,PI,TAU);c.stroke();
            for(int i=0;i<3;++i){
                double a=(now-started)*.009+i*TAU/3;
                double px=26*std::cos(a),py=12*std::sin(a);
                c.setFillStyle(RGBA::fromHex(0xE5CBFF,190));
                c.beginPath();c.ellipse(px,py,1.4,1.4,0,0,TAU);c.fill();
            }
        }else{
            c.setStrokeStyle(RGBA::fromHex(0x9D78CD));c.setLineWidth(3);
            c.beginPath();c.ellipse(0,0,22.5,9.1,0,0,PI);c.stroke();
            c.setStrokeStyle(RGBA::fromHex(0xE5D7FF));c.setLineWidth(.9);
            c.beginPath();c.ellipse(0,.5,24,10.4,0,0,PI);c.stroke();
        }
        c.restore();
    }
};
} // namespace cat
