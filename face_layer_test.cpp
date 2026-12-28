// Build: c++ -std=c++20 -O2 -Isrc face_layer_test.cpp -o face_layer_test
// The same test can characterize 11.2 with -DLEGACY_DECALS.
#include "window_poses.h"
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cmath>
#include <algorithm>
#include <memory>
#include <cstring>
#include <fstream>
#include <iterator>
using namespace cat;
int main(int argc,char** argv){
 constexpr int W=280,H=240,N=W*H;auto r=std::make_unique<CatRig>();Canvas2D cv;cv.resize(W,H);
 auto render=[&](const CatPose& p,const CatRig::DrawOpts& o){cv.resetState();cv.clear();r->draw(cv,p,o);return std::vector<uint32_t>(cv.pixels(),cv.pixels()+N);};
 static constexpr ClipId clips[]={ClipId::Sit,ClipId::Walk,ClipId::Run,ClipId::Sleep,ClipId::PawLeft,ClipId::LieDown,ClipId::SpinFall,ClipId::Loading};
 int changed=0,frames=0,air=0,eye=0; uint64_t deltas=0; unsigned long long closedDigest=14695981039346656037ULL;
 for(int skin=0;skin<=1;skin++){
  if(skin){if(argc<2)return 10;std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t> b((std::istreambuf_iterator<char>(f)),{});if(!photoCoat().decode(b.data(),b.size()))return 11;}
  for(int i=0;i<72;i++){CatPose p=CatClips::instance().eval(clips[(i/3)%8],.10+(i%9)*.09);
   CatRig::DrawOpts o;o.x=W*.50;o.y=H*.76;o.scale=.95+(i%3)*.28;o.coat=CatCoat((i/8)%3);
   p.root.yaw=((i%5)-2)*.64;if(i%7==0)p.eyes.open=0;
   if(i>=54){Pounce::Frame start{};start.pose=CatPose::rest();start.x=200;start.y=160;start.scale=o.scale;
    WindowReaction rr;rr.start(ReactionKind::Hiss,start,0,390,160,520,380);double t=380+(i%9)*64;
    rr.animate(start,t);rr.style(o,t);p=start.pose;}
   p.mouth.open=0;auto a=render(p,o);
   for(auto v:a)closedDigest=(closedDigest^v)*1099511628211ULL;
   p.mouth.open=1.1;auto b=render(p,o);bool different=false;
   for(int k=0;k<N;k++)if(a[k]!=b[k]){different=true;++deltas;}
   changed+=different;frames++;
   if(i>=54&&o.hiss>.04){CatRig::DrawOpts f=o;f.hiss=0;auto noAir=render(p,f);if(noAir!=b)air++;}
   if(i%9==0){p.eyes.open=1;p.eyes.happy=0;auto e=render(p,o);p.eyes.open=0;auto z=render(p,o);if(z!=e)eye++;}
  }
 }
 std::printf("posed pairs %d; mouth.open=0/1.1 changed %d pairs / %llu pixels; closed-mouth control %016llx; visible hiss-air contrasts %d; open/blink contrasts %d\n",frames,changed,(unsigned long long)deltas,closedDigest,air,eye);
 #ifdef LEGACY_DECALS
 return !(changed>0 && air>0 && eye>0);
 #else
 return !(changed==0 && deltas==0 && air>0 && eye>0);
 #endif
}
