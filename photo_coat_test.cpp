#include "window_poses.h"
#include <vector>
#include <memory>
#include <cstdio>
#include <cstring>
#include <numeric>
#include <cassert>
#include <cstdlib>
#include <chrono>
#include <algorithm>
#include <fstream>
#include <iterator>
using namespace cat;
static constexpr int W=318,H=276;
int main(int argc,char** argv) {
  const bool rawFrames=std::getenv("CAT_QA_BGRA")!=nullptr, alphaFrames=std::getenv("CAT_QA_ALPHA")!=nullptr;
  int mode=argc>1?std::atoi(argv[1]):0; const bool pal=mode!=0;
  std::unique_ptr<CatRig> rig(new CatRig);Canvas2D c;c.resize(W,H);
#ifndef BASE
  if(mode){
    std::vector<uint8_t> p(PhotoCoat::Bytes);memcpy(p.data(),"CATUV101",8);
    p[8]=128;p[9]=1;p[10]=0;p[11]=1;p[12]=250;p[13]=34;p[14]=118;p[15]=46;p[16]=202;p[17]=51;
    for(int y=0;y<256;++y)for(int x=0;x<384;++x){int i=32+3*(y*384+x),tile=y/128*3+x/128;
        int u=x%128,v=y%128,zig=int(7*sin(v*.07));bool k=((u+128+zig)/13)%3==0;
        p[i]=k?32:186;p[i+1]=k?39:157-7*tile;p[i+2]=k?57:113+7*tile;
    }
    if(mode>=3&&argc>2){
        std::ifstream f(argv[2],std::ifstream::binary); p.assign(std::istreambuf_iterator<char>(f),{});
    }
    auto& m=photoCoat();if(!m.decode(p.data(),p.size()))return 2;
    auto before=m.sample(0,.6,.58);
    if(m.decode(p.data(),p.size()-1)||m.decode(nullptr,0))return 3;
    p[2]^=1; if(m.decode(p.data(),p.size()))return 4;p[2]^=1;
    p[11]^=1;if(m.decode(p.data(),p.size()))return 5;p[11]^=1;
    p[18]=1;if(m.decode(p.data(),p.size()))return 6;p[18]=0;
    if(before!=m.sample(0,.6,.58)||!m.active())return 7;
    if(mode==2){m.clear();if(m.active())return 8;}
  }
#endif
  std::vector<double> size1,times; long long opaque=0;double frontEyeMeanX[2]{};int frontEyeN[2]{};
  static const ClipId clips[]={ClipId::Sit,ClipId::Walk,ClipId::Run,ClipId::Sleep,ClipId::PawLeft,
        ClipId::LieDown,ClipId::SpinFall,ClipId::Loading,ClipId::Idle,ClipId::Purr360,ClipId::PawBoth};
  for(int k=0;k<240;++k){
      CatRig::DrawOpts o;o.x=W*.5;o.y=H*.77;o.scale=std::array<double,4>{.78,1.,1.56,3.25}[(k/5)%4];
      o.coat=CatCoat((k/12)%3); CatPose p=CatClips::instance().eval(clips[(k/6)%11],.08+(k%6)/8.);
      p.root.yaw=((k%11)-5)*.61;
      if(k<4){p=CatClips::instance().eval(ClipId::Sit,.11);p.root.yaw=0;p.head.yaw=0;p.eyes.open=1;p.eyes.happy=0;o.scale=1.56;
          if(k==1)p.root.yaw=PI;if(k==2)p.eyes.open=0;if(k==3)p.head.roll=.29;}
      if(k>167){Pounce::Frame f{};f.pose=CatPose::rest();f.x=260;f.y=290;f.scale=1;
          WindowReaction rr;rr.start((k%2)?ReactionKind::Hiss:ReactionKind::Confused,f,0,490,160,560,420);
          double t=27+(k%20)*71.;rr.animate(f,t);rr.style(o,t);p=f.pose;
      }
      c.resetState();c.clear();auto st=std::chrono::steady_clock::now();rig->draw(c,p,o);
      double ms=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-st).count();
      times.push_back(ms);if(o.scale>=.7&&o.scale<1.7)size1.push_back(ms);
      uint64_t digest=14695981039346656037ull,alpha=14695981039346656037ull;
      uint32_t *im=c.pixels();
      for(int i=0;i<W*H;++i){digest=(digest^im[i])*1099511628211ull;alpha=(alpha^(im[i]>>24))*1099511628211ull;opaque+=im[i]>>24==255;}
      if(rawFrames){fwrite(im,4,W*H,stdout);}else if(alphaFrames){for(int i=0;i<W*H;++i)putchar(im[i]>>24);}else printf("%03d %016llx %016llx\n",k,(unsigned long long)digest,(unsigned long long)alpha);
      if(mode==3&&argc>3&&k<6){std::string path=std::string(argv[3])+"-"+std::to_string(k)+".bgra";std::ofstream out(path,std::ios::binary);out.write((const char*)c.pixels(),W*H*4);}
  }
  std::sort(size1.begin(),size1.end());fprintf(stderr,"Typical scale .70–1.69: n=%zu, median %.3f ms, p95 %.3f ms. ",size1.size(),size1[size1.size()/2],size1[size1.size()*95/100]);
  std::sort(times.begin(),times.end());fprintf(stderr,"240 poses. Median %.3f ms, p95 %.3f ms; grid/scratch %llu bytes; opaque %lld.\n",times[120],times[227],rig->storage(),opaque);
}
