#include "cat_controller.h"
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <cstring>
using namespace cat;
struct Pt {double x,y;};
static Pt path(int k,double t){
    auto u=[](double t,double a,double b){return std::clamp((t-a)/(b-a),0.,1.);};
    switch(k){
    case 0: return {230.+18*u(t,.25,1.6),340.+6*u(t,.3,1.6)}; // tiny movement
    case 1: return {230.+390*u(t,.2,3.4),340.+120*u(t,.3,3.4)}; // slow diagonal
    case 2: return {230.+1180*u(t,.4,1.12),340.+220*u(t,.4,1.12)}; // rapid continuous sweep
    case 3: return {t<.9?230.:1670.,340.}; // abrupt jump after inactivity
    case 4: return {t<5.5?230.:1470.,t<5.5?340.:780.}; // wake after true idle
    default:return {230.+50*u(t,.25,.6)+1000*u(t,1.2,2.05),340.+300*u(t,1.2,2.05)}; // near then far
    }
}
static uint64_t hashPose(const CatPose& p){
    double data[CatPose::TOTAL_FIELDS];p.packAll(data);
    uint64_t h=1469598103934665603ULL;
    for(double v:data){uint64_t n;std::memcpy(&n,&v,sizeof(n));h^=n;h*=1099511628211ULL;}
    return h;
}
int main(){
    unsigned frames=0;
    for(int k=0;k<6;k++)for(int hz:{30,60,144})for(double sc:{.55,.78,1.16}){
        CatController c(230,340,sc,false);c.setBounds(2400,1200);
        Pt prev=path(k,0.);c.pointerMove(prev.x,prev.y,0.);
        CatController::FrameOut f{};
        for(int i=1;i<=hz*9;i++){
            double seconds=double(i)/hz;auto p=path(k,seconds);
            if(p.x!=prev.x||p.y!=prev.y)c.pointerMove(p.x,p.y,seconds*1000.);
            prev=p;f=c.update(1./hz,seconds*1000.);++frames;
#ifdef CHECK_RECOVERY
            assert(!c.recovering());
#endif
            std::printf("%d,%d,%.2f,%d,%.17g,%.17g,%.17g,%.17g,%.17g,%.17g,%s,%d,%016llx\n",
                k,hz,sc,i,f.x,f.y,p.x,p.y,f.away,f.pose.root.yaw,f.state,c.motionTier(),
                (unsigned long long)hashPose(f.pose));
        }
#ifndef ALLOW_SLOW_BASELINE
        assert(std::strcmp(f.state,"run")&&std::strcmp(f.state,"walk"));
#endif
    }
    std::fprintf(stderr,"%u ordinary follow frames, six pointer paths × three rates × three sizes.\n",frames);
}
