#include "scene_render.h"
#include "habits.h"
#include "surface.h"
#include <cassert>
#include <cstdio>
using namespace cat;
struct Target{
    int n{};Canvas2D c;
    void ensureSize(int w,int h){if(n!=w){n=w;c.resize(w,h);}}
    auto bits(){return c.pixels();} auto& canvas(){return c;}
};
void rect(Canvas2D& c,double x,double y,double w,double h,RGBA col){
    c.setFillStyle(col);c.beginPath();c.moveTo(x,y);c.lineTo(x+w,y);c.lineTo(x+w,y+h);c.lineTo(x,y+h);c.closePath();c.fill();
}
int main(){
    Canvas2D floor,sub;
    floor.resize(52,48);floor.clear();rect(floor,0,0,52,48,RGBA::fromHex(0x0000ff));
    floor.groupAboveLip(sub,.5,26,26,10,6,[&](auto& target){rect(target,0,0,52,48,RGBA::fromHex(0xff0000));});
    assert(floor.pixels()[28*52+26]==0xff80007fu); // over blue, including inside ellipse
    assert(floor.pixels()[34*52+26]==0xff0000ffu); // below its near rim
    assert(floor.pixels()[28*52+3]==0xff0000ffu);  // outside the opening
    Habits habits;habits.start(Habits::Tilt,0,true);Pounce::Frame base;
    base.x=200;base.y=180;base.hotX=242;base.hotY=180;base.scale=.78;
    auto a=base;habits.animate(a,650,0,600,440);habits.motion(800);
    auto b=base;b.x=310;b.y=260;b.hotX=145;b.hotY=180;habits.animate(b,820,0,600,440);
    assert(habits.current==Habits::Tilt&&std::hypot(b.x-a.x,b.y-a.y)<.01);
    assert(std::abs(CatPose::wrap(b.pose.head.yaw-a.pose.head.yaw))>.5);
    unsigned checked=0,partials=0,hidden=0,airborne=0,releases=0;
    for(int size:{55,78,116})for(double dpi:{1.,1.5}){
        const double sc=size/100.;const int dim=size==55?200:size==78?240:300;
        const int anchorY=size==55?127:size==78?152:190,logical=int(std::lround(dim*dpi));
        Target target;SpriteSurface surface;surface.configure(logical);
        Canvas2D full;full.resize(logical,logical);SceneRenderer ref,actual;CatRig rf,rt;
        HoleTrip trip;trip.seed(716);
        base.x=260;base.y=192;base.hotX=280;base.hotY=217;base.scale=sc;
        assert(trip.start(base,0,640,480));
        for(int j=0;j<104;++j){
            double t=j*1000./30;auto f=base;
            f.hotX=310+50*std::sin(t*.004);f.hotY=240+15*std::cos(t*.004);
            trip.animate(f,t,1./30,640,480);
            int l=std::lround((std::round(f.x)-dim/2)*dpi),top=std::lround((std::round(f.y)-anchorY)*dpi);
            CatRig::DrawOpts o;o.x=f.x;o.y=f.y;o.scale=f.scale;o.coat=CatCoat::Calico;
            auto go=[&](Canvas2D& c,CatRig& rig,SceneRenderer& scene){
                c.save();c.scale(dpi,dpi);c.translate(-l/dpi,-top/dpi);
                scene.draw(c,rig,f,o,trip,t);c.restore();
            };
            full.resetState();full.clear();go(full,rf,ref);
            assert(surface.render(target,t,[&](Canvas2D& c){go(c,rt,actual);}));
            for(int y=0;y<logical;++y)for(int x=0;x<logical;++x){
                int xx=x-surface.offset,yy=y-surface.offset;
                uint32_t v=(unsigned(xx)<unsigned(target.n)&&unsigned(yy)<unsigned(target.n))?target.bits()[yy*target.n+xx]:0;
                assert(v==full.pixels()[y*logical+x]);
            }
            ++checked;
            if(trip.phase==HoleTrip::Sinking&&trip.catAlpha()>.01&&trip.catAlpha()<.99)++partials;
            if(trip.phase==HoleTrip::Hidden){++hidden;assert(!ref.group&&!actual.group);}
            if(trip.phase==HoleTrip::Falling)++airborne;
            if(!trip.busy()){++releases;break;}
        }
    }
    assert(partials>=12&&hidden>=12&&airborne>=30&&releases==6);
    printf("scene: %u full-vs-cropped frames pixel-identical; %u partially sunk, %u hidden, %u in flight; compositor + fixed paws passed\n",checked,partials,hidden,airborne);
}

