#include "cat_controller.h"
#include <cstdio>
using namespace cat;
static double phase(double t,double a,double b){return std::clamp((t-a)/(b-a),0.,1.);}
int main(){
    constexpr int w=650,h=214,hz=120;
    Canvas2D c;c.resize(w,h);CatRig rig;
    const double sc=.91;
    CatController ctrl(93,151,sc,false);ctrl.setBounds(w,h);
    ctrl.pointerMove(93,151,0.);
    double oldX=93,oldY=151;
    for(int i=0;i<4*hz;i++){
        const double t=i/double(hz);
        const double x=93+490*phase(t,.35,.76)-445*phase(t,1.77,2.15);
        const double y=151+15*phase(t,.35,.76)-17*phase(t,1.77,2.15);
        if(x!=oldX||y!=oldY){ctrl.pointerMove(x,y,t*1000.);oldX=x;oldY=y;}
        auto f=ctrl.update(1./hz,t*1000.);
        if(i%4!=0)continue;
        c.resetState();c.clear();
        std::fill_n(c.pixels(),w*h,0xFF28323Eu);
        // The pointer alone moves identically in all three recordings.
        c.setFillStyle(RGBA::fromHex(0xA6E3A1));c.beginPath();c.arc(x,y,4.5,0.,TAU);c.fill();
        CatRig::DrawOpts o;o.x=f.x;o.y=f.y;o.scale=f.scale;o.coat=CatCoat::Calico;
        rig.draw(c,f.pose,o);
        fwrite(c.pixels(),4,w*h,stdout);
    }
}
