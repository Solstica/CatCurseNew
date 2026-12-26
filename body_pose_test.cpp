#include "window_poses.h"
#include <cstdio>
int main(){
    using namespace cat;
    for(auto kind:{ReactionKind::Hiss,ReactionKind::Confused,ReactionKind::Curious})
    for(double scale:{.55,.78,1.16,2.2})
    for(int direction:{-1,1}){
        Pounce::Frame f;f.x=235;f.y=190;f.hotX=290;f.hotY=210;f.scale=scale;f.pose.root.yaw=.65;
        WindowReaction a;a.start(kind,f,0,235+direction*120.,160,470,360);
        for(double t=0;t<=WindowReaction::duration(kind)+40;t+=40.){
            auto p=f;bool alive=a.animate(p,t);
            printf("%d %.17g %.17g %.17g %.17g %.17g %.17g %.17g ",alive,p.x,p.y,p.hotX,p.hotY,p.scale,p.away,a.puff);
            double v[CatPose::TOTAL_FIELDS];p.pose.packAll(v);
            for(int j=0;j<CatPose::TOTAL_FIELDS;j++){
                if(kind==ReactionKind::Hiss && ((j>=19 && j<=25)||(j>=49&&j<=55)))continue;
                printf("%.17g ",v[j]);
            }
            puts("");
        }
    }
}
