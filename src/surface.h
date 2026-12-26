#pragma once
#include <algorithm>
namespace cat {
// Logical drawing coordinates stay fixed even when the physical DIB changes.
struct SpriteSurface {
    int logical=0, small=0, side=0, offset=0;
    double retryAt=0;
    unsigned fallbacks=0;
    void configure(int n){
        logical=n;
        small=std::min(n,((n*3/5+15)/16)*16);
        side=small; retryAt=0;
    }
    template<class Target,class Draw>
    bool render(Target& target,double now,Draw draw){
        if(now>=retryAt)side=small;
        for(int attempt=0;attempt<2;++attempt){
            target.ensureSize(side,side);
            if(!target.bits())return false;
            offset=(logical-side)/2;
            auto& ctx=target.canvas();
            ctx.viewport(logical,logical,offset,offset);
            ctx.resetState();ctx.clear();
            draw(ctx);
            if(!ctx.overflow())return true;
            if(side==logical)return false;
            // Discard the partial frame before presenting. Avoid resize churn on long effects.
            ++fallbacks;side=logical;retryAt=now+2000.;
        }
        return false;
    }
};
}
