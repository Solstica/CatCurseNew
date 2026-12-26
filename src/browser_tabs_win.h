#pragma once
// Read-only UI Automation client. No tab titles, URLs, values, page text, key
// hooks, injected modules, process writes, or Invoke()/selection calls.
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <uiautomation.h>
#include <array>
#include <atomic>
#include <memory>
#include <new>
#include <utility>
#include "window_policy.h"
#pragma comment(lib, "ole32.lib")
#pragma comment(lib, "oleaut32.lib")
namespace winreact {
inline Box toBox(const RECT& r){return {int(r.left),int(r.top),int(r.right),int(r.bottom)};}
template<class T> struct Com {
    T* p=nullptr;
    Com()=default;~Com(){reset();}
    Com(const Com&)=delete;Com& operator=(const Com&)=delete;
    Com(Com&& b)noexcept:p(std::exchange(b.p,nullptr)){}
    Com& operator=(Com&& b)noexcept{if(this!=&b){reset();p=std::exchange(b.p,nullptr);}return *this;}
    void reset(){if(p){p->Release();p=nullptr;}}
    T** put(){reset();return &p;} T* operator->()const{return p;}
    explicit operator bool()const{return p!=nullptr;}
};
inline bool browserWindow(HWND h){
    if(!h)return false;
    wchar_t c[96]{};if(!GetClassNameW(h,c,96))return false;
    if(wcscmp(c,L"Chrome_WidgetWin_1")&&wcscmp(c,L"MozillaWindowClass")&&wcscmp(c,L"OperaWindowClass"))return false;
    DWORD pid=0;GetWindowThreadProcessId(h,&pid);
    HANDLE pr=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!pr)return false;
    wchar_t exe[1024];DWORD n=DWORD(std::size(exe));
    bool ok=QueryFullProcessImageNameW(pr,0,exe,&n)!=0;CloseHandle(pr);if(!ok)return false;
    const wchar_t* name=wcsrchr(exe,L'\\');name=name?name+1:exe;
    const wchar_t* allow[]={L"msedge.exe",L"chrome.exe",L"firefox.exe",L"brave.exe",L"chromium.exe",L"vivaldi.exe",L"opera.exe",L"waterfox.exe",L"librewolf.exe"};
    for(auto a:allow)if(_wcsicmp(name,a)==0)return true;
    return false;
}
struct TabState {
    struct Config {HWND root=nullptr;ULONG_PTR epoch=1;Click click{};Box strip{};unsigned pull=0;} c;
    SRWLOCK lock=SRWLOCK_INIT;
    HANDLE ping=CreateEventW(nullptr,FALSE,FALSE,nullptr);
    HWND sink=nullptr;UINT notice=0;
    std::atomic<bool> quit{false},dirty{false};
    ~TabState(){if(ping)CloseHandle(ping);}
    Config get(){AcquireSRWLockShared(&lock);auto s=c;ReleaseSRWLockShared(&lock);return s;}
    bool live(HWND h,ULONG_PTR e){auto d=get();return !quit.load()&&d.root==h&&d.epoch==e;}
    void focus(HWND root){
        AcquireSRWLockExclusive(&lock);
        bool changed=c.root!=root;
        if(changed){c.root=root;++c.epoch;c.click={};c.strip={};c.pull=0;}
        ReleaseSRWLockExclusive(&lock);if(changed)SetEvent(ping);
    }
    void area(ULONG_PTR epoch,Box rect){
        AcquireSRWLockExclusive(&lock);if(c.epoch==epoch)c.strip=rect;ReleaseSRWLockExclusive(&lock);
    }
    void input(bool down,int x,int y,int dragSlop){
        const auto now=GetTickCount64();
        AcquireSRWLockExclusive(&lock);bool pull=false;
        if(c.root){
            if(down){c.click={true,false,x,y,x,y,now,0};}
            else if(c.click.held){
                c.click.held=false;c.click.x1=x;c.click.y1=y;c.click.up=now;
                c.click.drag=std::abs(x-c.click.x0)>dragSlop||std::abs(y-c.click.y0)>dragSlop;
                // Refresh after an up inside the known strip even on providers
                // that coalesce/miss accessibility events. Never hit-test pages.
                pull=c.strip.contains(c.click.x0,c.click.y0)||c.strip.contains(x,y);
                if(pull)++c.pull;
            }
        }
        ReleaseSRWLockExclusive(&lock);if(pull)SetEvent(ping);
    }
};
struct Changed final: IUIAutomationStructureChangedEventHandler {
    std::atomic<ULONG> refs{1};std::shared_ptr<TabState> state;HWND root;ULONG_PTR epoch;
    Changed(std::shared_ptr<TabState> s,HWND r,ULONG_PTR e):state(std::move(s)),root(r),epoch(e){}
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
        if(!out)return E_POINTER;*out=nullptr;
        if(IsEqualIID(id,__uuidof(IUnknown))||IsEqualIID(id,__uuidof(IUIAutomationStructureChangedEventHandler))){
            *out=static_cast<IUIAutomationStructureChangedEventHandler*>(this);AddRef();return S_OK;
        }return E_NOINTERFACE;
    }
    ULONG STDMETHODCALLTYPE AddRef()override{return ++refs;}
    ULONG STDMETHODCALLTYPE Release()override{ULONG n=--refs;if(!n)delete this;return n;}
    HRESULT STDMETHODCALLTYPE HandleStructureChangedEvent(IUIAutomationElement*,StructureChangeType,SAFEARRAY*)override{
        // Old callbacks may arrive after unsubscription. Never traverse from
        // sender, never touch UI-owned memory or do COM work in this callback.
        if(state->live(root,epoch)&&!state->dirty.exchange(true))SetEvent(state->ping);
        return S_OK;
    }
};
struct TabTree {
    using El=Com<IUIAutomationElement>;
    Com<IUIAutomation> u;Com<IUIAutomationCondition> all;Com<IUIAutomationCacheRequest> cache;
    HWND root=nullptr;El strip;Com<IUIAutomationStructureChangedEventHandler> handler;std::vector<Tab> previous;
    ~TabTree(){clear();}
    bool init(){
        if(FAILED(CoCreateInstance(__uuidof(CUIAutomation8),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IUIAutomation),(void**)u.put())) &&
           FAILED(CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IUIAutomation),(void**)u.put())))return false;
        Com<IUIAutomation2> u2;if(SUCCEEDED(u->QueryInterface(__uuidof(IUIAutomation2),(void**)u2.put()))&&u2){
            u2->put_ConnectionTimeout(450);u2->put_TransactionTimeout(550);
        }
        if(FAILED(u->CreateTrueCondition(all.put()))||!all||FAILED(u->CreateCacheRequest(cache.put()))||!cache)return false;
        return SUCCEEDED(cache->AddProperty(UIA_ControlTypePropertyId)) &&
               SUCCEEDED(cache->AddProperty(UIA_NativeWindowHandlePropertyId)) &&
               SUCCEEDED(cache->AddProperty(UIA_BoundingRectanglePropertyId));
    }
    void clear(){
        if(u&&strip&&handler)u->RemoveStructureChangedEventHandler(strip.p,handler.p);
        handler.reset();strip.reset();previous.clear();root=nullptr;
    }
    bool children(IUIAutomationElement* parent,std::vector<El>& dst,int cap){
        Com<IUIAutomationElementArray> a;int n=0;
        if(FAILED(parent->FindAllBuildCache(TreeScope_Children,all.p,cache.p,a.put())) || !a ||
           FAILED(a->get_Length(&n))||n<0||n>cap)return false;
        dst.reserve(dst.size()+n);
        for(int i=0;i<n;i++){El el;if(FAILED(a->GetElement(i,el.put()))||!el)return false;dst.emplace_back(std::move(el));}
        return true;
    }
    static bool wrapper(CONTROLTYPEID t){
        return t==UIA_WindowControlTypeId||t==UIA_PaneControlTypeId||t==UIA_GroupControlTypeId||
               t==UIA_CustomControlTypeId||t==UIA_ToolBarControlTypeId||t==UIA_TitleBarControlTypeId||
               t==UIA_TabControlTypeId;
    }
    static bool renderer(IUIAutomationElement* e){
        UIA_HWND h=nullptr;if(FAILED(e->get_CachedNativeWindowHandle(&h))||!h)return false;
        wchar_t c[100]{};GetClassNameW(HWND(h),c,100);
        return !wcscmp(c,L"Chrome_RenderWidgetHostHWND")||!wcscmp(c,L"Internet Explorer_Server");
    }
    static bool idOf(IUIAutomationElement* e,std::vector<int>& v){
        SAFEARRAY* a=nullptr;if(FAILED(e->GetRuntimeId(&a))||!a)return false;
        LONG lo=0,hi=-1;bool ok=false;
        if(SafeArrayGetDim(a)==1&&SUCCEEDED(SafeArrayGetLBound(a,1,&lo))&&SUCCEEDED(SafeArrayGetUBound(a,1,&hi))
           &&hi>=lo&&static_cast<long long>(hi)-lo<48&&SafeArrayGetElemsize(a)==sizeof(int)){
            int* ids=nullptr;
            if(SUCCEEDED(SafeArrayAccessData(a,reinterpret_cast<void**>(&ids)))){
                if(ids){v.assign(ids,ids+(hi-lo+1));ok=true;} SafeArrayUnaccessData(a);
            }
        }
        SafeArrayDestroy(a);return ok;
    }
    bool snapshot(IUIAutomationElement* base,std::vector<Tab>& tabs){
        // Inspect only the browser tab strip's children. Never descend into a
        // TabItem, Document, generic text, link, address bar, or edit control.
        std::vector<El> level; if(!children(base,level,300))return false;
        int count=0;Tick end=GetTickCount64()+1400;
        for(int depth=0;!level.empty()&&depth<8;depth++){
            std::vector<El> next;
            for(auto& e:level){
                CONTROLTYPEID type=0;if(++count>340||GetTickCount64()>end||FAILED(e->get_CachedControlType(&type)))return false;
                if(type==UIA_TabItemControlTypeId){
                    Tab t;RECT b{};
                    if(!idOf(e.p,t.id))return false;
                    // Off-screen tabs may have no rectangle: still count them,
                    // but they cannot satisfy a mouse-close correlation.
                    if(SUCCEEDED(e->get_CachedBoundingRectangle(&b)))t.box=toBox(b);
                    for(const auto& a:tabs)if(a.id==t.id)return false;
                    tabs.emplace_back(std::move(t));
                }else if(wrapper(type)&&!renderer(e.p)){
                    if(!children(e.p,next,340-count)||next.size()>340)return false;
                }
            }
            level=std::move(next);
        }
        return level.empty()&&!tabs.empty();
    }
    bool discover(const std::shared_ptr<TabState>& s,const TabState::Config& request){
        El top;if(!s->live(request.root,request.epoch)||FAILED(u->ElementFromHandle(request.root,top.put()))||!top)return false;
        RECT outer{};if(!GetWindowRect(request.root,&outer)||outer.right<=outer.left||outer.bottom<=outer.top)return false;
        std::vector<El> level;if(!children(top.p,level,200))return false;
        int count=0;Tick end=GetTickCount64()+1700;
        for(int depth=0;!level.empty()&&depth<14;depth++){
            std::vector<El> next;
            for(auto& el:level){
                if(++count>220||GetTickCount64()>end||!s->live(request.root,request.epoch))return false;
                CONTROLTYPEID type=0;if(FAILED(el->get_CachedControlType(&type))||!wrapper(type)||renderer(el.p))continue;
                if(type==UIA_TabControlTypeId){
                    RECT b{};if(FAILED(el->get_CachedBoundingRectangle(&b)))continue;
                    Box box=toBox(b);
                    if(!box.valid()||!IntersectRectNonempty(b,outer))continue;
                    std::vector<Tab> initial;if(!snapshot(el.p,initial))continue;
                    strip=std::move(el);root=request.root;previous=std::move(initial);
                    // Subscribe before the second baseline snapshot so the
                    // initial discovery and the start of notification have no gap.
                    handler.p=new(std::nothrow) Changed(s,root,request.epoch);
                    if(handler&&FAILED(u->AddStructureChangedEventHandler(strip.p,TreeScope_Subtree,nullptr,handler.p)))handler.reset();
                    s->area(request.epoch,box);s->dirty=true;SetEvent(s->ping);
                    return true;
                }
                if(!children(el.p,next,220-count))continue;
                if(next.size()>220)return false;
            }
            level=std::move(next);
        }
        return false;
    }
    static bool IntersectRectNonempty(const RECT& a,const RECT& b){
        return std::max(a.left,b.left)<std::min(a.right,b.right)&&std::max(a.top,b.top)<std::min(a.bottom,b.bottom);
    }
};
class BrowserTabs{
    std::shared_ptr<TabState> s;HANDLE thread=nullptr;
    static DWORD WINAPI entry(void* ptr){
        std::unique_ptr<std::shared_ptr<TabState>> arg(static_cast<std::shared_ptr<TabState>*>(ptr));
        auto s=*arg;arg.reset();
        if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 0;
        try { run(s); } catch(...) {} // advisory feature must never take down the cursor
        CoUninitialize();return 0;
    }
    static void run(const std::shared_ptr<TabState>& s){
        TabTree tree;if(!tree.init())return;
        constexpr Tick NEVER=~Tick(0);Tick retry=NEVER,due=NEVER,follow=NEVER,lastRead=0;
        ULONG_PTR epoch=0;unsigned attempts=0,pull=0;
        while(!s->quit.load()){
            auto cfg=s->get();Tick now=GetTickCount64();
            if(epoch!=cfg.epoch){
                tree.clear();epoch=cfg.epoch;attempts=0;pull=cfg.pull;lastRead=0;
                due=follow=NEVER;retry=cfg.root?now:NEVER;s->dirty=false;
            }
            if(cfg.root&&retry<=now){
                retry=NEVER;
                if(GetForegroundWindow()==cfg.root && s->live(cfg.root,epoch)){
                    if(!tree.discover(s,cfg)&&++attempts<4)retry=GetTickCount64()+(attempts==1?180:attempts*550);
                }
            }
            now=GetTickCount64();
            if(s->dirty.exchange(false)&&tree.strip)due=std::min(due,std::max(now+32,lastRead+85));
            if(cfg.pull!=pull){pull=cfg.pull;if(tree.strip){due=std::min(due,now+55);follow=now+360;}}
            if(follow<=now){due=std::min(due,now);follow=NEVER;}
            if(tree.strip&&due<=now){
                due=NEVER;
                if(cfg.click.held){
                    // A press that may turn into a drag is not a completed act.
                    follow=now+230;
                }else if(GetForegroundWindow()==cfg.root&&s->live(cfg.root,epoch)){
                    std::vector<Tab> latest;bool ok=tree.snapshot(tree.strip.p,latest);lastRead=GetTickCount64();
                    if(!ok){
                        // Never interpret a stale/disconnected provider as an empty strip.
                        tree.clear();s->area(epoch,{});if(++attempts<5)retry=lastRead+500;
                    }else{
                        // Use the latest physical button sample, not one captured before a slow provider call.
                        auto latestCfg=s->get();
                        if(latestCfg.epoch==epoch&&!latestCfg.click.held){
                            if(confirmedDrop(tree.previous,latest,latestCfg.click,lastRead)&&s->live(cfg.root,epoch)&&GetForegroundWindow()==cfg.root)
                                PostMessageW(s->sink,s->notice,reinterpret_cast<WPARAM>(cfg.root),LPARAM(epoch));
                            tree.previous=std::move(latest); RECT b{};
                            if(SUCCEEDED(tree.strip->get_CurrentBoundingRectangle(&b)))s->area(epoch,toBox(b));
                        }else if(latestCfg.epoch==epoch)follow=lastRead+120;
                    }
                }
            }
            Tick next=std::min({retry,due,follow}),t=GetTickCount64();
            const DWORD wait=next==NEVER?INFINITE:(next>t?DWORD(std::min<Tick>(next-t,MAXDWORD-1)):0);
            WaitForSingleObject(s->ping,wait);
        }
    }
public:
    ~BrowserTabs(){shutdown();}
    void prepare(HWND sink,UINT notice){
        if(s)return;
        auto p=std::make_shared<TabState>();if(!p->ping)return;p->sink=sink;p->notice=notice;
        auto* arg=new(std::nothrow) std::shared_ptr<TabState>(p);if(!arg)return;
        thread=CreateThread(nullptr,0,entry,arg,0,nullptr);if(!thread){delete arg;return;}s=std::move(p);
    }
    void focus(HWND h){if(s)s->focus(h);}
    void input(bool down,int x,int y,int threshold){if(s)s->input(down,x,y,threshold);}
    bool matches(HWND h,ULONG_PTR e){return s&&s->live(h,e);}
    void shutdown(){
        if(!s)return;
        s->quit=true;s->focus(nullptr);SetEvent(s->ping);
        // COM calls may be delayed by another process. Worker and any late
        // callbacks retain shared state, never the app, GUI, or this object.
        if(thread){WaitForSingleObject(thread,80);CloseHandle(thread);thread=nullptr;}s.reset();
    }
};
}

