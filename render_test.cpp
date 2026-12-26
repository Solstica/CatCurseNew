#include "cat_controller.h"
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <new>
static size_t calls=0;
void* operator new(size_t n){++calls;if(auto p=malloc(n?n:1))return p;throw std::bad_alloc();}
void operator delete(void*p) noexcept{free(p);}
void operator delete(void*p,size_t) noexcept{free(p);}
int main(){
using namespace cat;
CatRig rig; Canvas2D ctx; CatRig::DrawOpts o;
for(int coat=0;coat<3;++coat){
o.coat=CatCoat(coat);double ms=0;size_t alloc=0;
for(int n:{240,360,480}){
ctx.resize(n,n);
for(int j=0;j<180;++j){
#ifdef TEST_WAKE
if(j%41==40)rig.releaseGrid();
#endif
auto pose=CatClips::instance().eval(ClipId(j%16),(j/16)*0.083);
ctx.resetState();ctx.clear();ctx.scale(n/240.,n/240.);o.scale=0.78;o.x=120+j%5*0.1;o.y=152;
auto t=std::chrono::steady_clock::now();size_t c=calls;
rig.draw(ctx,pose,o);
if(j>=20){alloc+=calls-c;ms+=std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-t).count();}
fwrite(ctx.pixels(),4,n*n,stdout);
}}
fprintf(stderr,"%d %.4f ms %.2f new/frame\n",coat,ms/480,alloc/480.);
}}
