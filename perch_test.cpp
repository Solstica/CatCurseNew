#include "perch.h"
#include <cassert>
#include <cstdio>
using namespace cat;
int main(){
    double x,y;
    assert(Perch::target(200,220,640,265,0,0,800,600,1,x,y)&&y<220&&x>640);
    assert(Perch::target(0,18,250,80,0,0,800,600,1,x,y)&&y>80&&x>=60);
    assert(Perch::target(-1250,220,-930,320,-1366,0,0,768,1,x,y)&&x<0);
    assert(Perch::target(600,220,795,265,0,0,800,600,1,x,y)&&x==740&&y<220);
    assert(Perch::target(10,80,155,105,-200,0,800,600,1.5,x,y)&&x>155&&x<=710&&y>105);
    assert(!Perch::target(20,20,50,50,0,0,800,600,1,x,y));
    assert(Perch::target(150,230,193,265,0,0,800,600,1,x,y,32.)&&y<230&&x>193);
    assert(!Perch::target(0,0,800,600,0,0,800,600,1,x,y));
    Perch p;Pounce::Frame f;f.x=100;f.y=150;f.scale=1;
    p.visit(0,100,150,400,210);
    p.animate(f,330,.033);assert(f.x==400&&f.y==210);
    assert(p.still(2600));p.visit(2800,100,150,440,210);assert(!p.still(2800));
    p.animate(f,2900,.033);assert(f.x>400&&f.x<440);
    p.leave(3000);p.visit(3100,100,150,500,210);assert(p.active&&!p.returning);
    p.leave(3400);
    for(int t=3400;t<7500&&p.active;t+=16){f.hotX=110;f.hotY=160;p.animate(f,t,.016,800,600);}
    assert(!p.active && std::hypot(p.x-110,p.y-160)<=61);
    printf("Perch = %zu bytes\n",sizeof(p));
}
