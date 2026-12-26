#pragma once
// No input hooks, candidate strings, page content, Name/Value/Text patterns,
// or activation. Only official fixed UIA ID and physical screen rectangles.
#include <windows.h>
#include <objbase.h>
#include <oleauto.h>
#include <uiautomation.h>
#include <memory>
#include <atomic>
#include <new>
#include <unordered_map>
#include "ime_candidate_policy.h"
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"oleaut32.lib")
namespace catime {
template<class T> struct Ptr {
    T* p=nullptr;~Ptr(){if(p)p->Release();}
    Ptr()=default;Ptr(const Ptr&)=delete;Ptr& operator=(const Ptr&)=delete;
    T** put(){if(p){p->Release();p=nullptr;}return &p;}
    T* operator->()const{return p;}explicit operator bool()const{return p!=nullptr;}
};
inline Box box(RECT r){return {r.left,r.top,r.right,r.bottom};}
inline bool visible(HWND h){return h&&IsWindowVisible(h)&&!IsIconic(h);}
inline bool foregroundCjk(HWND h){
    DWORD tid=h?GetWindowThreadProcessId(h,nullptr):0;
    return tid&&visible(h)&&cjk(LOWORD(reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(tid))));
}
inline bool systemInputProcess(DWORD pid){
    if(!pid||pid==GetCurrentProcessId())return false;
    HANDLE proc=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(!proc)return false;
    wchar_t path[1024]{},win[1024]{};DWORD n=1024;
    bool ok=QueryFullProcessImageNameW(proc,0,path,&n)!=FALSE;
    CloseHandle(proc);
    UINT w=GetWindowsDirectoryW(win,1024);
    return ok&&w>0&&w<1024&&trustedHost(path,win);
}
inline double dpi(HWND h){
    using Fn=UINT (WINAPI*)(HWND);
    static auto p=reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));
    if(p){UINT n=p(h);if(n)return n/96.;}return 1.;
}
class NativeCandidates {
    struct State {
        HANDLE ping=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        SRWLOCK lock=SRWLOCK_INIT;
        std::atomic<bool> stop{false};
        HWND ask=nullptr,foundFor=nullptr,host=nullptr;
        RECT found{};ULONGLONG stamp=0,request=0,interval=380;
        ~State(){if(ping)CloseHandle(ping);}
    };
    std::shared_ptr<State> s;
    static void publish(const std::shared_ptr<State>& s,HWND fg,HWND host,RECT r,ULONGLONG ticket,ULONGLONG interval){
        AcquireSRWLockExclusive(&s->lock);
        if(s->ask==fg&&s->request==ticket){s->foundFor=fg;s->host=host;s->found=r;s->stamp=GetTickCount64();s->interval=interval;}
        ReleaseSRWLockExclusive(&s->lock);
    }
    struct TrustCache {
        struct Entry {ULONGLONG expires;bool trusted;};
        std::unordered_map<DWORD,Entry> entries;
        bool trusted(HWND h){
            DWORD pid=0;GetWindowThreadProcessId(h,&pid);if(!pid)return false;
            const auto now=GetTickCount64();
            auto i=entries.find(pid);
            if(i!=entries.end()&&i->second.expires>now)return i->second.trusted;
            if(entries.size()>=96){
                for(auto j=entries.begin();j!=entries.end();)
                    if(j->second.expires<=now)j=entries.erase(j);else ++j;
                if(entries.size()>=96)entries.clear();
            }
            const bool ok=systemInputProcess(pid);entries[pid]={now+5000,ok};return ok;
        }
    };
    static bool plausibleWindow(HWND h,RECT rect,RECT fg){
        // Class hints only admit to the trusted-ID check, never identify an IME.
        // Keep compatibility via non-activating popup/window styles.
        wchar_t raw[160]{};
        if(!GetClassNameW(h,raw,160))return false;
        auto c=lower(raw);
        bool hint=c.find(L"ime")!=std::wstring::npos||c.find(L"textinput")!=std::wstring::npos||
                  c.find(L"inputapp")!=std::wstring::npos||c.find(L"corewindow")!=std::wstring::npos||
                  c.find(L"desktopchildsitebridge")!=std::wstring::npos||c.find(L"xaml")!=std::wstring::npos||
                  c.find(L"cicero")!=std::wstring::npos||c==L"applicationframewindow";
        auto st=GetWindowLongPtrW(h,GWL_STYLE),ex=GetWindowLongPtrW(h,GWL_EXSTYLE);
        if(!hint&&!(st&WS_POPUP)&&!(ex&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST)))return false;
        const long m=static_cast<long>(180*dpi(h));
        Box vicinity{fg.left-m,fg.top-m,fg.right+m,fg.bottom+m};
        return intersects(box(rect),vicinity);
    }
    struct Probe {
        IUIAutomation* u;IUIAutomationCondition* id;TrustCache* trust;
        HWND fg=nullptr,host=nullptr;
        RECT foreground{},result{};int visited=0;
    };
    static BOOL CALLBACK scan(HWND h,LPARAM lp){
        auto& p=*reinterpret_cast<Probe*>(lp);
        if(!visible(h)||h==p.fg)return TRUE;
        RECT hostRect{};if(!GetWindowRect(h,&hostRect)||!valid(box(hostRect))||!plausibleWindow(h,hostRect,p.foreground)||!p.trust->trusted(h))return TRUE;
        // Limit potentially slow providers; an unproven provider is not an IME.
        if(++p.visited>6)return FALSE;
        Ptr<IUIAutomationElement> root,el;
        if(FAILED(p.u->ElementFromHandle(h,root.put()))||!root)return TRUE;
        if(FAILED(root->FindFirst(TreeScope_Subtree,p.id,el.put()))||!el)return TRUE;
        BOOL off=TRUE;RECT r{};
        if(FAILED(el->get_CurrentIsOffscreen(&off))||FAILED(el->get_CurrentBoundingRectangle(&r)))return TRUE;
        MONITORINFO mon{sizeof(mon)};
        auto m=MonitorFromRect(&r,MONITOR_DEFAULTTONULL);
        if(!m||!GetMonitorInfoW(m,&mon))return TRUE;
        if(!usable(box(r),box(p.foreground),box(hostRect),box(mon.rcMonitor),dpi(h),off!=FALSE,
                   GetForegroundWindow()==p.fg,true))return TRUE;
        p.host=h;p.result=r;return FALSE;
    }
    static DWORD WINAPI worker(void* arg){
        std::unique_ptr<std::shared_ptr<State>> hold(static_cast<std::shared_ptr<State>*>(arg));auto s=*hold;hold.reset();
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
        if(FAILED(CoInitializeEx(nullptr,COINIT_MULTITHREADED)))return 0;
        {
            Ptr<IUIAutomation> u;Ptr<IUIAutomationCondition> id;
            HRESULT hr=CoCreateInstance(__uuidof(CUIAutomation8),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IUIAutomation),(void**)u.put());
            if(FAILED(hr))hr=CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IUIAutomation),(void**)u.put());
            if(SUCCEEDED(hr)&&u){
                Ptr<IUIAutomation2> timeout;
                if(SUCCEEDED(u->QueryInterface(__uuidof(IUIAutomation2),(void**)timeout.put()))&&timeout){
                    timeout->put_ConnectionTimeout(250);timeout->put_TransactionTimeout(300);
                }
                VARIANT v{};v.vt=VT_BSTR;v.bstrVal=SysAllocString(L"IME_Candidate_Window");
                if(v.bstrVal){u->CreatePropertyCondition(UIA_AutomationIdPropertyId,v,id.put());VariantClear(&v);}
                TrustCache trust;
                if(id)while(!s->stop.load()){
                    WaitForSingleObject(s->ping,INFINITE);if(s->stop.load())break;
                    HWND fg=nullptr;ULONGLONG ticket=0;
                    AcquireSRWLockShared(&s->lock);fg=s->ask;ticket=s->request;ReleaseSRWLockShared(&s->lock);
                    Probe p{u.p,id.p,&trust,fg};
                    if(foregroundCjk(fg)&&GetWindowRect(fg,&p.foreground))EnumWindows(scan,reinterpret_cast<LPARAM>(&p));
                    publish(s,fg,p.host,p.result,ticket,p.host?140:(p.visited?300:380));
                }
            }
        }
        CoUninitialize();return 0;
    }
