#pragma once
#include <dwmapi.h>
#include <map>
#include "browser_tabs_win.h"
#pragma comment(lib,"dwmapi.lib")
namespace winreact {
struct Notice {Event kind=Event::Open;HWND root=nullptr;Box box{};Tick at=0;};
class DesktopWatch {
    struct Record{Life life;Box box;DWORD pid=0;Tick first=0,openAt=0,minUntil=0;};
    std::map<HWND,Record> known;
    std::vector<Notice> out;
    HWINEVENTHOOK objects=nullptr,focusHook=nullptr,minHook=nullptr;
    HWND sink=nullptr,lastForeground=nullptr;
    UINT message=0,tabMessage=0;UINT_PTR timerId=0;DWORD onlyPid=0;bool enabled=false,timer=false;
    BrowserTabs tabs;
    inline static DesktopWatch* current=nullptr;
    static bool geometry(HWND h,Box& b){
        RECT r{};if(!GetWindowRect(h,&r)||r.right<=r.left||r.bottom<=r.top)return false;
        b=toBox(r);return true;
    }
    static bool eligible(HWND h,Box& b,DWORD& pid){
        if(!h||h==GetDesktopWindow()||h==GetShellWindow()||GetAncestor(h,GA_ROOT)!=h||!IsWindowVisible(h))return false;
        GetWindowThreadProcessId(h,&pid);if(!pid||pid==GetCurrentProcessId())return false;
        auto st=GetWindowLongPtrW(h,GWL_STYLE),ex=GetWindowLongPtrW(h,GWL_EXSTYLE);
        if((st&WS_CHILD)||(ex&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE))||GetWindow(h,GW_OWNER))return false;
        if(!(st&(WS_CAPTION|WS_THICKFRAME))&&!(ex&WS_EX_APPWINDOW))return false;
        wchar_t c[100]{};GetClassNameW(h,c,100);
        const wchar_t* skip[]={L"#32768",L"Progman",L"WorkerW",L"Shell_TrayWnd",L"Shell_SecondaryTrayWnd",
            L"tooltips_class32",L"WeaselPanel",L"Windows.UI.Core.CoreWindow",L"NotifyIconOverflowWindow",
            L"XamlExplorerHostIslandWindow",L"TopLevelWindowForOverflowXamlIsland",L"TaskListThumbnailWnd",L"IME",L"MSCTFIME UI"};
        for(auto s:skip)if(!wcscmp(c,s))return false;
        DWORD cloaked=0;if(SUCCEEDED(DwmGetWindowAttribute(h,14 /* DWMWA_CLOAKED */,&cloaked,sizeof(cloaked)))&&cloaked)return false;
        return geometry(h,b);
    }
    static BOOL CALLBACK seedWindow(HWND h,LPARAM p){
        auto* self=reinterpret_cast<DesktopWatch*>(p);Box b;DWORD pid=0;
        if(eligible(h,b,pid)&&(!self->onlyPid||pid==self->onlyPid)){Record r;r.pid=pid;r.box=b;r.life.seed(IsIconic(h)!=FALSE);self->known[h]=r;}return TRUE;
    }
    static void CALLBACK raw(HWINEVENTHOOK hook,DWORD e,HWND h,LONG o,LONG child,DWORD,DWORD){
        auto* s=current;
        if(!s||!s->enabled||!h||o!=OBJID_WINDOW||child!=CHILDID_SELF)return;
        if(hook!=s->focusHook&&hook!=s->objects&&hook!=s->minHook)return;
        s->event(e,h);
    }
    void timerSoon(){if(!timer)timer=SetTimer(sink,timerId,70,nullptr)!=0;}
    void put(Event e,HWND h,Box b){
        if(out.size()==10)out.erase(out.begin());
        const bool post=out.empty();out.push_back({e,h,b,GetTickCount64()});
        if(post)PostMessageW(sink,message,0,0);
    }
    void foreground(HWND h){
        if(h==lastForeground)return;
        lastForeground=h;
        HWND target=nullptr;if(!onlyPid&&browserWindow(h)){Box b;DWORD pid=0;if(eligible(h,b,pid))target=h;}
        tabs.focus(target);
        auto it=known.find(h);
        if(it!=known.end()&&!IsIconic(h)){
            geometry(h,it->second.box);it->second.life.restore();it->second.minUntil=0;
        }
    }
    void event(DWORD e,HWND h){
        Tick now=GetTickCount64();auto it=known.find(h);
        if(e==EVENT_SYSTEM_FOREGROUND){foreground(GetForegroundWindow());return;}
        if(e==EVENT_OBJECT_DESTROY){
            if(it==known.end())return;
            auto r=it->second;known.erase(it);
            if(h==lastForeground){lastForeground=nullptr;tabs.focus(nullptr);}
            if(r.life.destroy()&&!r.openAt)put(Event::Close,h,r.box);
            return;
        }
        if(e==EVENT_OBJECT_SHOW){
            if(it!=known.end()){if(!IsIconic(h))geometry(h,it->second.box);return;}
            Box b;DWORD pid=0;if(!eligible(h,b,pid))return;
            Record r;r.pid=pid;r.box=b;r.first=now;
            if(r.life.show(IsIconic(h)!=FALSE)){r.openAt=now+140;timerSoon();}
            known.emplace(h,r);
            if(h==GetForegroundWindow()){lastForeground=nullptr;foreground(h);}
            return;
        }
        if(it==known.end())return;
        if(e==EVENT_SYSTEM_MINIMIZESTART){
            it->second.life.beginMin();if(it->second.life.pendingMin){it->second.minUntil=now+950;timerSoon();}
        }else if(e==EVENT_SYSTEM_MINIMIZEEND){it->second.life.restore();it->second.minUntil=0;}
    }
public:
    ~DesktopWatch(){stop();tabs.shutdown();}
    void configure(HWND w,UINT msg,UINT tmsg,UINT_PTR tid,DWORD fixturePid=0){onlyPid=fixturePid;sink=w;message=msg;tabMessage=tmsg;timerId=tid;}
    bool start(){
        if(enabled||!sink)return enabled;
        enabled=true;current=this;
        constexpr DWORD flags=WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS;
        objects=SetWinEventHook(EVENT_OBJECT_DESTROY,EVENT_OBJECT_SHOW,nullptr,raw,onlyPid,0,flags);
        focusHook=SetWinEventHook(EVENT_SYSTEM_FOREGROUND,EVENT_SYSTEM_FOREGROUND,nullptr,raw,onlyPid,0,flags);
        minHook=SetWinEventHook(EVENT_SYSTEM_MINIMIZESTART,EVENT_SYSTEM_MINIMIZEEND,nullptr,raw,onlyPid,0,flags);
        if(!onlyPid)EnumWindows(seedWindow,reinterpret_cast<LPARAM>(this)); // baseline, no greeting storm
        if(!onlyPid)tabs.prepare(sink,tabMessage);lastForeground=nullptr;foreground(GetForegroundWindow());
        return objects&&focusHook&&minHook;
    }
    void stop(){
        if(!enabled)return;enabled=false;if(current==this)current=nullptr;
        for(auto v:{objects,focusHook,minHook})if(v)UnhookWinEvent(v);objects=focusHook=minHook=nullptr;
        if(timer)KillTimer(sink,timerId);timer=false;known.clear();out.clear();
        lastForeground=nullptr;tabs.focus(nullptr);
    }
    void shutdown(){stop();tabs.shutdown();}
    void check(){
        if(!enabled)return;
        bool again=false;Tick now=GetTickCount64();
        for(auto& [h,r]:known){
            if(r.openAt){
                if(now<r.openAt)again=true;
                else{r.openAt=0;Box b;DWORD pid=0;
                    if(eligible(h,b,pid)&&pid==r.pid&&!IsIconic(h)){r.box=b;put(Event::Open,h,b);}
                }
            }
            if(r.minUntil){
                if(r.life.confirmMin(IsIconic(h)!=FALSE)){r.minUntil=0;put(Event::Minimize,h,r.box);}
                else if(now>=r.minUntil){r.minUntil=0;r.life.pendingMin=false;}else again=true;
            }
        }
        if(!again&&timer){KillTimer(sink,timerId);timer=false;}
    }
    void input(UINT msg,POINT pt,double dpi){
        if(!enabled)return;
        if(msg==WM_LBUTTONDOWN||msg==WM_MBUTTONDOWN||msg==WM_RBUTTONDOWN||msg==WM_LBUTTONUP||msg==WM_MBUTTONUP||msg==WM_RBUTTONUP){
            tabs.input(msg==WM_LBUTTONDOWN||msg==WM_MBUTTONDOWN||msg==WM_RBUTTONDOWN,pt.x,pt.y,std::max(4,int(4*dpi)));
        }
    }
    void tabRemoved(HWND h,ULONG_PTR epoch){
        if(!enabled||GetForegroundWindow()!=h||IsIconic(h)||!tabs.matches(h,epoch))return;
        auto i=known.find(h);if(i!=known.end())put(Event::Close,h,i->second.box);
    }
    bool take(Notice& n){if(out.empty())return false;n=out.front();out.erase(out.begin());return true;}
};
}

