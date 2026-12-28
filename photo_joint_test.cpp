#include "window_poses.h"
#include <cstdio>
#include <fstream>
#include <vector>
#include <iterator>
#include <cstdlib>
#include <algorithm>
using namespace cat;
int main(int argc,char**argv){
 if(argc<2)return 1;
 std::ifstream f(argv[1],std::ios::binary);std::vector<uint8_t> b(std::istreambuf_iterator<char>(f),{});
 if(!photoCoat().decode(b.data(),b.size()))return 2;
 int mode=argc>=3?atoi(argv[2]):0;
 const int w=272,h=220;CatRig rig;Canvas2D cv;cv.resize(w,h);
 if(mode==3)for(size_t i=32;i<b.size();++i)b[i]=100; // no material contrast
 if(mode==3&&!photoCoat().decode(b.data(),b.size()))return 5;
 for(int i=0;i<72;i++){
   cv.resetState();cv.clear();
   CatPose p=CatClips::instance().eval(i<36?ClipId::Walk:ClipId::Sit,(i%18)/18.);
   p.root.yaw=(i%36)*PI/18; p.head.yaw=0.08*(i%7)-.12;
   p.eyes.open=1;p.eyes.happy=0;
   CatRig::DrawOpts o;o.scale=1.56;o.x=w*.50;o.y=h*.83;o.coat=CatCoat::Calico;o.rim=(mode!=1);o.shadow=false;
   if(mode==2)o.rim=false;
   rig.draw(cv,p,o);
   fwrite(cv.pixels(),4,w*h,stdout);
 }
}