public:
    ~NativeCandidates(){stop();}
    NativeCandidates()=default;NativeCandidates(const NativeCandidates&)=delete;NativeCandidates& operator=(const NativeCandidates&)=delete;
    void stop(){if(s){s->stop=true;SetEvent(s->ping);s.reset();}}
    // Asynchronous snapshot, not a blocking UIA call. Call at normal IME poll cadence.
    // A missing result is expected while the first scan runs; use caller grace on active perch.
    bool sample(RECT& out){
        HWND fg=GetForegroundWindow();
        if(!foregroundCjk(fg)){
            // Do not reuse an old candidate if typing focus returns after
            // switching to a non-CJK layout or a foreign foreground window.
            if(s){
                AcquireSRWLockExclusive(&s->lock);
                if(s->ask){s->ask=nullptr;++s->request;s->foundFor=nullptr;s->host=nullptr;}
                ReleaseSRWLockExclusive(&s->lock);
            }
            return false;
        }
        if(!s){
            auto ns=std::make_shared<State>();if(!ns->ping)return false;
            auto raw=new(std::nothrow) std::shared_ptr<State>(ns);if(!raw)return false;
            HANDLE th=CreateThread(nullptr,0,worker,raw,0,nullptr);
            if(!th){delete raw;return false;}CloseHandle(th);s=ns;
        }
        bool signal=false,found=false;HWND host=nullptr;
        auto now=GetTickCount64();
        AcquireSRWLockExclusive(&s->lock);
        if(s->ask!=fg){
            s->ask=fg;s->request++;s->foundFor=nullptr;s->host=nullptr;signal=true;
        }else if(now-s->stamp>=s->interval){signal=true;} // same ticket permits slow completion
        found=s->foundFor==fg&&s->host&&now-s->stamp<=450;
        if(found){out=s->found;host=s->host;}
        ReleaseSRWLockExclusive(&s->lock);
        if(signal)SetEvent(s->ping);
        return found&&visible(host)&&GetForegroundWindow()==fg;
    }
};
}
