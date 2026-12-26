#include "src/window_policy.h"
#include <array>
#include <cassert>
#include <iostream>
using namespace winreact;
int main(){
    std::vector<Tab> a{{{42,1},{0,0,100,36}},{{42,2},{100,0,200,36}},{{42,3},{200,0,300,36}}};
    std::vector<Tab> b{a[0],a[2]},r{a[2],a[1],a[0]};unsigned tests=0;
    auto check=[&](bool v){++tests;if(!v){std::cerr<<"failed #"<<tests<<"\n";std::exit(1);}};
    Click x{false,false,165,10,165,10,1050,1080};
    check(confirmedDrop(a,b,x,1110));check(confirmedDrop(a,b,{},1110)); // X/middle and non-mouse structural change
    check(!confirmedDrop(a,r,x,1110));check(!confirmedDrop(a,a,x,1110)); // reorder; select/rename; navigation unchanged
    check(!confirmedDrop(a,{},x,1110));check(!confirmedDrop(b,a,x,1110)); // dead provider or new tab
    auto d=x;d.drag=true;check(!confirmedDrop(a,b,d,1110));
    d=x;d.held=true;check(!confirmedDrop(a,b,d,1110));
    d=x;d.x0=d.x1=20;check(!confirmedDrop(a,b,d,1110)); // other tab clicked
    d=x;d.y0=d.y1=500;check(!confirmedDrop(a,b,d,1110)); // website close button
    d=x;d.x1=209;check(!confirmedDrop(a,b,d,1110)); // released outside tab
    auto replaced=b;replaced[1].id={99,23};check(!confirmedDrop(a,replaced,x,1110));
    check(!confirmedDrop(a,{a[0]},x,1110)); // collapsed group / batch was not a single closed tab
    auto a4=a;a4.push_back({{42,4},{0,0,0,0}});check(!confirmedDrop(a,a4,x,1110));
    Life w;check(!w.destroy());w.seed(false);check(!w.show(false)); // existing windows are silent
    w.beginMin();check(!w.confirmMin(false));check(w.confirmMin(true));check(!w.confirmMin(true));
    w.restore();check(!w.show(false));w.beginMin();check(w.confirmMin(true));
    w.restore();check(w.destroy());check(!w.destroy());check(w.show(false));check(!w.show(false));
    std::cout<<tests<<" window/tab policy checks passed\n";
}

