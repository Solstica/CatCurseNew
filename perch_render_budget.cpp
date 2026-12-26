// CPU-only offscreen renderer benchmark; no compositor, mouse hook or Win32 timings.
#include "perch.h"
#include "surface.h"
#include <cstdio>
#include <ctime>
#include <vector>
using namespace cat;
struct T{
    Canvas2D c;RasterScratch scratch;std::vector<uint32_t> data;int n=0;
    T(){c.setScratch(&scratch);}
    void ensureSize(int w,int){if(n!=w){n=w;data.resize(w*w);c.resize(w,w,data.data());}}
    auto bits(){return data.data();} auto& canvas(){return c;}
};
int main(){
    for(int size:{55,78,116})for(double dpi:{1.,1.5,2.}){
        T target;CatRig rig;SpriteSurface surface;
        int logical=size==55?200:size==78?240:300,ay=size==55?127:size==78?152:190;
        surface.configure(std::lround(logical*dpi));
        std::vector<double> times,cold,warm;int count=0,failed=0;
        double tick=0;
        auto sample=[&](Pounce::Frame f){
            auto begin=std::clock();
            const double ax=logical*.5;
            double lx=std::lround((std::round(f.x)-ax)*dpi)/dpi,ly=std::lround((std::round(f.y)-ay)*dpi)/dpi;
            if(!surface.render(target,tick,[&](auto& c){
                c.save();c.scale(dpi,dpi);c.translate(-lx,-ly);CatRig::DrawOpts o;
                o.x=f.x;o.y=f.y;o.scale=f.scale;o.coat=CatCoat::Calico;
                rig.draw(c,f.pose,o);c.restore();
            }))++failed;
            return 1000.*(std::clock()-begin)/CLOCKS_PER_SEC;
        };
        for(int round=0;round<5;round++){
            double t=0;Perch p;Pounce::Frame f;f.x=80;f.y=180;f.scale=size*.01;
            p.visit(0,f.x,f.y,1300,572);
            for(int j=0;j<84;j++){
                if(j==40)p.leave(t);
                f.x=80;f.y=180;p.animate(f,t,1./60.);tick+=1000./60.;
                auto dt=sample(f);
                if(round>=1&&p.active)times.push_back(dt);
                t+=1000./60.;
                ++count;
            }
        }
        for(int i=0;i<15;i++){
            Pounce::Frame f;f.x=980;f.y=470;f.scale=size*.01;
            f.pose=CatClips::instance().eval(ClipId::Sit,.42);
            auto w1=sample(f);
            target.scratch=RasterScratch{};rig.releaseGrid();
            auto c1=sample(f);auto w2=sample(f);cold.push_back(c1);warm.push_back((w1+w2)*.5);
        }
        auto q=[](auto& a,double p){std::sort(a.begin(),a.end());return a[static_cast<std::size_t>((a.size()-1)*p)];};
        printf("size=%d dpi=%.0f%% jump_cpu_p50=%.2f p95=%.2f ms, same_pose_cold=%.2f warm=%.2f ms, full_retries=%u failures=%d frames=%d\n",size,dpi*100.,q(times,.5),q(times,.95),q(cold,.5),q(warm,.5),surface.fallbacks,failed,count);
        fflush(stdout);
        if(failed)return 1;
    }
}
