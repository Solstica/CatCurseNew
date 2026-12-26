#pragma once
#include "pounce.h"
#include <limits>
#include <vector>

namespace cat {
enum class EdgeSide { Auto, None, Left, Right, Top, Bottom };
struct EdgeBox {double l=0,t=0,r=0,b=0;};
struct EdgeInput { EdgeSide entry=EdgeSide::Auto,hold=EdgeSide::Auto; };

// Screen topology uses *physical* desktop rectangles, not DPI-scaled monitor
// positions, and tests the exact tangent coordinate across the shared edge.
struct OuterEdges {
    static double distance(EdgeBox m,EdgeSide s,double x,double y){
        switch(s){
        case EdgeSide::Left:return x-m.l;
        case EdgeSide::Right:return m.r-1-x;
        case EdgeSide::Top:return y-m.t;
        case EdgeSide::Bottom:return m.b-1-y;
        default:return 1e30;
        }
    }
    static bool external(EdgeBox m,EdgeSide s,double x,double y,const std::vector<EdgeBox>& others){
        for(auto o:others){
            if(o.l==m.l&&o.r==m.r&&o.t==m.t&&o.b==m.b)continue; // same / cloned monitor
            const bool crossY=y>=o.t&&y<o.b,crossX=x>=o.l&&x<o.r;
            switch(s){
            case EdgeSide::Left:if(crossY&&o.l<m.l&&o.r>=m.l)return false;break;
            case EdgeSide::Right:if(crossY&&o.r>m.r&&o.l<=m.r)return false;break;
            case EdgeSide::Top:if(crossX&&o.t<m.t&&o.b>=m.t)return false;break;
            case EdgeSide::Bottom:if(crossX&&o.b>m.b&&o.t<=m.b)return false;break;
            default:return false;
            }
        }
        return true;
    }
    static EdgeSide choose(EdgeBox m,double x,double y,double threshold,const std::vector<EdgeBox>& others={}, EdgeSide preferred=EdgeSide::None){
        if(x<m.l||y<m.t||x>=m.r||y>=m.b)return EdgeSide::None;
        if(preferred!=EdgeSide::None&&preferred!=EdgeSide::Auto&&distance(m,preferred,x,y)<=threshold&&external(m,preferred,x,y,others))return preferred;
        EdgeSide best=EdgeSide::None;double nearestLimit=threshold;
        for(auto s:{EdgeSide::Left,EdgeSide::Right,EdgeSide::Top,EdgeSide::Bottom}){
            const double d=distance(m,s,x,y);
            if(d<=nearestLimit&&external(m,s,x,y,others)){
                if(best!=EdgeSide::None&&d==nearestLimit)continue;
                nearestLimit=d;best=s;
            }
        }
        return best;
    }
    static EdgeInput at(EdgeBox m,double x,double y,double dpi,const std::vector<EdgeBox>& all={},EdgeSide preferred=EdgeSide::None){
        return {choose(m,x,y,5*dpi,all,preferred),choose(m,x,y,12*dpi,all,preferred)};
    }
};

// A real full-body exit/return with a screen-plane rotation of the *same rig*
// only when its body is already offscreen. No secondary sprite or opacity jump.
// Geometry is in the current monitor DIP basis; clip always describes the
// ORIGINAL monitor and is rebased if the pointer crosses to another monitor.
struct EdgePeek {
    using Frame=Pounce::Frame;
    enum Phase { Free, LeapOut, PauseOutside, Reveal, Observe, Yawn, Withdraw, Hidden, AbortWithdraw, LeapIn } phase=Free;
    EdgeSide side=EdgeSide::None;
    EdgeBox clip{};
    Frame entry{},last{};
    double tangent=0,scale=1,started=0,phaseAt=0,exitMs=0;
    double releaseDepth=0,releaseEyes=1,rotation_=0,eyeAlpha_=1;
    double posX=0,posY=0,insideX=0,insideY=0;
    bool head_=false,hide_=false,noEyes_=false,returnSoon=false,demo=false;
    static double E(double t){return Pounce::ease(t);}
    static double mix(double a,double b,double t){return a+(b-a)*t;}
    static double bounded(double v,double a,double b){return b>=a?std::clamp(v,a,b):(a+b)*.5;}
    static constexpr double pauseMs=150,revealMs=540,lookMs=1800,yawnMs=1030,withdrawMs=490,abortMs=240,returnMs=540;
    static constexpr double outside=117,headDepth=14; // scaled DIP: only the upright head/neck crosses the lip
    bool active()const{return phase!=Free;}
    bool hidden()const{return active()&&hide_;}
    bool peeking()const{return active()&&head_;}
    bool settled()const{return phase==Hidden;}
    double rotation()const{return rotation_;}
    double eyeAlpha()const{return eyeAlpha_;}
    bool hideFangs()const{return noEyes_;}
    double depth()const{
        switch(side){
        case EdgeSide::Left:return clip.l-last.x;
        case EdgeSide::Right:return last.x-clip.r;
        case EdgeSide::Top:return clip.t-last.y;
        case EdgeSide::Bottom:return last.y-clip.b;
        default:return outside*scale;
        }
    }
    bool horizontal()const{return side==EdgeSide::Left||side==EdgeSide::Right;}
    double angle()const{
        return side==EdgeSide::Left?PI*.5:side==EdgeSide::Right?-PI*.5:side==EdgeSide::Top?PI:0.;
    }
    void position(double d,double &x,double &y)const{
        switch(side){
        case EdgeSide::Left:x=clip.l-d;y=tangent;break;
        case EdgeSide::Right:x=clip.r+d;y=tangent;break;
        case EdgeSide::Top:x=tangent;y=clip.t-d;break;
        default:x=tangent;y=clip.b+d;break;
        }
    }
    double outwardYaw()const{return side==EdgeSide::Left?-PI*.5:side==EdgeSide::Right?PI*.5:side==EdgeSide::Top?PI:0.;}
    void landing(){
        position(-(horizontal()?65:side==EdgeSide::Top?106:34)*scale,insideX,insideY);
        insideX=bounded(insideX,clip.l+68*scale,clip.r-68*scale);
        insideY=bounded(insideY,clip.t+100*scale,clip.b-34*scale);
    }
    void start(const Frame& shown,EdgeSide selected,double w,double h,double now,bool preview=false){
        *this={};
        if(selected==EdgeSide::None||selected==EdgeSide::Auto||w<=0||h<=0)return;
        side=selected;scale=std::max(.1,shown.scale);clip={0,0,w,h};
        tangent=horizontal()?bounded(shown.hotY,60*scale,h-60*scale):bounded(shown.hotX,48*scale,w-48*scale);
        // At a corner the head sits far enough along the chosen edge for both
        // ears to be readable. Only one edge is latched for the entire scene.
        entry=last=shown;started=phaseAt=now;demo=preview;phase=LeapOut;
        double ox,oy;position(outside*scale,ox,oy);
        exitMs=std::clamp(280.+.34*std::hypot(ox-entry.x,oy-entry.y),360.,800.);
        landing();
    }
    void cancel(){*this={};}
    // For explicit high-priority input/action takeover. If the sprite is
    // already behind the border, land a standing cat in a safe visible place
    // rather than giving the click an invisible offscreen charge anchor.
    void interruptFrame(Frame& f)const{
        if(!active())return;
        f=last;
        if(head_||hide_||depth()>-25*scale){
            f.x=insideX;f.y=insideY;f.pose=CatPose::rest();
            f.pose.root.yaw=CatPose::wrap(outwardYaw()+PI);
        }
        f.grip={};
    }
    void rebase(double ol,double ot,double od,double nl,double nt,double nd,double newW,double newH,double hx,double hy,double now,bool oldMonitorExists=true){
        if(!active()||od<=0||nd<=0)return;
        if(!oldMonitorExists){
            Frame f=last;f.hotX=hx;f.hotY=hy;f.scale=std::max(.1,f.scale);
            EdgeSide sel=OuterEdges::choose({0,0,newW,newH},hx,hy,1e30);
            start(f,sel,newW,newH,now,false);
            if(active()){phase=Hidden;head_=false;hide_=true;position(outside*scale,last.x,last.y);returnSoon=true;}
            return;
        }
        auto X=[&](double x){return (ol+od*x-nl)/nd;};
        auto Y=[&](double y){return (ot+od*y-nt)/nd;};
        auto shift=[&](Frame& f){f.x=X(f.x);f.y=Y(f.y);f.hotX=X(f.hotX);f.hotY=Y(f.hotY);f.scale*=od/nd;};
        shift(entry);shift(last);
        clip={X(clip.l),Y(clip.t),X(clip.r),Y(clip.b)};
        tangent=horizontal()?Y(tangent):X(tangent);
        insideX=X(insideX);insideY=Y(insideY);
        posX=X(posX);posY=Y(posY);
        scale*=od/nd;releaseDepth*=od/nd;
        returnSoon=true;
    }
    CatPose headPose(double turn,double mouth,double eyes,double roll=0)const{
        auto q=CatPose::rest();
        // Body and tail lie below the screen's lip; the neck stretches up.
        // The user-facing head is the existing rig with its native face,
        // proper depth and coat, not a flat overlay or separate bitmap.
        q.root.yaw=0;q.pelvis.y=13;q.chest.y=17;q.chest.z=9;
        q.head.y=54+mouth*4;q.head.z=24;
        q.head.pitch=-.24-.36*mouth;q.head.yaw=turn;q.head.roll=roll;
        q.eyes.open=eyes;q.eyes.lookX=.75*turn;q.eyes.lookY=-.10;
        q.earL.splay=.10*std::max(0.,turn);q.earR.splay=.10*std::max(0.,-turn);
        q.mouth.open=mouth;q.tail.lift=-.25;q.tail.curlUp=-.4;q.tail.side=1.4;q.tail.curlSide=2;
        q.legFL={8,0,12,.8};q.legFR={-8,0,12,.8};q.legBL={10,0,-13,.8};q.legBR={-10,0,-13,.8};
        q.shadow.alpha=0;return q;
    }
    CatPose leap(double yaw,double arc)const{
        auto q=CatPose::rest();
        q.root.yaw=yaw;q.root.y=18*arc;
        q.pelvis.y=24+4*arc;q.chest.y=24+3*arc;
        q.head.y=46+5*arc;q.head.z=24;
        q.legFL.z=q.legFR.z=24+8*arc;q.legBL.z=q.legBR.z=-21-6*arc;
        q.legFL.y=q.legFR.y=4*arc;
        q.tail.lift=.30+.25*arc;q.tail.curlUp=.2+.25*arc;
        q.shadow.alpha=.8-.65*arc;return q;
    }
    void beginReturn(double now,bool fromHead){
        entry=last;
        if(fromHead){phase=AbortWithdraw;releaseDepth=depth();releaseEyes=eyeAlpha_;}
        else {
            phase=LeapIn;
            if(hide_){position(outside*scale,entry.x,entry.y);entry.pose=leap(CatPose::wrap(outwardYaw()+PI),0);}
        }
        phaseAt=now;
    }
    void advance(Frame& f,double now,bool pointerNear){
        if(!active())return;
        const double hotX=f.hotX,hotY=f.hotY,desiredScale=f.scale;
        if((returnSoon||(!pointerNear&&!demo))&&phase!=AbortWithdraw&&phase!=LeapIn)
            beginReturn(now,head_&&!hide_);
        // A late/frozen frame advances absolute phase clocks, never replays
        // the same peek while the pointer remains against the boundary.
        for(int i=0;i<10;++i){
            const double d=std::max(0.,now-phaseAt);
            double len=0;Phase next=phase;
            if(phase==LeapOut){len=exitMs;next=PauseOutside;}
            else if(phase==PauseOutside){len=pauseMs;next=Reveal;}
            else if(phase==Reveal){len=revealMs;next=Observe;}
            else if(phase==Observe){len=lookMs;next=Yawn;}
            else if(phase==Yawn){len=yawnMs;next=Withdraw;}
            else if(phase==Withdraw){len=withdrawMs;next=Hidden;}
            else if(phase==AbortWithdraw){len=abortMs;next=LeapIn;}
            else break;
            if(d<len)break;
            phaseAt+=len;phase=next;
            if(next==LeapIn){entry=last;position(outside*scale,entry.x,entry.y);entry.pose=leap(CatPose::wrap(outwardYaw()+PI),0);}
        }
        if(demo&&phase==Hidden){
            hide_=true;position(outside*scale,last.x,last.y);beginReturn(now,false);
        }
        const double t=std::max(0.,now-phaseAt);
        f=last;f.hotX=hotX;f.hotY=hotY;f.scale=scale;f.grip={};
        head_=false;hide_=false;rotation_=0;eyeAlpha_=1;noEyes_=false;
        if(phase==LeapOut){
            const double u=std::clamp(t/exitMs,0.,1.),k=E(u);
            double ox,oy;position(outside*scale,ox,oy);
            f.x=mix(entry.x,ox,k);f.y=mix(entry.y,oy,k);
            auto q=leap(outwardYaw(),4*u*(1-u));
            f.pose=CatPose::lerp(entry.pose,q,E(u/.28));
        }else if(phase==PauseOutside||phase==Hidden){
            position(outside*scale,f.x,f.y);f.pose=CatPose::rest();hide_=true;
        }else if(phase==LeapIn){
            const double u=std::clamp(t/returnMs,0.,1.),k=E(u);
            f.x=mix(entry.x,insideX,k);f.y=mix(entry.y,insideY,k);
            // Return facing the interior; land with all paws down at the
            // exact point that the common pursuit controller will adopt.
            const double yaw=(std::hypot(insideX-entry.x,insideY-entry.y)>.01)?
                std::atan2(insideX-entry.x,(insideY-entry.y)/CatRig::SE):CatPose::wrap(outwardYaw()+PI);
            auto q=leap(yaw,4*u*(1-u));auto rest=CatPose::rest();rest.root.yaw=yaw;
            f.pose=CatPose::lerp(CatPose::lerp(entry.pose,q,E(u/.25)),rest,E((u-.70)/.30));
            if(u>=1){f.pose=rest;f.scale=desiredScale;phase=Free;}
        }else{
            double z=headDepth*scale,turn=0,mouth=0,eyes=1,roll=0;
            head_=true;rotation_=angle();
            if(phase==Reveal){
                z=mix(outside,headDepth,E(t/revealMs))*scale;
                turn=-.28*(1-E(t/revealMs));roll=.12*(1-E(t/revealMs));
            }else if(phase==Observe){
                // Two deliberate looks, with short holds and a genuine
                // return to camera-facing gaze before yawning.
                turn=-.60*E(t/330)+1.23*E((t-540)/570)-.63*E((t-1280)/380);
                roll=-.14*turn;eyes=1.05;
            }else if(phase==Yawn){
                mouth=E((t-170)/230)*E((1030-t)/310);
                eyes=1-E((t-30)/140)*E((1030-t)/150);
                eyeAlpha_=1-E((t-30)/140)*E((1030-t)/150);
                noEyes_=true;
            }else if(phase==Withdraw){
                z=mix(headDepth,outside,E(t/withdrawMs))*scale;
                eyes=1-.25*E(t/withdrawMs);roll=-.10*E(t/withdrawMs);
            }else if(phase==AbortWithdraw){
                z=mix(releaseDepth,outside*scale,E(t/abortMs)); 
                eyeAlpha_=mix(releaseEyes,1.,E(t/abortMs));noEyes_=true;
                f.pose=CatPose::lerp(entry.pose,headPose(0,0,.85),E(t/abortMs));
                position(z,f.x,f.y);last=f;return;
            }
            f.pose=headPose(turn,mouth,eyes,roll);position(z,f.x,f.y);
        }
        last=f;
    }
};
}

