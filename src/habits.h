#pragma once
#include "pounce.h"
namespace cat {
struct Habits {
    enum Action {None,Wash,Groom,Yawn,Peek,Knead,TailWatch,Tilt,Loaf,BackSit};
    Action current=None;
    bool anchorReady=false;
    double holdX=0,holdY=0,holdYaw=0;
    bool holdingAnchor() const{return current!=None && current!=Peek && (manual||current==Tilt);}
    int clicks=0,next=0,restRounds=0;
    bool done=false,manual=false;
    double clicked=0,cx=0,cy=0,started=0,edge=0;
    double nextIdle=1450,peekExit=-1;
    Pounce::Frame peekLast{};
    static double e(double a){return Pounce::ease(a);}
    static double duration(Action a){
        switch(a){
            case Wash:return 2950; case Groom:return 2680; case Yawn:return 2260;
            case Knead:return 3400; case TailWatch:return 3300; case Tilt:return 2850;
            case Loaf:return 4200; case BackSit:return 4200; case Peek:return 2800;
            default:return 1;
        }
    }
    static double edgeDistance(const Pounce::Frame& f,double w,double h){
        return std::min({f.hotX,w-1-f.hotX,f.hotY,h-1-f.hotY});
    }
    static double edgeYaw(const Pounce::Frame& f,double w,double h){
        const double d=edgeDistance(f,w,h);
        return d==f.hotX?-PI*.5:d==w-1-f.hotX?PI*.5:d==f.hotY?PI:0.;
    }
    static double bounded(double v,double lo,double hi){
        if (hi<lo) return (hi+lo)*.5;
        return std::clamp(v,lo,hi);
    }
    void start(Action a,double now,bool demo=false){
        current=a;started=now;manual=demo;done=true;peekExit=-1;anchorReady=false;
    }
    void interrupt(){current=None;manual=false;done=false;restRounds=0;nextIdle=1450;peekExit=-1;}
    bool click(double now,double px,double py){
        if(now-clicked>320||std::hypot(px-cx,py-cy)>24)clicks=0;
        clicked=now;cx=px;cy=py;
        if(++clicks!=5)return false;
        clicks=0;return true;
    }
    void motion(double now){
        (void)now;
        if(current==Peek||current==Tilt||manual)return;
        interrupt();
    }
    bool settledPeek(double now) const {return current==Peek && peekExit<0 && now-started>=1800;}
    double eyeAlpha(double now) const{
        if(current!=Yawn)return 1;
        double t=(now-started)/duration(Yawn);
        return 1-e(t/.12)*e((1-t)/.16);
    }
    void animate(Pounce::Frame& f,double now,double idle,double w,double h){
        // The edge is a persistent state, not a one-shot idle clip.
        if(current==None && !manual){
            if(edgeDistance(f,w,h)<=5 && idle>=420){
                edge=edgeYaw(f,w,h);
                start(Peek,now);
            }else if(!done && idle>=nextIdle && idle<20000){
                static constexpr Action sequence[]={Wash,Groom,Yawn,Knead,TailWatch,Tilt,Loaf,BackSit};
                start(sequence[next],now);next=(next+1)%8;
                ++restRounds;
            }
        }
        if(current==None)return;
        const double elapsed=std::max(0.,now-started);
        if(current==Peek){
            if(manual && elapsed<350)edge=edgeYaw(f,w,h);
            const bool nearEdge=edgeDistance(f,w,h)<=12;
            if((!manual && !nearEdge) || (manual && elapsed>=duration(Peek))){
                if(peekExit<0)peekExit=now;
                double t=e((now-peekExit)/280.);
                f.pose=CatPose::lerp(peekLast.pose,f.pose,t);
                f.x=peekLast.x+(f.x-peekLast.x)*t;
                f.y=peekLast.y+(f.y-peekLast.y)*t;
                if(t>=1)interrupt();
                return;
            }
            if(peekExit>=0){peekExit=-1;started=now;}
            if(!manual && nearEdge){
                const double d=edgeDistance(f,w,h);
                // Change edge only when the old one is no longer close.
                const double old=edge==-PI*.5?f.hotX:edge==PI*.5?w-1-f.hotX:edge==PI?f.hotY:h-1-f.hotY;
                if(old>12 && d<=5)edge=edgeYaw(f,w,h);
            }
            const double sec=elapsed*.001;
            const double weight=e(elapsed/230.);
            auto q=CatPose::rest();
            q.root.yaw=edge;
            const double lean=.5+.5*std::sin(sec*3.6);
            q.chest.y=23;q.chest.z=15;
            q.pelvis.y=22;
            q.head.y=(edge==0?24:edge==PI?49:42)+2*lean;
            q.head.z=37+5*lean;
            q.head.pitch=.18+.10*lean;
            q.head.yaw=.25*std::sin(sec*2.4);
            q.head.roll=.09*std::sin(sec*4);
            q.eyes.lookX=std::sin(sec*2.4);
            q.earR.pitch=.13*std::sin(sec*5);
            q.legFL.z=24;q.legFR.z=22;
            q.tail.lift=.12;q.tail.side=.95;q.tail.curlSide=1.4;
            const double sc=f.scale;
            // Reserve the silhouette, including the tucked tail.
            const bool horizontal=std::fabs(edge)==PI*.5;
            const double mx=(horizontal?68:42)*sc;
            const double top=(edge==PI?96:80)*sc;
            const double bottom=(edge==0?24:27)*sc;
            double ax=bounded(f.hotX,mx,w-mx);
            double ay=bounded(f.hotY+20*sc,top,h-bottom);
            if(edge==-PI*.5)ax=bounded(mx,mx,w-mx);
            if(edge==PI*.5)ax=bounded(w-mx,mx,w-mx);
            if(edge==PI)ay=bounded(top,top,h-bottom);
            if(edge==0)ay=bounded(h-bottom,top,h-bottom);
            f.x=bounded(f.x+(ax-f.x)*weight,mx,w-mx);
            f.y=bounded(f.y+(ay-f.y)*weight,top,h-bottom);
            f.pose=CatPose::lerp(f.pose,q,weight);
            peekLast=f;
            return;
        }
        const double t=elapsed/duration(current);
        if(t>=1){
            current=None;manual=false;
            // At most one more action, then return to sleep/deep sleep.
            done=restRounds>=2;
            nextIdle=idle+6500;
            return;
        }
        if(holdingAnchor()){
            if(!anchorReady){
                const double sc=f.scale;
                holdX=bounded(f.x,76*sc,w-76*sc);holdY=bounded(f.y,101*sc,h-34*sc);
                const double dx=f.hotX-holdX,dy=(f.hotY-holdY)/CatRig::SE;
                holdYaw=(std::hypot(dx,dy)>1.)?std::atan2(dx,dy):f.pose.root.yaw;
                anchorReady=true;
            }
            f.x=holdX;f.y=holdY; // keep the paws planted while the mouse moves
        }
        double weight=e(t/.17)*e((1-t)/.18);
        double wave=std::sin(TAU*t*3);
        auto q=CatClips::instance().eval(ClipId::Sit,t);
        q.root.yaw=.42;q.head.yaw=0;q.head.roll=0;q.head.pitch=0;
        if(current==Wash){
            q.root.yaw=-.54; double phase=std::fmod(2*t,1.);
            double wipe=e((phase-.36)/.29)*e((.97-phase)/.28);
            double lick=.5+.5*std::sin(TAU*phase*5);
            q.head.y=48+7*wipe-2*lick;q.head.z=14;q.head.pitch=.47-.32*wipe;
            q.head.roll=-.25*wipe;q.head.yaw=.16;
            q.eyes.open=.17;q.mouth.open=.72*lick*(1-wipe);
            q.legFL.x=6+10*wipe;q.legFL.y=32+23*wipe+2*lick;q.legFL.z=34-7*wipe;
            q.legFL.curl=.6;q.earL.splay=wipe*.5;
        }else if(current==Groom){
            double lick=.5-.5*std::cos(TAU*t*4);
            q.root.yaw=1.42;q.chest.y=29;q.chest.x=-5;
            q.head.y=42-9*lick;q.head.z=-3-7*lick;q.head.x=-15;
            q.head.yaw=-2.32;q.head.pitch=.65+.33*lick;q.head.roll=-.24;
            q.eyes.open=.13;q.mouth.open=.82*lick;q.tail.curlSide+=wave*.18;
        }else if(current==Yawn){
            double open=e((t-.13)/.29)*e((.77-t)/.26);
            q.head.pitch=-.63*open;q.head.y+=5*open;
            q.mouth.open=open;q.eyes.open=1-.99*e((t-.06)/.2)*e((.85-t)/.15);
            double flick=.48*std::sin(42*t)*e((t-.67)/.07)*e((.96-t)/.10);
            q.earR.splay=flick;q.earL.pitch=-.7*flick;
        }else if(current==Knead){
            q=CatPose::rest();q.root.yaw=.55;
            const double beat=std::sin(TAU*t*5);
            q.chest.y=23+1.7*std::fabs(beat);q.pelvis.y=19;
            q.head.y=37+2*std::fabs(beat);q.head.pitch=.23;
            q.eyes.open=.36;q.eyes.happy=.52;
            q.tail.lift=.3;q.tail.side=.75;q.tail.curlSide=1.5;
            for(int i=0;i<2;i++){
                auto& paw=q.leg(i);
                const double lift=e(std::max(0.,(i?-1:1)*beat));
                paw.x=i?-10:10;paw.z=25+4*lift;paw.y=10*lift;paw.curl=.6*lift;
            }
        }else if(current==TailWatch){
            // Side-on torso, head turned back toward a tail whose tip stays
            // outside the silhouette. Its closest swing leads a single swat.
            q.root.yaw=-1.54;
            const double tuck=.5+.5*std::cos(TAU*(t-.50)*1.60);
            const double reach=e((t-.37)/.13)*e((.72-t)/.17);
            q.tail.side=.35+1.20*tuck;
            q.tail.lift=.36-.05*tuck; q.tail.curlUp=.67;
            q.tail.curlSide=.18+.16*tuck; q.tail.ground=1;
            q.head.y=45-5*tuck-2*reach;q.head.z=12-3*tuck;q.head.x=5+3*tuck;
            q.head.yaw=2.10+.20*tuck;q.head.pitch=.16+.23*tuck;q.head.roll=.07+.08*tuck;
            q.eyes.lookX=.45;q.eyes.lookY=.18*tuck;
            q.legFL.x=9+21*reach;q.legFL.z=17-23*reach;
            q.legFL.y=18*reach;q.legFL.curl=.44*reach;
        }else if(current==Tilt){
            // Positive local z projects down on the screen.
            const double yaw=std::atan2(f.hotX-f.x,(f.hotY-f.y)/CatRig::SE);
            const double tilt=std::sin(TAU*t*1.6);
            const double turn=CatPose::wrap(yaw-holdYaw);
            q.root.yaw=holdYaw+.30*turn;
            q.head.yaw=std::clamp(.70*turn,-1.18,1.18)+.09*tilt;
            q.head.roll=.42*tilt;q.head.pitch=-.12;
            q.eyes.open=.97;q.eyes.lookX=.3*tilt;
            q.earL.splay=.18*std::max(0.,tilt);q.earR.splay=.18*std::max(0.,-tilt);
        }else if(current==Loaf){
            q=CatPose::rest();q.root.yaw=.40;
            const double breath=.6+.6*std::sin(TAU*t*1.7);
            q.pelvis.y=13+breath;q.chest.y=17+breath;
            q.head.y=37+breath;q.head.z=14;q.head.pitch=.05;
            q.legFL={5,0,8,1};q.legFR={-5,0,8,1};
            q.legBL={12,0,-10,.7};q.legBR={-12,0,-10,.7};
            q.tail.lift=-.08;q.tail.side=1.22;q.tail.curlSide=2.0;
            q.eyes.open=.16+.10*(.5+.5*wave);q.eyes.happy=.36;
        }else if(current==BackSit){
            q.root.yaw=PI;q.head.yaw=.12*wave;
            // Two brief swishes with genuinely still intervals between them.
            const double f1=e((t-.18)/.06)*e((.43-t)/.06);
            const double f2=e((t-.51)/.06)*e((.74-t)/.06);
            const double phase1=TAU*(t-.18)/.25*1.2;
            const double phase2=TAU*(t-.51)/.23*1.2;
            const double swish=f1*std::sin(phase1)+f2*std::sin(phase2);
            const double tip=f1*std::sin(phase1+.4)+f2*std::sin(phase2+.4);
            q.tail.side=1.8+.65*swish;
            q.tail.curlSide=-1.7+.60*tip;
            q.tail.lift=.12+.12*std::fabs(swish);
            q.earR.splay=.11*wave;q.earL.pitch=-.08*wave;
        }
        f.pose=CatPose::lerp(f.pose,q,weight);
    }
};
}
