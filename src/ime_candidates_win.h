#pragma once
// Read-only metadata: no Name/Value/HelpText/TextPattern, no input events,
// screenshots, registry changes, activation or cross-process injection.
#include <windows.h>
#include <dwmapi.h>
#include <objbase.h>
#include <oleauto.h>
#include <uiautomation.h>
#include <memory>
#include <atomic>
#include <new>
#include <unordered_map>
#include <vector>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include "ime_candidate_policy.h"
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"oleaut32.lib")
#pragma comment(lib,"dwmapi.lib")
namespace catime {
template<class T> struct Ptr {
    T* p=nullptr;~Ptr(){if(p)p->Release();}
    Ptr()=default;Ptr(const Ptr&)=delete;Ptr& operator=(const Ptr&)=delete;
    T** put(){if(p){p->Release();p=nullptr;}return &p;}
    T* operator->()const{return p;}explicit operator bool()const{return p!=nullptr;}
};
inline Box box(RECT r){return {r.left,r.top,r.right,r.bottom};}
inline RECT rect(Box b){return {b.l,b.t,b.r,b.b};}
inline bool visibleFast(HWND h){return h&&IsWindowVisible(h)&&!IsIconic(h);}
inline bool visible(HWND h){
    if(!visibleFast(h))return false;
    // Persistent XAML/legacy hosts may continue to exist after candidate close.
    DWORD cloak=0;
    HWND root=GetAncestor(h,GA_ROOT);
    if(root&&SUCCEEDED(DwmGetWindowAttribute(root,14,&cloak,sizeof(cloak)))&&cloak)return false;
    if(GetWindowLongPtrW(h,GWL_EXSTYLE)&WS_EX_LAYERED){
        BYTE alpha=255;DWORD flags=0;COLORREF key=0;
        if(GetLayeredWindowAttributes(h,&key,&alpha,&flags)&&(flags&LWA_ALPHA)&&!alpha)return false;
    }
    return true;
}
inline bool sameRoot(HWND a,HWND b){return a&&b&&GetAncestor(a,GA_ROOT)==GetAncestor(b,GA_ROOT);}
struct Focus {
    HWND fg=nullptr,focus=nullptr;
    unsigned lang=0;Box owner{},caret{};
};
inline Focus focusFor(HWND fg){
    Focus f;f.fg=fg;
    DWORD tid=fg?GetWindowThreadProcessId(fg,nullptr):0;
    RECT r{};
    if(!tid||!visibleFast(fg)||!GetWindowRect(fg,&r)){f.fg=nullptr;return f;}
    f.owner=box(r);f.lang=LOWORD(reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(tid)));
    GUITHREADINFO g{sizeof(g)};
    if(GetGUIThreadInfo(tid,&g)){
        if(sameRoot(fg,g.hwndFocus)){
            f.focus=g.hwndFocus;
            const DWORD ft=GetWindowThreadProcessId(f.focus,nullptr);
            if(ft){const unsigned l=LOWORD(reinterpret_cast<ULONG_PTR>(GetKeyboardLayout(ft)));if(cjk(l))f.lang=l;}
        }
        if(sameRoot(fg,g.hwndCaret)){
            POINT a{g.rcCaret.left,g.rcCaret.top},b{g.rcCaret.right,g.rcCaret.bottom};
            if(ClientToScreen(g.hwndCaret,&a)&&ClientToScreen(g.hwndCaret,&b)){
                if(b.x<=a.x)b.x=a.x+1;
                if(b.y<=a.y)b.y=a.y+1;
                f.caret={a.x,a.y,b.x,b.y};
            }
        }
    }
    return f;
}
inline bool foregroundCjk(HWND h){return cjk(focusFor(h).lang);}
inline std::wstring windowClass(HWND h){
    wchar_t buf[160]{};GetClassNameW(h,buf,160);return buf;
}
inline double dpi(HWND h){
    using Fn=UINT (WINAPI*)(HWND);
    static auto p=reinterpret_cast<Fn>(GetProcAddress(GetModuleHandleW(L"user32.dll"),"GetDpiForWindow"));
    if(p){UINT n=p(h);if(n)return n/96.;}return 1.;
}
inline Box screenFor(Box b){
    const RECT r=rect(b);MONITORINFO mon{sizeof(mon)};
    auto m=MonitorFromRect(&r,MONITOR_DEFAULTTONULL);
    if(m&&GetMonitorInfoW(m,&mon))return box(mon.rcMonitor);return {};
}
struct ProcessMeta {Host host=Host::Untrusted;std::wstring exe;};
inline ProcessMeta getProcessMeta(DWORD pid){
    ProcessMeta m;if(!pid||pid==GetCurrentProcessId())return m;
    HANDLE p=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);if(!p)return m;
    wchar_t path[2048]{},win[1024]{};DWORD n=2048;
    const bool ok=QueryFullProcessImageNameW(p,0,path,&n)!=FALSE;CloseHandle(p);
    UINT w=GetWindowsDirectoryW(win,1024);
    if(ok&&w>0&&w<1024){
        m.host=classifyHost(path,win);
        // Record *only* the basename for known Windows input/bridge hosts.
        if(m.host!=Host::Untrusted){
            const auto a=wcsrchr(path,L'\\');m.exe=a?a+1:path;
        }
    }
    return m;
}
inline bool trustedInput(Host h){return h==Host::Legacy||h==Host::Modern;}
struct ImeDiagnostic {
    unsigned lang=0;bool caret=false;Box caretBox{};
    struct Row {
        std::wstring cls,exe;
        Host host=Host::Untrusted;
        Box window{},element{};
        long type=0;FixedId id=FixedId::Other;
        unsigned items=0;int outcome=0; // 0 observed,1 official,2 old view,3 structure,4 rejected,5 timeout/absent
    };
    std::vector<Row> rows;
    void add(Row r){if(rows.size()<32)rows.push_back(std::move(r));}
};

