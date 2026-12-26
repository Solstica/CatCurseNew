#include "window_poses.h"
#include "return_follow.h"
#include <cstdio>
#include <cstring>
using namespace cat;
static void background(Canvas2D& c){c.resetState();c.clear();std::fill_n(c.pixels(),c.width()*c.height(),0xff314453u);}
static void cursor(Canvas2D& c,double x,double y){c.setFillStyle(RGBA::fromHex(0xA6E3A1));c.beginPath();c.arc(x,y,4.5,0.,TAU);c.fill();}
int main(int argc,char**argv){
  const bool charge=argc>1&&std::strcmp(argv[1],"pounce")==0;
  constexpr int w=680,h=380;
  Canvas2D c;c.resize(w,h);CatRig rig;Pounce::Frame f;f.x=110;f.y=270;f.scale=1.28;f.hotX=155;f.hotY=275;f.pose.root.yaw=1.2;
  auto old=f;WindowReaction q;Pounce p;ReturnFollow r;
  if(charge){p.last=f;p.down(f.hotX,f.hotY,-900);p.move(370,260,-800);p.up(370,260,0);}
  else q.start(ReactionKind::Hiss,f,0,180,200,w,h);
  bool started=false;const int n=charge?98:130;
  for(int i=0;i<n;i++){
    double t=i*1000./24.;
    const double move=Pounce::ease((t-350.)/500.);
    const double shift=Pounce::ease((t-(charge?1300:3000))/550.);
    f.hotX=155+(595-155)*move-135*shift;f.hotY=275+12*move-65*shift;
    CatRig::DrawOpts o;o.coat=CatCoat::Calico;
    bool done=false;
    if(charge&&p.busy()){
        const double hx=f.hotX,hy=f.hotY;f=p.frame(t,1./24.);f.hotX=hx;f.hotY=hy;done=!p.busy();
    }else if(!charge&&q.active()){done=!q.animate(f,t);q.style(o,t);}
    else if(r.active)r.animate(f,t,1./24.,w,h);
    if(done&&!started){r.start(f,t);started=true;}
    background(c);o.x=f.x;o.y=f.y;o.scale=f.scale;
    rig.draw(c,f.pose,o);cursor(c,f.hotX,f.hotY);
    fwrite(c.pixels(),4,w*h,stdout);
  }
}
