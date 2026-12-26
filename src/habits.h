#pragma once
#include "pounce.h"
#include "edge_peek.h"
namespace cat {
struct Habits {
    enum Action {None,Wash,Groom,Yawn,Peek,Knead,TailWatch,Tilt,Loaf,BackSit};
    Action current=None;
    bool anchorReady=false;
    double holdX=0,holdY=0,holdYaw=0;
    CatPose holdEntry{};
    bool holdingAnchor() const{return current!=None && current!=Peek && (manual||current==Tilt);}
    int clicks=0,next=0,restRounds=0;
    bool done=false,manual=false;
    double clicked=0,cx=0,cy=0,started=0;
    double nextIdle=1450;
    EdgePeek peek{};
    bool edgeLatched=false;
    static double e(double a){return Pounce::ease(a);}
    static double duration(Action a){
        switch(a){
            case Wash:return 2950; case Groom:return 2680; case Yawn:return 2260;
            case Knead:return 3400; case TailWatch:return 3300; case Tilt:return 2850;
            case Loaf:return 4200; case BackSit:return 4200; case Peek:return 6200;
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
        current=a;started=now;manual=demo;done=true;peek.cancel();anchorReady=false;
    }
    void interrupt(){if(current==Peek)edgeLatched=true;peek.cancel();current=None;manual=false;done=false;restRounds=0;nextIdle=1450;}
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
    bool settledPeek(double) const {return current==Peek && peek.settled();}
    bool edgeActive()const{return current==Peek&&peek.active();}
    double eyeAlpha(double now) const{
        if(current==Peek)return peek.eyeAlpha();
        if(current!=Yawn)return 1;
        double t=(now-started)/duration(Yawn);
        return 1-e(t/.12)*e((1-t)/.16);
    }
    void animate(Pounce::Frame& f,double now,double idle,double w,double h,EdgeInput outer={},const Pounce::Frame* shown=nullptr,EdgeSide previewEdge=EdgeSide::Auto){
        // On Windows the pointer is clamped to accessible desktop pixels.
        // The caller supplies topology-aware entry/hold edges in physical
        // coordinates; the default remains useful for single-screen tests.
        if(outer.entry==EdgeSide::Auto)outer.entry=OuterEdges::choose({0,0,w,h},f.hotX,f.hotY,5);
        if(outer.hold==EdgeSide::Auto)outer.hold=OuterEdges::choose({0,0,w,h},f.hotX,f.hotY,12);
        if(outer.hold==EdgeSide::None)edgeLatched=false;
        if(current==None && !manual){
            if(!edgeLatched&&outer.entry!=EdgeSide::None&&idle>=420){
                start(Peek,now);edgeLatched=true;
            }else if(!done && idle>=nextIdle && idle<20000){
                static constexpr Action sequence[]={Wash,Groom,Yawn,Knead,TailWatch,Tilt,Loaf,BackSit};
                start(sequence[next],now);next=(next+1)%8;
                ++restRounds;
            }
        }
        if(current==None)return;
        const double elapsed=std::max(0.,now-started);
        if(current==Peek){
            if(!peek.active()){
                auto edge=outer.entry;
                if(manual)edge=previewEdge==EdgeSide::Auto?OuterEdges::choose({0,0,w,h},f.hotX,f.hotY,1e30):previewEdge;
                if(edge==EdgeSide::None){current=None;manual=false;return;}
                auto base=shown?*shown:f;
                base.hotX=f.hotX;base.hotY=f.hotY;base.scale=f.scale;
                peek.start(base,edge,w,h,now,manual);
                if(!peek.active()){current=None;manual=false;return;}
            }
            peek.advance(f,now,outer.hold!=EdgeSide::None);
            if(!peek.active()){current=None;manual=false;done=true;nextIdle=idle+6500;}
            return;
        }
        const double t=elapsed/duration(current);
        if(t>=1){
            if(holdingAnchor()&&anchorReady){f.x=holdX;f.y=holdY;f.pose=CatPose::rest();f.pose.root.yaw=holdYaw;f.grip={};}
            current=None;manual=false;
            // At most one more action, then return to sleep/deep sleep.
            done=restRounds>=2;
            nextIdle=idle+6500;
            return;
        }
        if(holdingAnchor()){
            if(!anchorReady){
                const double sc=f.scale;
                // Use the actually displayed anchor, including a cross-screen
                // pursuit interrupted by a manual action.
                holdX=shown?shown->x:f.x;holdY=shown?shown->y:f.y;
                const double dx=f.hotX-holdX,dy=(f.hotY-holdY)/CatRig::SE;
                holdYaw=(std::hypot(dx,dy)>1.)?std::atan2(dx,dy):f.pose.root.yaw;
                holdEntry=shown?shown->pose:f.pose;anchorReady=true;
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
        if(holdingAnchor()){
            auto idlePose=CatPose::rest();idlePose.root.yaw=holdYaw;
            f.pose=CatPose::lerp(holdEntry,idlePose,e(elapsed/350.));
        }
        f.pose=CatPose::lerp(f.pose,q,weight);
    }
};
}