class NativeCandidates {
    struct State {
        HANDLE ping=CreateEventW(nullptr,FALSE,FALSE,nullptr);
        SRWLOCK lock=SRWLOCK_INIT;
        std::atomic<bool> stop{false};
        bool diagnostics=false;
        HWND ask=nullptr,foundFor=nullptr,host=nullptr;
        RECT found{};ULONGLONG stamp=0,request=0,interval=380;
        unsigned findMode=0,layout=0;
        HWND eventHint=nullptr; // only recent native IME-show/geometry HWND
        ImeDiagnostic debug;
        ~State(){if(ping)CloseHandle(ping);}
    };
    std::shared_ptr<State> s;
    bool diagnostics_=false;
    HWINEVENTHOOK hintHook=nullptr;
    HWND hinted=nullptr,hintedFor=nullptr;
    ULONGLONG hintedAt=0;
    bool hintChanged=false;
    static inline NativeCandidates* hintOwner=nullptr;
    static void CALLBACK imeEvent(HWINEVENTHOOK hook,DWORD event,HWND window,LONG,LONG,DWORD,DWORD){
        auto* self=hintOwner;if(!self||self->hintHook!=hook||!window)return;
        if(event==EVENT_OBJECT_IME_HIDE){
            if(window==self->hinted){self->hinted=nullptr;self->hintedFor=nullptr;self->hintChanged=true;}
        }else if(event==EVENT_OBJECT_IME_SHOW||event==EVENT_OBJECT_IME_CHANGE){
            self->hinted=window;self->hintedFor=GetForegroundWindow();self->hintedAt=GetTickCount64();self->hintChanged=true;
        }
    }
    void ensureHints(){
        if(!hintHook&&!hintOwner){
            hintHook=SetWinEventHook(EVENT_OBJECT_IME_SHOW,EVENT_OBJECT_IME_CHANGE,nullptr,imeEvent,0,0,WINEVENT_OUTOFCONTEXT|WINEVENT_SKIPOWNPROCESS);
            if(hintHook)hintOwner=this;
        }
    }
    void clearHints(){
        if(hintOwner==this)hintOwner=nullptr;
        if(hintHook)UnhookWinEvent(hintHook);
        hintHook=nullptr;hinted=hintedFor=nullptr;hintedAt=0;hintChanged=false;
    }
    struct TrustCache {
        struct Entry {ULONGLONG expires;ProcessMeta value;};
        std::unordered_map<DWORD,Entry> entries;
        ProcessMeta get(HWND h){
            DWORD pid=0;GetWindowThreadProcessId(h,&pid);if(!pid)return {};
            const auto now=GetTickCount64();
            auto i=entries.find(pid);
            if(i!=entries.end()&&i->second.expires>now)return i->second.value;
            if(entries.size()>=128)entries.clear();
            auto info=getProcessMeta(pid);entries[pid]={now+5000,info};return info;
        }
    };
    struct Node {HWND window=nullptr;Box bounds{};ProcessMeta process{};WindowClass wc=WindowClass::Other;bool pair=false;std::wstring cls;};
    struct Probe {
        IUIAutomation* u=nullptr;
        IUIAutomationCondition* id=nullptr,*lists=nullptr;
        IUIAutomationTreeWalker* walker=nullptr;
        TrustCache* cache=nullptr;
        Focus focus{};
        std::vector<Node> nodes;
        ImeDiagnostic report;
        bool logging=false;
        HWND foundHost=nullptr;
        Box result{};
        unsigned mode=0,score=0;
        unsigned roots=0,children=0;
        ULONGLONG deadline=0;
        void row(const Node& n,Box e,long type,FixedId id,unsigned items,int outcome){
            if(logging){
                auto safe=[](const std::wstring& v){
                    if(v.size()>120)return std::wstring(L"<nonstandard>");
                    for(auto c:v)if(!((c>=L'a'&&c<=L'z')||(c>=L'A'&&c<=L'Z')||(c>=L'0'&&c<=L'9')||c==L'.'||c==L'_'||c==L'-'))return std::wstring(L"<nonstandard>");
                    return v;
                };
                report.add({safe(n.cls),safe(n.process.exe),n.process.host,n.bounds,e,type,id,items,outcome});
            }
        }
        void accept(const Node& n,Box b,unsigned quality,unsigned mechanism){
            if(quality>score){score=quality;mode=mechanism;foundHost=n.window;result=b;}
        }
    };
    static bool nearby(Box r,const Focus& f,double d){
        long m=static_cast<long>(180*d);
        return intersects(r,{f.owner.l-m,f.owner.t-m,f.owner.r+m,f.owner.b+m});
    }
    static bool enumerateNode(HWND h,Probe& p,bool child,bool hinted=false){
        if(!visible(h))return false;
        RECT r{};if(!GetWindowRect(h,&r)||!valid(box(r))||!nearby(box(r),p.focus,dpi(h)))return false;
        auto cls=windowClass(h);auto wc=classifyWindow(cls);
        auto st=GetWindowLongPtrW(h,GWL_STYLE),ex=GetWindowLongPtrW(h,GWL_EXSTYLE);
        // Class hints / non-activating popups only choose where to probe.
        // AppFrameHost is a bridge, never itself evidence of candidate UI.
        if(!hinted&&wc==WindowClass::Other&&!(st&WS_POPUP)&&!(ex&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST)))return false;
        auto meta=p.cache->get(h);
        if(p.logging&&wc!=WindowClass::Other&&!trustedInput(meta.host)){
            // Unknown external process names aren't collected. Candidate-like
            // compatible classes can still diagnose why the trust gate failed.
            p.row({h,box(r),meta,wc,false,cls},{},0,FixedId::Other,0,4);
        }
        if(h==p.focus.fg)return !child&&meta.host==Host::Frame&&wc==WindowClass::Frame;
        if(trustedInput(meta.host)){
            if(p.nodes.size()<32){
                const HWND parent=GetParent(h);
                const bool pair=wc==WindowClass::LegacyView&&parent&&classifyWindow(windowClass(parent))==WindowClass::LegacyHost&&visible(parent);
                for(const auto& v:p.nodes)if(v.window==h)return true;
                p.nodes.push_back({h,box(r),meta,wc,pair,std::move(cls)});
            }
            return true;
        }
        return !child&&meta.host==Host::Frame&&wc==WindowClass::Frame;
    }
    static BOOL CALLBACK childScan(HWND h,LPARAM lp){
        auto& p=*reinterpret_cast<Probe*>(lp);
        // Bounded native HWND enumeration, never recursively reading desktop
        // provider contents. EnumChildWindows already walks descendants.
        if(++p.children>160||p.nodes.size()>=32||GetTickCount64()>p.deadline)return FALSE;
        enumerateNode(h,p,true);return TRUE;
    }
    static BOOL CALLBACK scan(HWND h,LPARAM lp){
        auto& p=*reinterpret_cast<Probe*>(lp);
        if(GetTickCount64()>p.deadline||p.nodes.size()>=32)return FALSE;
        // Modern InputApp/TextInputHost often lives as a child's CoreWindow
        // beneath ApplicationFrameHost, invisible to a top-level-only scan.
        if(enumerateNode(h,p,false)){
            if(++p.roots<=16){p.children=0;EnumChildWindows(h,childScan,lp);}
        }
        return TRUE;
    }
    static CONTROLTYPEID controlType(IUIAutomationElement* e){CONTROLTYPEID t=0;if(e)e->get_CurrentControlType(&t);return t;}
    static FixedId fixedId(IUIAutomationElement* e){
        BSTR b=nullptr;FixedId id=FixedId::Other;
        if(e&&SUCCEEDED(e->get_CurrentAutomationId(&b))&&b)id=idKind(std::wstring(b,SysStringLen(b)));
        if(b)SysFreeString(b);return id;
    }
    static bool flag(IUIAutomationElement* e,PROPERTYID id){
        VARIANT v{};const bool yes=e&&SUCCEEDED(e->GetCurrentPropertyValue(id,&v))&&v.vt==VT_BOOL&&v.boolVal!=VARIANT_FALSE;
        VariantClear(&v);return yes;
    }
    static bool geometry(IUIAutomationElement* e,Box& b){
        BOOL off=TRUE;RECT r{};
        if(!e||FAILED(e->get_CurrentIsOffscreen(&off))||off||FAILED(e->get_CurrentBoundingRectangle(&r)))return false;
        b=box(r);return valid(b);
    }
    static bool geometryOK(const Probe& p,const Node& n,Box b){
        return usable(b,p.focus.owner,n.bounds,screenFor(b),dpi(n.window),false,GetForegroundWindow()==p.focus.fg,true,32);
    }
    static bool forbiddenBranch(IUIAutomationElement* e){
        auto id=fixedId(e);if(id==FixedId::Foreign||id==FixedId::Prediction)return true;
        auto t=controlType(e);
        return t==UIA_EditControlTypeId||t==UIA_DocumentControlTypeId||t==UIA_TabControlTypeId||
            t==UIA_ComboBoxControlTypeId||t==UIA_ToolBarControlTypeId||t==UIA_DataGridControlTypeId;
    }
    static bool cleanAncestry(Probe& p,IUIAutomationElement* leaf,IUIAutomationElement* root){
        if(!leaf||!root)return false;
        Ptr<IUIAutomationElement> parent;leaf->AddRef();parent.p=leaf;
        for(int depth=0;depth<12&&GetTickCount64()<p.deadline;++depth){
            if(forbiddenBranch(parent.p))return false;
            BOOL equal=FALSE;
            if(FAILED(p.u->CompareElements(parent.p,root,&equal)))return false;
            if(equal)return true;
            Ptr<IUIAutomationElement> next;
            if(FAILED(p.walker->GetParentElement(parent.p,next.put()))||!next)return false;
            auto q=next.p;q->AddRef();parent.put();parent.p=q;
        }
        return false;
    }
    static bool collectItems(Probe& p,IUIAutomationElement* e,std::vector<Item>& out,bool& foreign,int depth,int& visited){
        if(depth>2||visited>32||GetTickCount64()>p.deadline)return false;
        Ptr<IUIAutomationElement> kid;
        if(FAILED(p.walker->GetFirstChildElement(e,kid.put())))return false;
        while(kid){
            if(++visited>32||GetTickCount64()>p.deadline)return false;
            Box b{};
            if(geometry(kid.p,b)){
                if(forbiddenBranch(kid.p)){foreign=true;return false;}
                auto t=controlType(kid.p);
                const bool selected=flag(kid.p,UIA_IsSelectionItemPatternAvailablePropertyId);
                const bool item=t==UIA_ListItemControlTypeId||t==UIA_MenuItemControlTypeId||t==UIA_DataItemControlTypeId||
                    ((t==UIA_CustomControlTypeId||t==UIA_ButtonControlTypeId)&&selected);
                if(item){if(!selected)return false;out.push_back({b,true});if(out.size()>12)return false;}
                else if(t==UIA_GroupControlTypeId||t==UIA_PaneControlTypeId||t==UIA_CustomControlTypeId){
                    if(!collectItems(p,kid.p,out,foreign,depth+1,visited))return false;
                }else if(t==UIA_ButtonControlTypeId||t==UIA_CheckBoxControlTypeId||t==UIA_HyperlinkControlTypeId){
                    foreign=true;return false;
                }
            }
            Ptr<IUIAutomationElement> next;
            if(FAILED(p.walker->GetNextSiblingElement(kid.p,next.put())))return false;
            if(!next)break;
            auto q=next.p;q->AddRef();kid.put();kid.p=q;
        }
        return true;
    }
    static void inspect(Probe& p,const Node& n){
        if(GetTickCount64()>p.deadline||!visible(n.window))return;
        // A visible dedicated old View is much stronger than an application
        // popup; the old Host may stay alive all day, so never accept it alone.
        if(n.wc==WindowClass::LegacyView&&geometryOK(p,n,n.bounds)&&
           legacyVisible(n.process.host,n.wc,n.pair,n.bounds,p.focus.caret,dpi(n.window))){
            p.accept(n,n.bounds,90,2);p.row(n,n.bounds,0,FixedId::Other,0,2);
        }
        if(!p.u||!p.id)return;
        Ptr<IUIAutomationElement> root;
        if(FAILED(p.u->ElementFromHandle(n.window,root.put()))||!root){p.row(n,{},0,FixedId::Other,0,5);return;}
        // FindAll instead of only the first ID; a provider may have a hidden
        // stale template element earlier in the tree than the real list.
        Ptr<IUIAutomationElementArray> a;
        if(SUCCEEDED(root->FindAll(TreeScope_Subtree,p.id,a.put()))&&a){
            int count=0;if(SUCCEEDED(a->get_Length(&count))){
                for(int i=0;i<std::min(count,12)&&GetTickCount64()<p.deadline;++i){
                    Ptr<IUIAutomationElement> el;
                    if(FAILED(a->GetElement(i,el.put()))||!el)continue;
                    Box b{};const bool ok=geometry(el.p,b)&&geometryOK(p,n,b);
                    p.row(n,b,controlType(el.p),FixedId::Conversion,0,ok?1:4);
                    if(ok){p.accept(n,b,100,1);return;}
                }
            }
        }
        if(p.score>=90||n.process.host!=Host::Modern||!p.lists||!p.walker||!chinese(p.focus.lang)||!valid(p.focus.caret))return;
        // Unknown-ID modern fallback: tightly bounded horizontal selection
        // control near the true foreground caret, with real selectable item
        // metadata and no foreign edit/menu/tab/grid branch. This is not a
        // geometry-only "small window" heuristic.
        if(GetTickCount64()>=p.deadline)return;
        Ptr<IUIAutomationElementArray> list;
        if(FAILED(root->FindAll(TreeScope_Subtree,p.lists,list.put()))||!list){p.row(n,{},0,FixedId::Other,0,5);return;}
        int count=0;if(FAILED(list->get_Length(&count)))return;
        for(int i=0;i<std::min(count,12)&&GetTickCount64()<p.deadline;++i){
            Ptr<IUIAutomationElement> e;
            if(FAILED(list->GetElement(i,e.put()))||!e)continue;
            Box b{};const auto id=fixedId(e.p);const auto t=controlType(e.p);
            if(id==FixedId::Prediction||id==FixedId::Foreign||!geometry(e.p,b)||!geometryOK(p,n,b)||!closeCaret(b,p.focus.caret,dpi(n.window))){
                p.row(n,b,t,id,0,4);continue;
            }
            if(width(b)/dpi(n.window)<65||height(b)/dpi(n.window)>108)continue;
            const bool selection=t==UIA_ListControlTypeId||flag(e.p,UIA_IsSelectionPatternAvailablePropertyId);
            if(!selection||!cleanAncestry(p,e.p,root.p))continue;
            std::vector<Item> items;bool foreign=false;int visited=0;
            bool ok=collectItems(p,e.p,items,foreign,0,visited)&&compactCandidateRow(b,p.focus.caret,dpi(n.window),p.focus.lang,n.process.host,items,selection,foreign);
            p.row(n,b,t,id,(unsigned)items.size(),ok?3:4);
            if(ok)p.accept(n,b,60,3);
        }
    }
    static bool conditionInt(IUIAutomation* u,PROPERTYID key,long value,IUIAutomationCondition** out){
        VARIANT v{};v.vt=VT_I4;v.lVal=value;return SUCCEEDED(u->CreatePropertyCondition(key,v,out));
    }
    static DWORD WINAPI worker(void* arg){
        std::unique_ptr<std::shared_ptr<State>> hold(static_cast<std::shared_ptr<State>*>(arg));auto s=*hold;hold.reset();
        SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_BELOW_NORMAL);
        const bool com=SUCCEEDED(CoInitializeEx(nullptr,COINIT_MULTITHREADED));
        {
            Ptr<IUIAutomation> u;Ptr<IUIAutomationCondition> id,lists;
            Ptr<IUIAutomationTreeWalker> walker;
            if(com){
                HRESULT hr=CoCreateInstance(__uuidof(CUIAutomation8),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IUIAutomation),(void**)u.put());
                if(FAILED(hr))CoCreateInstance(__uuidof(CUIAutomation),nullptr,CLSCTX_INPROC_SERVER,__uuidof(IUIAutomation),(void**)u.put());
                if(u){
                    Ptr<IUIAutomation2> timeout;
                    if(SUCCEEDED(u->QueryInterface(__uuidof(IUIAutomation2),(void**)timeout.put()))&&timeout){
                        timeout->put_ConnectionTimeout(200);timeout->put_TransactionTimeout(250);
                    }
                    VARIANT v{};v.vt=VT_BSTR;v.bstrVal=SysAllocString(L"IME_Candidate_Window");
                    if(v.bstrVal){u->CreatePropertyCondition(UIA_AutomationIdPropertyId,v,id.put());VariantClear(&v);}
                    Ptr<IUIAutomationCondition> a,b,c,ab;
                    if(conditionInt(u.p,UIA_ControlTypePropertyId,UIA_ListControlTypeId,a.put())&&
                       conditionInt(u.p,UIA_ControlTypePropertyId,UIA_MenuControlTypeId,b.put())&&
                       conditionInt(u.p,UIA_ControlTypePropertyId,UIA_GroupControlTypeId,c.put())&&
                       SUCCEEDED(u->CreateOrCondition(a.p,b.p,ab.put())))
                        u->CreateOrCondition(ab.p,c.p,lists.put());
                    u->get_ControlViewWalker(walker.put());
                }
            }
            TrustCache trust;
            while(!s->stop.load()){
                WaitForSingleObject(s->ping,INFINITE);if(s->stop.load())break;
                HWND fg=nullptr,hint=nullptr;ULONGLONG ticket=0;unsigned layout=0;
                AcquireSRWLockShared(&s->lock);fg=s->ask;ticket=s->request;layout=s->layout;hint=s->eventHint;ReleaseSRWLockShared(&s->lock);
                Probe p;p.cache=&trust;p.u=u.p;p.id=id.p;p.lists=lists.p;p.walker=walker.p;
                p.focus=focusFor(fg);p.logging=s->diagnostics;p.report.lang=p.focus.lang;
                p.report.caret=valid(p.focus.caret);p.report.caretBox=p.focus.caret;
                p.deadline=GetTickCount64()+140;
                if(p.focus.fg==fg&&valid(p.focus.owner)&&p.focus.lang==layout&&GetForegroundWindow()==fg){
                    // Official native IME notifications serve only as a discovery
                    // hint. They cover IME child windows not exposed by the usual
                    // desktop scan; they do not by themselves prove conversion UI.
                    if(hint&&enumerateNode(hint,p,false,true)){p.children=0;EnumChildWindows(hint,childScan,reinterpret_cast<LPARAM>(&p));}
                    EnumWindows(scan,reinterpret_cast<LPARAM>(&p));
                    p.deadline=GetTickCount64()+680; // native discovery and COM have distinct budgets
                    // Prioritize dedicated candidate views and trusted children
                    // over potentially large persistent host roots.
                    std::stable_sort(p.nodes.begin(),p.nodes.end(),[](const Node& a,const Node& b){
                        const auto rank=[](const Node& n){return n.wc==WindowClass::LegacyView?0:n.wc==WindowClass::LegacyHost?1:
                            n.wc==WindowClass::ModernBridge?2:3;};
                        if(rank(a)!=rank(b))return rank(a)<rank(b);
                        return double(width(a.bounds))*height(a.bounds)<double(width(b.bounds))*height(b.bounds);
                    });
                    // Probes are serialized off the UI thread. Accept legacy
                    // geometry even if COM is unavailable and recover a trusted child.
                    for(const auto& n:p.nodes){
                        if(n.wc==WindowClass::LegacyView&&geometryOK(p,n,n.bounds)&&
                           legacyVisible(n.process.host,n.wc,n.pair,n.bounds,p.focus.caret,dpi(n.window))){
                            p.accept(n,n.bounds,90,2);p.row(n,n.bounds,0,FixedId::Other,0,2);
                        }
                    }
                    for(const auto& n:p.nodes){
                        if(s->stop.load()||GetTickCount64()>p.deadline||p.score>=90||GetForegroundWindow()!=fg)break;
                        inspect(p,n);
                    }
                }
                AcquireSRWLockExclusive(&s->lock);
                if(s->ask==fg&&s->request==ticket&&s->layout==layout){
                    s->foundFor=fg;s->host=p.foundHost;s->found=rect(p.result);s->findMode=p.mode;
                    s->stamp=GetTickCount64();
                    // Legacy HKL need not equal the real TSF input profile.
                    // Exact official ID / old dedicated View checks also run
                    // at low rate with other layouts. Compact-row inference
                    // remains strictly Chinese-layout and caret-gated.
                    s->interval=p.foundHost?130:cjk(layout)?(p.nodes.empty()?400:230):(s->diagnostics?400:(p.nodes.empty()?900:600));
                    if(s->diagnostics)s->debug=std::move(p.report);
                }
                ReleaseSRWLockExclusive(&s->lock);
            }
        }
        if(com)CoUninitialize();
        return 0;
    }
