#pragma once
#include "hole.h"
#include <memory>
namespace cat {
struct SceneRenderer {
    std::unique_ptr<Canvas2D> group;
    void release(){group.reset();}
    void draw(Canvas2D& ctx,CatRig& rig,const Pounce::Frame& frame,const CatRig::DrawOpts& opt,const HoleTrip& hole,double now){
        if(!hole.busy()){rig.draw(ctx,frame.pose,opt);return;}
        hole.drawPortal(ctx,now,false);
        if(hole.phase==HoleTrip::Sinking){
            if(!group)group=std::make_unique<Canvas2D>();
            ctx.groupAboveLip(*group,hole.catAlpha(),hole.holeX,hole.holeY,
                22.5*hole.entry.scale,9.1*hole.entry.scale,[&](Canvas2D& c){rig.draw(c,frame.pose,opt);});
        }else{
            if(group)release();
            if(hole.catVisible())rig.draw(ctx,frame.pose,opt);
        }
        hole.drawPortal(ctx,now,true);
    }
};
}
