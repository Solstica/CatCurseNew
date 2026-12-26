#pragma once
#include <algorithm>
#include <cstdint>
#include <vector>

namespace winreact {
using Tick=std::uint64_t;
enum class Event { Close, Minimize, Open };
struct Box {
    int l=0,t=0,r=0,b=0;
    bool contains(int x,int y)const{return x>=l&&x<r&&y>=t&&y<b;}
    bool valid()const{return r>l&&b>t;}
};
struct Tab { std::vector<int> id; Box box; };
struct Click {bool held=false,drag=false;int x0=0,y0=0,x1=0,y1=0;Tick down=0,up=0;};
inline bool confirmedDrop(const std::vector<Tab>& before,const std::vector<Tab>& after,const Click& c,Tick now){
    // A dead provider, whole-window close or replaced strip is not a tab removal.
    if(before.size()<2 || after.empty() || after.size()>=before.size() || c.held)return false;
    const bool recent=c.up&&now>=c.up&&now-c.up<1800;
    if(recent&&c.drag)return false;
    unsigned matches=0,located=0,missing=0;
    for(const auto& a:before){
        if(std::any_of(after.begin(),after.end(),[&](const Tab& b){return a.id==b.id;})){++matches;continue;}
        ++missing;
        if(a.box.contains(c.x0,c.y0)&&a.box.contains(c.x1,c.y1))++located;
    }
    // Ordinary tab clicks, navigation, tab rename/reorder, group collapse, a new
    // foreground window or a partial/disconnected tree must not stand for Close.
    if(matches!=after.size()||missing!=1)return false;
    return recent?located==1:true; // keyboard/provider removal: same strip, exactly one stable member lost
}
// Simple ledger shared by real events and tests. Re-showing an existing
// window, restoring it, and changing focus are not openings.
struct Life {
    bool exists=false,minimized=false,pendingMin=false;
    void seed(bool iconic){exists=true;minimized=iconic;pendingMin=false;}
    bool show(bool iconic){if(exists)return false;seed(iconic);return !iconic;}
    void beginMin(){pendingMin=exists&&!minimized;}
    bool confirmMin(bool iconic){
        if(!exists||!pendingMin||!iconic)return false;
        pendingMin=false;minimized=true;return true;
    }
    void restore(){minimized=false;pendingMin=false;}
    bool destroy(){bool had=exists;*this={};return had;}
};
}