public:
    explicit NativeCandidates(bool diagnostics=false):diagnostics_(diagnostics){}
    ~NativeCandidates(){stop();}
    NativeCandidates(const NativeCandidates&)=delete;NativeCandidates& operator=(const NativeCandidates&)=delete;
    void stop(){clearHints();if(s){s->stop=true;SetEvent(s->ping);s.reset();}}
    bool sample(RECT& out){
        auto f=focusFor(GetForegroundWindow());HWND fg=f.fg;
        if(!f.fg||!valid(f.owner)){
            if(s){
                AcquireSRWLockExclusive(&s->lock);
                if(s->ask){s->ask=nullptr;++s->request;s->foundFor=nullptr;s->host=nullptr;s->layout=0;s->eventHint=nullptr;}
                ReleaseSRWLockExclusive(&s->lock);
            }
            clearHints();
            return false;
        }
        ensureHints();
        if(!s){
            auto ns=std::make_shared<State>();if(!ns->ping)return false;ns->diagnostics=diagnostics_;
            auto raw=new(std::nothrow) std::shared_ptr<State>(ns);if(!raw)return false;
            HANDLE th=CreateThread(nullptr,0,worker,raw,0,nullptr);
            if(!th){delete raw;return false;}CloseHandle(th);s=ns;
        }
        bool signal=false,found=false;HWND host=nullptr;unsigned mode=0;
        auto now=GetTickCount64();
        AcquireSRWLockExclusive(&s->lock);
        HWND hint=(hintedFor==fg&&now-hintedAt<5000)?hinted:nullptr;
        if(s->ask!=fg||s->layout!=f.lang){
            s->ask=fg;s->layout=f.lang;++s->request;s->foundFor=nullptr;s->host=nullptr;signal=true;
        }else if(now-s->stamp>=s->interval){signal=true;}
        if(hintChanged||hint!=s->eventHint){
            if(hint!=s->eventHint)++s->request; // invalidate in-flight old discovery
            // An IME-hide notification invalidates a snapshot rooted in
            // that same HWND. A new hint schedules a prompt fresh read.
            if(s->eventHint&&s->host==s->eventHint&&!hint){s->foundFor=nullptr;s->host=nullptr;}
            s->eventHint=hint;signal=true;hintChanged=false;
        }
        found=s->foundFor==fg&&s->host&&now-s->stamp<=650;
        if(found){out=s->found;host=s->host;mode=s->findMode;}
        ReleaseSRWLockExclusive(&s->lock);
        if(signal)SetEvent(s->ping);
        // Recheck physical native-window visibility, current foreground and
        // the caret after taking the asynchronous snapshot. A closed child
        // or old English-layout snapshot must not keep the cat perched.
        if(!found||!visibleFast(host)||GetForegroundWindow()!=fg)return false;
        if(mode==3&&!closeCaret(box(out),f.caret,dpi(host)))return false;
        return true;
    }
    bool diagnostic(ImeDiagnostic& out,ULONGLONG& stamp){
        if(!diagnostics_||!s)return false;
        AcquireSRWLockShared(&s->lock);
        const bool ready=s->stamp&&s->stamp!=stamp;
        if(ready){stamp=s->stamp;out=s->debug;}
        ReleaseSRWLockShared(&s->lock);return ready;
    }
};

