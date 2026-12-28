// Offline photo workshop preview. Build from the same src/ used by the desktop app.
// No DOM, network, clock or randomness. Draws the actual software renderer, not a sprite overlay.
#include "window_poses.h"
#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
using namespace cat;
namespace {
constexpr int W=280,H=217;
std::array<uint8_t,PhotoCoat::Bytes> skinBuffer{};
std::array<uint8_t,W*H*4> output{};
struct Preview { CatRig rig; Canvas2D canvas; Preview(){canvas.resize(W,H);} };
Preview& state(){static Preview v;return v;}
}
extern "C" {
uint8_t* skin_buffer(){return skinBuffer.data();}
int set_skin(int active){if(!active){photoCoat().clear(); return 1;}return photoCoat().decode(skinBuffer.data(),skinBuffer.size());}
uint8_t* draw_frame(int k){
    if(k<0||k>18)return nullptr;
    auto& s=state();auto& c=s.canvas;c.resetState();c.clear();std::fill_n(c.pixels(),W*H,uint32_t(0xff283c38));
    CatRig::DrawOpts o;o.x=W*.5;o.y=H*.845;o.scale=1.85;o.coat=CatCoat::Calico;
    CatPose p=CatClips::instance().eval(ClipId::Sit,.11);p.root.yaw=0;p.head.yaw=0;p.eyes.open=1;p.eyes.happy=0;
    if(k==1){p.head.roll=.40;p.head.yaw=-.14;}
    else if(k==2){p.eyes.open=0;p.eyes.happy=.85;}
    else if(k==3){p.root.yaw=PI;}
    else if(k>=4 && k<12){p=CatClips::instance().eval(ClipId::Walk,double(k-4)/8.);p.root.yaw=.82;}
    else if(k>=12){
        Pounce::Frame f{};f.pose=CatPose::rest();f.scale=1;f.x=250;f.y=260;
        WindowReaction rr;rr.start(ReactionKind::Hiss,f,0,490,150,550,420);
        const double ts[7]={80,235,415,640,870,1100,1410};const double t=ts[k-12];rr.animate(f,t);rr.style(o,t);p=f.pose;o.x+=(f.x-250)*o.scale;o.y+=(f.y-260)*o.scale;
    }
    s.rig.draw(c,p,o);
    for(int i=0;i<W*H;++i){const auto q=c.pixels()[i];output[4*i]=q>>16;output[4*i+1]=q>>8;output[4*i+2]=q;output[4*i+3]=q>>24;}
    return output.data();
}
}
#ifdef PREVIEW_CLI
#include <cstdio>
int main(int argc,char** argv){
    if(argc>1){FILE* f=fopen(argv[1],"rb");if(!f)return 2;size_t got=fread(skin_buffer(),1,PhotoCoat::Bytes,f);fclose(f);if(got!=PhotoCoat::Bytes||!set_skin(1))return 3;}
    for(int k=0;k<19;++k)fwrite(draw_frame(k),1,W*H*4,stdout);return 0;
}
#endif
