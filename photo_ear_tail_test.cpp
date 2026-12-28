#include "window_poses.h"
#include <iostream>
#include <fstream>
#include <iterator>
#include <cstdio>
#include <memory>
using namespace cat;
int main(int argc,char**argv){if(argc<4)return 1;
 std::ifstream f(argv[1],std::ios::binary);std::vector<unsigned char> b(std::istreambuf_iterator<char>(f),{});
 const bool textured=atoi(argv[2]),rim=atoi(argv[3]);const bool flat=argc>4&&atoi(argv[4]);
 if(textured){if(flat)for(size_t i=32;i<b.size();i+=3){b[i]=145;b[i+1]=125;b[i+2]=106;}if(!photoCoat().decode(b.data(),b.size()))return 2;}
 const int W=270,H=208,count=48;Canvas2D cv;cv.resize(W,H);auto rig=std::make_unique<CatRig>();
 for(int i=0;i<count;i++){cv.resetState();cv.clear();CatPose p=CatClips::instance().eval(ClipId::Walk,(i%12)/12.);
  double t=i/double(count),angle=.5-.5*std::cos(t*TAU);p.root.yaw=angle*3.24-.15;
  p.head.yaw=.12*std::sin(t*TAU*2);p.eyes.open=1.;p.eyes.happy=0;
  if(i==5||i==6)p.eyes.open=.05;
  CatRig::DrawOpts o;o.coat=CatCoat::Calico;o.x=W*.49;o.y=H*.78;o.scale=1.64;o.rim=rim;rig->draw(cv,p,o);
  fwrite(cv.pixels(),4,W*H,stdout);
 }
}