// Optional owner-run local diagnostic only. The ordinary app never writes
// these records. No title/name/value/candidate text, PIDs, paths or key data.
inline int runDiagnostic(const std::wstring& outPath){
    std::wofstream log{std::filesystem::path(outPath),std::ios::trunc};
    if(!log)return 3;
    log<<L"CatCursor IME geometry diagnosis v2 (20 seconds, local only)\n";
    log<<L"Probe outcomes: 1 official conversion ID; 2 old candidate View; 3 compact modern selection row; 4 rejected; 5 provider absent or timeout.\n";
    log<<L"ID category: 0 other/unknown, 1 fixed IME_Candidate_Window, 2 fixed IME_Prediction_Window, 3 denied foreign panel.\n";
    log<<L"Host category: 0 untrusted, 1 legacy, 2 modern, 3 bridge. Unknown executable names are omitted.\n";
    NativeCandidates detector(true);ULONGLONG stamp=0;const auto origin=GetTickCount64();
    bool lastHit=false;unsigned hits=0;ULONGLONG lastGate=0;
    auto printBox=[&](Box b){log<<b.l<<L","<<b.t<<L","<<b.r<<L","<<b.b;};
    while(GetTickCount64()-origin<20000){
        MSG message{};while(PeekMessageW(&message,nullptr,0,0,PM_REMOVE)){TranslateMessage(&message);DispatchMessageW(&message);}
        RECT result{};const bool hit=detector.sample(result);hits+=hit;
        const auto elapsed=GetTickCount64()-origin;
        if(elapsed-lastGate>=1000||!lastGate){
            const auto f=focusFor(GetForegroundWindow());
            log<<L"layoutCJK="<<cjk(f.lang)<<L" lang="<<f.lang<<L" hasCaret="<<valid(f.caret)<<L"\n";
            lastGate=elapsed?elapsed:1;log.flush();
        }
        ImeDiagnostic d;
        if(detector.diagnostic(d,stamp)||hit!=lastHit){
            log<<L"sample="<<GetTickCount64()-origin<<L" result="<<hit<<L" lang="<<d.lang<<L" caret="<<d.caret;
            if(d.caret){log<<L" caret_rect=";printBox(d.caretBox);}
            if(hit){log<<L" rect=";printBox(box(result));}
            log<<L"\n";
            for(const auto& r:d.rows){
                log<<L"  class="<<r.cls<<L" exe="<<r.exe<<L" host="<<int(r.host)<<L" win=";printBox(r.window);
                log<<L" element=";printBox(r.element);
                log<<L" type="<<r.type<<L" id="<<int(r.id)<<L" items="<<r.items<<L" outcome="<<r.outcome<<L"\n";
            }
            lastHit=hit;log.flush();
        }
        Sleep(100);
    }
    detector.stop();log<<L"matched snapshots="<<hits<<L"\n";return 0;
}
}

