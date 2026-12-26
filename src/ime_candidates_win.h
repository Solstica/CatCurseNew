#pragma once
// Read-only metadata (and geometry-only UIA caret range): no Name/Value/HelpText/GetText, no input events,
// screenshots, registry changes, activation or cross-process injection.
#include <windows.h>
#include <dwmapi.h>
#include <objbase.h>
#include <oleauto.h>
#include <uiautomation.h>
#include <tlhelp32.h>
#include <appmodel.h>
#include <memory>
#include <atomic>
#include <new>
#include <unordered_map>
#include <vector>
#include <fstream>
#include <filesystem>
#include <iomanip>
#include "ime_candidate_policy.h"
#include "ime_caret_geometry.h"
#pragma comment(lib,"ole32.lib")
#pragma comment(lib,"oleaut32.lib")
#pragma comment(lib,"dwmapi.lib")
namespace catime {
template<class T> struct Ptr {
    T* p=nullptr;~Ptr(){if(p)p->Release();}
    Ptr()=default;Ptr(const Ptr&)=delete;Ptr& operator=(const Ptr&)=delete;
    Ptr(Ptr&& o) noexcept:p(o.p){o.p=nullptr;}
    Ptr& operator=(Ptr&& o) noexcept{if(this!=&o){if(p)p->Release();p=o.p;o.p=nullptr;}return *this;}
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
inline double monitorDpi(Box b,HWND fallback){
    const RECT r=rect(b);auto mon=MonitorFromRect(&r,MONITOR_DEFAULTTONULL);
    using Fn=HRESULT (WINAPI*)(HMONITOR,int,UINT*,UINT*);
    static Fn q=[](){HMODULE hm=LoadLibraryW(L"shcore.dll");return hm?reinterpret_cast<Fn>(GetProcAddress(hm,"GetDpiForMonitor")):nullptr;}();
    UINT x=96,y=96;if(q&&mon&&SUCCEEDED(q(mon,0,&x,&y))&&x)return x/96.;
    return dpi(fallback);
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
    const bool ok=QueryFullProcessImageNameW(p,0,path,&n)!=FALSE;
    wchar_t family[200]{};UINT32 familyLen=200;
    using PackageFn=LONG (WINAPI*)(HANDLE,UINT32*,PWSTR);
    static auto getFamily=reinterpret_cast<PackageFn>(GetProcAddress(GetModuleHandleW(L"kernel32.dll"),"GetPackageFamilyName"));
    const bool verifiedFamily=getFamily&&getFamily(p,&familyLen,family)==ERROR_SUCCESS;
    CloseHandle(p);
    UINT w=GetWindowsDirectoryW(win,1024);
    if(ok&&w>0&&w<1024){
        m.host=classifyHost(path,win,verifiedFamily?family:L"");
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
    unsigned caretSource=0,top=0,child=0,trustedPid=0,modernPid=0,legacyPid=0,framePid=0,nativeNodes=0,hiddenNative=0,farNative=0,
        untrusted=0,bridge=0,desktopRoots=0,desktopFail=0,uiRootFail=0,idSearch=0,idMissing=0,idCount=0,
        idRejected=0,structSearch=0,structCount=0,structRejected=0,noCaret=0,evtHint=0,uiMenuEvent=0,uiEventHook=0,noUi=0,timeout=0;
    unsigned selectedMode=0;bool virtualResult=false;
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
        unsigned findMode=0,layout=0,caretSource=0;
        bool virtualFound=false;
        HWND eventHint=nullptr; // only recent native IME-show/geometry HWND
        // MTA worker/UIA event handler only: retain a trusted conversion
        // sender for fresh geometry reads until native menu-close.
        std::vector<DWORD> trustedEventPids;
        IUIAutomationElement* menuElement=nullptr;HWND menuFg=nullptr;DWORD menuPid=0;
        ImeDiagnostic debug;
        ~State(){if(menuElement)menuElement->Release();if(ping)CloseHandle(ping);}
    };
    class ConversionEvents final : public IUIAutomationEventHandler {
        std::atomic<ULONG> refs{1};std::shared_ptr<State> state;
    public:
        explicit ConversionEvents(std::shared_ptr<State> s):state(std::move(s)){}
        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID id,void** out)override{
            if(!out)return E_POINTER;*out=nullptr;
            if(IsEqualIID(id,__uuidof(IUnknown))||IsEqualIID(id,__uuidof(IUIAutomationEventHandler))){
                *out=static_cast<IUIAutomationEventHandler*>(this);AddRef();return S_OK;
            }return E_NOINTERFACE;
        }
        ULONG STDMETHODCALLTYPE AddRef()override{return refs.fetch_add(1)+1;}
        ULONG STDMETHODCALLTYPE Release()override{auto n=refs.fetch_sub(1)-1;if(!n)delete this;return n;}
        HRESULT STDMETHODCALLTYPE HandleAutomationEvent(IUIAutomationElement* sender,EVENTID event)override{
            if(!sender||state->stop.load()||(event!=UIA_MenuOpenedEventId&&event!=UIA_MenuClosedEventId))return S_OK;
            int pid=0;
            if(FAILED(sender->get_CurrentProcessId(&pid))||pid<=0)return S_OK;
            AcquireSRWLockShared(&state->lock);
            const bool trusted=std::find(state->trustedEventPids.begin(),state->trustedEventPids.end(),DWORD(pid))!=state->trustedEventPids.end();
            ReleaseSRWLockShared(&state->lock);
            if(!trusted)return S_OK; // no property other than numeric PID on ordinary application menus
            BSTR ident=nullptr;FixedId id=FixedId::Other;
            if(SUCCEEDED(sender->get_CurrentAutomationId(&ident))&&ident)id=idKind(std::wstring(ident,SysStringLen(ident)));
            if(ident)SysFreeString(ident);
            if(event==UIA_MenuOpenedEventId&&id!=FixedId::Conversion&&id!=FixedId::CandidateHint)return S_OK;
            HWND fg=GetForegroundWindow();
            IUIAutomationElement* old=nullptr;
            if(event==UIA_MenuOpenedEventId){
                sender->AddRef();
                AcquireSRWLockExclusive(&state->lock);
                if(!state->stop.load()&&state->ask==fg){
                    old=state->menuElement;state->menuElement=sender;state->menuFg=fg;state->menuPid=DWORD(pid);
                    // prompt a fresh verified geometry read
                    sender=nullptr;
                }
                ReleaseSRWLockExclusive(&state->lock);
                if(sender)sender->Release();
            }else{
                AcquireSRWLockExclusive(&state->lock);
                if(state->menuPid==DWORD(pid)){
                    old=state->menuElement;state->menuElement=nullptr;state->menuFg=nullptr;state->menuPid=0;
                    // Do not continue displaying a closed virtual list.
                    if(state->virtualFound){state->foundFor=nullptr;state->host=nullptr;state->virtualFound=false;}
                    ++state->request;
                }
                ReleaseSRWLockExclusive(&state->lock);
            }
            if(old)old->Release();
            SetEvent(state->ping);return S_OK;
        }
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
        ULONGLONG pidsAt=0;std::vector<DWORD> known;
        ProcessMeta getPid(DWORD pid){
            if(!pid)return {};
            const auto now=GetTickCount64();
            auto i=entries.find(pid);
            if(i!=entries.end()&&i->second.expires>now)return i->second.value;
            if(entries.size()>=128)entries.clear();
            auto info=getProcessMeta(pid);entries[pid]={now+4500,info};return info;
        }
        ProcessMeta get(HWND h){DWORD pid=0;GetWindowThreadProcessId(h,&pid);return getPid(pid);}
        const std::vector<DWORD>& inputPids(){
            auto now=GetTickCount64();if(pidsAt&&now-pidsAt<3200)return known;
            pidsAt=now;known.clear();
            HANDLE h=CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS,0);
            if(h==INVALID_HANDLE_VALUE)return known;
            PROCESSENTRY32W item{sizeof(item)};
            if(Process32FirstW(h,&item))do{
                // Use only the small known basename set, don't store other
                // process names and never record PID or full paths.
                if(hostBasename(item.szExeFile)&&getPid(item.th32ProcessID).host!=Host::Untrusted)
                    known.push_back(item.th32ProcessID);
                if(known.size()>=16)break;
            }while(Process32NextW(h,&item));
            CloseHandle(h);return known;
        }
    };
    struct Node {
        HWND window=nullptr;Box bounds{};ProcessMeta process{};WindowClass wc=WindowClass::Other;
        bool pair=false;std::wstring cls;bool nativeVisible=false,nearbyNative=false,virtualNode=false;DWORD pid=0;
    };
    struct ElementRoot {Node node;Ptr<IUIAutomationElement> el;};
    struct Probe {
        IUIAutomation* u=nullptr;
        IUIAutomationCondition* id=nullptr,*lists=nullptr;
        IUIAutomationTreeWalker* walker=nullptr;
        TrustCache* cache=nullptr;
        Focus focus{};
        const std::vector<DWORD>* known=nullptr;
        HWND hint=nullptr;
        std::vector<Node> nodes;
        ImeDiagnostic report;
        bool logging=false;
        HWND foundHost=nullptr;
        Box result{};
        unsigned mode=0,score=0,caretSource=0;
        bool virtualFound=false;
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
        void accept(const Node& n,Box b,unsigned quality,unsigned mechanism,bool semantic=false){
            if(quality>score){
                score=quality;mode=mechanism;foundHost=n.window;result=b;
                virtualFound=semantic&&(!n.window||!n.nativeVisible||n.virtualNode);
            }
        }
    };
    static bool nearby(Box r,const Focus& f,double d){
        long m=static_cast<long>(180*d);
        return intersects(r,{f.owner.l-m,f.owner.t-m,f.owner.r+m,f.owner.b+m});
    }
    static bool enumerateNode(HWND h,Probe& p,bool child,bool hinted=false){
        if(child)++p.report.child;else ++p.report.top;
        if(!h)return false;
        auto cls=windowClass(h);auto wc=classifyWindow(cls);
        DWORD pid=0;GetWindowThreadProcessId(h,&pid);
        const bool known=p.known&&std::find(p.known->begin(),p.known->end(),pid)!=p.known->end();
        const auto st=GetWindowLongPtrW(h,GWL_STYLE),ex=GetWindowLongPtrW(h,GWL_EXSTYLE);
        if(!hinted&&!known&&wc==WindowClass::Other&&!(st&WS_POPUP)&&!(ex&(WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE|WS_EX_TOPMOST)))return false;
        auto meta=p.cache->getPid(pid);
        RECT r{};GetWindowRect(h,&r);const Box b=box(r);
        if(!trustedInput(meta.host)){
            ++p.report.untrusted;
            if(p.logging&&(wc==WindowClass::LegacyHost||wc==WindowClass::LegacyView||wc==WindowClass::LegacyRole||hinted))
                p.row({h,b,meta,wc,false,cls},{},0,FixedId::Other,0,4);
            if(!child&&meta.host==Host::Frame&&wc==WindowClass::Frame){++p.report.bridge;return true;}
            return false;
        }
        if(h==p.focus.fg)return false;
        const bool native=visible(h),nearbyNative=valid(b)&&nearby(b,p.focus,dpi(h));
        if(!native)++p.report.hiddenNative;if(!nearbyNative)++p.report.farNative;
        // Hidden/tiny host HWND may represent a visible UIA virtual element.
        // Keep trustworthy hosts for semantic queries, but not legacy geometry.
        if(p.nodes.size()<32){
            for(const auto& v:p.nodes)if(v.window==h)return true;
            HWND parent=GetParent(h);
            const bool pair=wc==WindowClass::LegacyView&&parent&&classifyWindow(windowClass(parent))==WindowClass::LegacyHost&&visible(parent);
            p.nodes.push_back({h,b,meta,wc,pair,std::move(cls),native,nearbyNative,false,pid});
            ++p.report.nativeNodes;
            if(p.logging)p.row(p.nodes.back(),{},0,FixedId::Other,0,!native?6:!nearbyNative?7:0);
        }
        return true;
    }
    static BOOL CALLBACK childScan(HWND h,LPARAM lp){
        auto& p=*reinterpret_cast<Probe*>(lp);
        if(++p.children>160||p.nodes.size()>=32||GetTickCount64()>p.deadline){++p.report.timeout;return FALSE;}
        enumerateNode(h,p,true);return TRUE;
    }
    static BOOL CALLBACK scan(HWND h,LPARAM lp){
        auto& p=*reinterpret_cast<Probe*>(lp);
        if(GetTickCount64()>p.deadline||p.nodes.size()>=32){++p.report.timeout;return FALSE;}
        if(enumerateNode(h,p,false)&&++p.roots<=16){
            p.children=0;EnumChildWindows(h,childScan,lp);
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
        return n.nativeVisible&&usable(b,p.focus.owner,n.bounds,screenFor(b),monitorDpi(b,p.focus.fg),false,GetForegroundWindow()==p.focus.fg,true,32);
    }
    static ProcessMeta elementProcess(Probe& p,IUIAutomationElement* e,DWORD* pidOut=nullptr){
        int pid=0;if(!e||FAILED(e->get_CurrentProcessId(&pid))||pid<=0)return {};
        if(pidOut)*pidOut=DWORD(pid);return p.cache->getPid(DWORD(pid));
    }
    static bool semanticOK(Probe& p,const Node& n,IUIAutomationElement* e,Box b){
        const bool provider=trustedInput(elementProcess(p,e).host);
        if(!provider){
            // Native path already established a trusted input HWND. Preserve
            // old exact-ID support if UIA uses a proxy provider rather than
            // reporting a trusted leaf PID, but only inside that visible native host.
            const bool nativeProxy=n.nativeVisible&&trustedInput(n.process.host)&&fixedId(e)==FixedId::Conversion&&geometryOK(p,n,b);
            if(!nativeProxy)return false;
        }
        return semanticGeometry(b,p.focus.owner,screenFor(b),monitorDpi(b,p.focus.fg),GetForegroundWindow()==p.focus.fg,provider||n.nativeVisible);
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
    static bool collectItems(Probe& p,IUIAutomationElement* e,std::vector<Item>& out,std::vector<Box>& accessories,
                             bool& foreign,int depth,int& visited,bool weakCandidateId,double dpiScale){
        if(depth>3||visited>44||GetTickCount64()>p.deadline)return false;
        Ptr<IUIAutomationElement> kid;
        if(FAILED(p.walker->GetFirstChildElement(e,kid.put())))return false;
        while(kid){
            if(++visited>44||GetTickCount64()>p.deadline)return false;
            Box b{};
            if(geometry(kid.p,b)){
                const auto id=fixedId(kid.p);const auto t=controlType(kid.p);
                const bool selected=flag(kid.p,UIA_IsSelectionItemPatternAvailablePropertyId);
                const bool item=t==UIA_ListItemControlTypeId||t==UIA_MenuItemControlTypeId||t==UIA_DataItemControlTypeId||
                    ((t==UIA_CustomControlTypeId||t==UIA_ButtonControlTypeId)&&selected);
                // Allow conventional small navigation/tools at the trailing
                // edge. The policy checks their size/alignment relative to
                // actual selectable candidates. Never treat generic buttons as candidates.
                if(t==UIA_ToolBarControlTypeId&&id!=FixedId::Prediction&&id!=FixedId::Foreign){
                    if(width(b)/dpiScale>200||height(b)/dpiScale>90||
                       !collectItems(p,kid.p,out,accessories,foreign,depth+1,visited,false,dpiScale))return false;
                }else if(forbiddenBranch(kid.p)){foreign=true;return false;}
                else if(item){
                    // A fixed/recognized candidate-specific list with proper
                    // control type can expose old listitem metadata without
                    // SelectionItem pattern; this remains geometry + caret gated.
                    if(!selected&&!(weakCandidateId&&(t==UIA_ListItemControlTypeId||t==UIA_DataItemControlTypeId)))return false;
                    out.push_back({b,true});if(out.size()>12)return false;
                }else if(t==UIA_GroupControlTypeId||t==UIA_PaneControlTypeId||t==UIA_CustomControlTypeId){
                    if(!collectItems(p,kid.p,out,accessories,foreign,depth+1,visited,weakCandidateId,dpiScale))return false;
                }else if(t==UIA_ButtonControlTypeId){accessories.push_back(b);if(accessories.size()>5)return false;}
                else if(t==UIA_CheckBoxControlTypeId||t==UIA_HyperlinkControlTypeId){foreign=true;return false;}
            }
            Ptr<IUIAutomationElement> next;
            if(FAILED(p.walker->GetNextSiblingElement(kid.p,next.put())))return false;
            if(!next)break;kid=std::move(next);
        }
        return true;
    }
    static void inspectElement(Probe& p,const Node& n,IUIAutomationElement* root,bool structures){
        if(!root||!p.u||GetTickCount64()>p.deadline)return;
        if(!structures){
            // Multiple conversion ID hits: don't stop at the first hidden one.
            ++p.report.idSearch;
            Ptr<IUIAutomationElementArray> a;
            if(!p.id||FAILED(root->FindAll(TreeScope_Subtree,p.id,a.put()))||!a){++p.report.idMissing;p.row(n,{},0,FixedId::Other,0,5);return;}
            int count=0;if(FAILED(a->get_Length(&count))||count<=0){++p.report.idMissing;p.row(n,{},0,FixedId::Other,0,8);return;}
            p.report.idCount+=unsigned(count);
            for(int i=0;i<std::min(count,12)&&GetTickCount64()<p.deadline;++i){
                Ptr<IUIAutomationElement> el;
                if(FAILED(a->GetElement(i,el.put()))||!el)continue;
                Box b{};const bool ok=geometry(el.p,b)&&semanticOK(p,n,el.p,b);
                p.row(n,b,controlType(el.p),FixedId::Conversion,0,ok?1:4);
                if(ok){p.accept(n,b,100,1,true);return;}++p.report.idRejected;
            }
            return;
        }
        if(n.process.host!=Host::Modern||!p.lists||!p.walker||!chinese(p.focus.lang))return;
        if(!valid(p.focus.caret)){++p.report.noCaret;p.row(n,{},0,FixedId::Other,0,9);return;}
        // A compact focused edit rectangle (not an actual caret) may be used
        // only with a real IME native hint from this same verified provider.
        if(p.caretSource==4){
            DWORD hintPid=0;GetWindowThreadProcessId(p.hint,&hintPid);
            if(!p.hint||hintPid!=n.pid)return;
        }
        ++p.report.structSearch;
        Ptr<IUIAutomationElementArray> list;
        if(FAILED(root->FindAll(TreeScope_Subtree,p.lists,list.put()))||!list){p.row(n,{},0,FixedId::Other,0,5);return;}
        int count=0;if(FAILED(list->get_Length(&count))||count<=0){p.row(n,{},0,FixedId::Other,0,10);return;}
        p.report.structCount+=unsigned(count);
        for(int i=0;i<std::min(count,16)&&GetTickCount64()<p.deadline;++i){
            Ptr<IUIAutomationElement> e;
            if(FAILED(list->GetElement(i,e.put()))||!e)continue;
            Box b{};const auto id=fixedId(e.p);const auto t=controlType(e.p);
            if(id==FixedId::Prediction||id==FixedId::Foreign||!geometry(e.p,b)||!semanticOK(p,n,e.p,b)||
                !closeCaret(b,p.focus.caret,monitorDpi(b,p.focus.fg))){
                ++p.report.structRejected;p.row(n,b,t,id,0,4);continue;
            }
            const double ds=monitorDpi(b,p.focus.fg);
            if(width(b)/ds<65||width(b)/ds>1250||height(b)/ds>108){
                ++p.report.structRejected;p.row(n,b,t,id,0,7);continue;
            }
            const bool candidateId=id==FixedId::CandidateHint;
            const bool selection=t==UIA_ListControlTypeId||flag(e.p,UIA_IsSelectionPatternAvailablePropertyId)||candidateId;
            if(!selection||!cleanAncestry(p,e.p,root)){++p.report.structRejected;p.row(n,b,t,id,0,4);continue;}
            std::vector<Item> items;std::vector<Box> accessories;bool foreign=false;int visited=0;
            bool ok=collectItems(p,e.p,items,accessories,foreign,0,visited,candidateId,ds)&&
                    compactCandidateRow(b,p.focus.caret,ds,p.focus.lang,n.process.host,items,selection,foreign,accessories);
            p.row(n,b,t,id,(unsigned)items.size(),ok?3:4);
            if(ok)p.accept(n,b,60,3,true);else ++p.report.structRejected;
        }
    }
    static void inspectNative(Probe& p,const Node& n,std::vector<ElementRoot>& roots){
        if(GetTickCount64()>p.deadline||!p.u)return;
        Ptr<IUIAutomationElement> r;
        if(FAILED(p.u->ElementFromHandle(n.window,r.put()))||!r){++p.report.uiRootFail;p.row(n,{},0,FixedId::Other,0,5);return;}
        inspectElement(p,n,r.p,false);roots.push_back({n,std::move(r)});
    }
    static bool conditionInt(IUIAutomation* u,PROPERTYID key,long value,IUIAutomationCondition** out){
        VARIANT v{};v.vt=VT_I4;v.lVal=value;return SUCCEEDED(u->CreatePropertyCondition(key,v,out));
    }
    static bool buildPidCondition(Probe& p,bool includeFrames,Ptr<IUIAutomationCondition>& out){
        if(!p.known)return false;
        for(DWORD pid:*p.known){
            auto h=p.cache->getPid(pid).host;if(!trustedInput(h)&&!(includeFrames&&h==Host::Frame))continue;
            Ptr<IUIAutomationCondition> one;
            if(!conditionInt(p.u,UIA_ProcessIdPropertyId,long(pid),one.put()))continue;
            if(!out)out=std::move(one);
            else {Ptr<IUIAutomationCondition> next;if(SUCCEEDED(p.u->CreateOrCondition(out.p,one.p,next.put())))out=std::move(next);}
        }
        return bool(out);
    }
    static bool addDesktopRoot(Probe& p,IUIAutomationElement* el,std::vector<ElementRoot>& roots){
        DWORD pid=0;auto meta=elementProcess(p,el,&pid);if(!trustedInput(meta.host))return false;
        Box b{};geometry(el,b);
        UIA_HWND native=nullptr;el->get_CurrentNativeWindowHandle(&native);
        HWND h=reinterpret_cast<HWND>(native);
        std::wstring cls=h?windowClass(h):L"<virtual-input-provider>";
        Node n{h,b,meta,classifyWindow(cls),false,cls,h&&visible(h),nearby(b,p.focus,monitorDpi(b,p.focus.fg)),true,pid};
        // The exact same COM root can appear in both native and desktop traversal.
        for(auto& prior:roots){BOOL same=FALSE;if(SUCCEEDED(p.u->CompareElements(prior.el.p,el,&same))&&same)return false;}
        ++p.report.desktopRoots;p.row(n,b,controlType(el),fixedId(el),0,11);
        // This element may itself be the conversion list rather than a window.
        if(fixedId(el)==FixedId::Conversion&&semanticOK(p,n,el,b)){p.accept(n,b,100,1,true);++p.report.idCount;}
        else inspectElement(p,n,el,false);
        Ptr<IUIAutomationElement> keep;el->AddRef();keep.p=el;
        roots.push_back({std::move(n),std::move(keep)});return true;
    }
    static void desktopRoots(Probe& p,std::vector<ElementRoot>& roots){
        if(!p.u||!p.known||p.known->empty()||GetTickCount64()>=p.deadline)return;
        Ptr<IUIAutomationCondition> any,input;
        if(!buildPidCondition(p,true,any)||!buildPidCondition(p,false,input))return;
        Ptr<IUIAutomationElement> desktop;
        if(FAILED(p.u->GetRootElement(desktop.put()))||!desktop){++p.report.desktopFail;return;}
        Ptr<IUIAutomationElementArray> a;
        // IMPORTANT: only direct desktop children. Never search the entire
        // desktop descendants (which could visit ordinary documents/pages).
        if(FAILED(desktop->FindAll(TreeScope_Children,any.p,a.put()))||!a){++p.report.desktopFail;return;}
        int count=0;if(FAILED(a->get_Length(&count))){++p.report.desktopFail;return;}
        if(!count)++p.report.desktopFail;
        for(int i=0;i<std::min(count,20)&&roots.size()<20&&GetTickCount64()<p.deadline&&p.score<100;++i){
            Ptr<IUIAutomationElement> e;if(FAILED(a->GetElement(i,e.put()))||!e)continue;
            DWORD pid=0;const auto meta=elementProcess(p,e.p,&pid);
            if(trustedInput(meta.host)){addDesktopRoot(p,e.p,roots);continue;}
            if(meta.host!=Host::Frame)continue;
            ++p.report.bridge;
            Ptr<IUIAutomationElementArray> kids;
            // Only verified process IDs directly under the trusted frame.
            if(SUCCEEDED(e->FindAll(TreeScope_Children,input.p,kids.put()))&&kids){
                int nc=0;if(SUCCEEDED(kids->get_Length(&nc)))
                    for(int j=0;j<std::min(nc,12)&&p.score<100&&GetTickCount64()<p.deadline;++j){
                        Ptr<IUIAutomationElement> ch;
                        if(SUCCEEDED(kids->GetElement(j,ch.put()))&&ch)addDesktopRoot(p,ch.p,roots);
                    }
            }
            // Some Win11 frame bridges insert extra UIA layers. The deeper
            // query is exact conversion ID AND verified input PID, and scoped
            // only to this trusted system frame (never the desktop).
            if(p.id&&p.score<100&&GetTickCount64()<p.deadline){
                Ptr<IUIAutomationCondition> both;
                Ptr<IUIAutomationElementArray> matches;
                if(SUCCEEDED(p.u->CreateAndCondition(input.p,p.id,both.put()))&&
                    SUCCEEDED(e->FindAll(TreeScope_Subtree,both.p,matches.put()))&&matches){
                    int nc=0;if(SUCCEEDED(matches->get_Length(&nc)))
                        for(int j=0;j<std::min(nc,8)&&p.score<100&&GetTickCount64()<p.deadline;++j){
                            Ptr<IUIAutomationElement> ch;
                            if(SUCCEEDED(matches->GetElement(j,ch.put()))&&ch)addDesktopRoot(p,ch.p,roots);
                        }
                }
            }
        }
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
                    Ptr<IUIAutomationCondition> a,b,c,d,e,ab,abc,abcd;
                    if(conditionInt(u.p,UIA_ControlTypePropertyId,UIA_ListControlTypeId,a.put())&&
                       conditionInt(u.p,UIA_ControlTypePropertyId,UIA_MenuControlTypeId,b.put())&&
                       conditionInt(u.p,UIA_ControlTypePropertyId,UIA_GroupControlTypeId,c.put())&&
                       conditionInt(u.p,UIA_ControlTypePropertyId,UIA_PaneControlTypeId,d.put())&&
                       conditionInt(u.p,UIA_ControlTypePropertyId,UIA_CustomControlTypeId,e.put())&&
                       SUCCEEDED(u->CreateOrCondition(a.p,b.p,ab.put()))&&
                       SUCCEEDED(u->CreateOrCondition(ab.p,c.p,abc.put()))&&
                       SUCCEEDED(u->CreateOrCondition(abc.p,d.p,abcd.put())))
                        u->CreateOrCondition(abcd.p,e.p,lists.put());
                    u->get_ControlViewWalker(walker.put());
                }
            }
            TrustCache trust;
            Ptr<IUIAutomationElement> eventDesktop;Ptr<IUIAutomationEventHandler> menuHandler;
            bool menuOpen=false,menuClose=false;
            if(u&&SUCCEEDED(u->GetRootElement(eventDesktop.put()))&&eventDesktop){
                menuHandler.p=new(std::nothrow) ConversionEvents(s);
                if(menuHandler){
                    menuOpen=SUCCEEDED(u->AddAutomationEventHandler(UIA_MenuOpenedEventId,eventDesktop.p,TreeScope_Subtree,nullptr,menuHandler.p));
                    menuClose=SUCCEEDED(u->AddAutomationEventHandler(UIA_MenuClosedEventId,eventDesktop.p,TreeScope_Subtree,nullptr,menuHandler.p));
                }
            }
            while(!s->stop.load()){
                WaitForSingleObject(s->ping,INFINITE);if(s->stop.load())break;
                HWND fg=nullptr,hint=nullptr;ULONGLONG ticket=0;unsigned layout=0;
                AcquireSRWLockShared(&s->lock);fg=s->ask;ticket=s->request;layout=s->layout;hint=s->eventHint;ReleaseSRWLockShared(&s->lock);
                Probe p;p.cache=&trust;p.u=u.p;p.id=id.p;p.lists=lists.p;p.walker=walker.p;
                p.focus=focusFor(fg);p.logging=s->diagnostics;p.report.lang=p.focus.lang;p.hint=hint;
                p.report.evtHint=hint?1:0;p.report.noUi=u?0:1;
                p.caretSource=valid(p.focus.caret)?1:0;
                p.known=&trust.inputPids();p.report.trustedPid=(unsigned)p.known->size();
                std::vector<DWORD> trustedMenu;
                for(auto pid:*p.known){
                    auto h=trust.getPid(pid).host;
                    if(h==Host::Modern)++p.report.modernPid;
                    if(h==Host::Legacy)++p.report.legacyPid;
                    if(h==Host::Frame)++p.report.framePid;
                    if(trustedInput(h))trustedMenu.push_back(pid);
                }
                Ptr<IUIAutomationElement> menu;
                AcquireSRWLockExclusive(&s->lock);
                s->trustedEventPids=std::move(trustedMenu);
                if(s->menuFg==fg&&s->menuElement){
                    menu.p=s->menuElement;menu.p->AddRef();
                }
                ReleaseSRWLockExclusive(&s->lock);
                p.report.uiEventHook=(menuOpen?1u:0u)|(menuClose?2u:0u);
                p.report.uiMenuEvent=menu?1u:0u;
                p.deadline=GetTickCount64()+160;
                if(p.focus.fg==fg&&valid(p.focus.owner)&&p.focus.lang==layout&&GetForegroundWindow()==fg){
                    if(hint&&enumerateNode(hint,p,false,true)){p.children=0;EnumChildWindows(hint,childScan,reinterpret_cast<LPARAM>(&p));}
                    EnumWindows(scan,reinterpret_cast<LPARAM>(&p));
                    // Prefer dedicated views and actual on-screen child windows.
                    std::stable_sort(p.nodes.begin(),p.nodes.end(),[](const Node& a,const Node& b){
                        const auto rank=[](const Node& n){return (n.nativeVisible?0:10)+(n.wc==WindowClass::LegacyView?0:n.wc==WindowClass::LegacyHost?1:n.wc==WindowClass::ModernBridge?2:3);};
                        if(rank(a)!=rank(b))return rank(a)<rank(b);
                        return double(width(a.bounds))*height(a.bounds)<double(width(b.bounds))*height(b.bounds);
                    });
                    for(const auto& n:p.nodes){
                        if(n.wc==WindowClass::LegacyView&&geometryOK(p,n,n.bounds)&&
                           legacyVisible(n.process.host,n.wc,n.pair,n.bounds,p.focus.caret,monitorDpi(n.bounds,fg))){
                            p.accept(n,n.bounds,90,2);p.row(n,n.bounds,0,FixedId::Other,0,2);
                        }
                    }
                    std::vector<ElementRoot> roots;
                    // A real UIA candidate MenuOpened sender can be nested
                    // under another provider without a discoverable HWND.
                    // Revalidate its process/ID and current geometry on every scan.
                    p.deadline=GetTickCount64()+280;
                    if(p.score<90&&menu&&GetForegroundWindow()==fg)addDesktopRoot(p,menu.p,roots);
                    p.deadline=GetTickCount64()+420;
                    for(const auto& n:p.nodes){
                        if(s->stop.load()||GetTickCount64()>p.deadline||p.score>=90||GetForegroundWindow()!=fg||roots.size()>=12)break;
                        inspectNative(p,n,roots);
                    }
                    // Desktop route has its own deadline, so a slow hidden
                    // native host cannot permanently starve it.
                    if(p.score<90&&!s->stop.load()&&GetForegroundWindow()==fg){
                        p.deadline=GetTickCount64()+620;desktopRoots(p,roots);
                    }
                    if(p.score<90&&!s->stop.load()&&GetForegroundWindow()==fg&&chinese(layout)){
                        if(!valid(p.focus.caret)&&u){
                            // Only the geometry of the active focused range;
                            // never read text, inspect selection content or send keys.
                            const auto evidence=queryUiaCaret(u.p,fg,p.focus.owner,dpi(fg),GetTickCount64()+480);
                            if(valid(evidence.bounds)&&(evidence.source!=4||hint)){p.focus.caret=evidence.bounds;p.caretSource=evidence.source;}
                        }
                        if(!valid(p.focus.caret))++p.report.noCaret;
                        else{
                            p.deadline=GetTickCount64()+520;
                            for(auto& r:roots){
                                if(s->stop.load()||GetTickCount64()>p.deadline||GetForegroundWindow()!=fg||p.score)break;
                                inspectElement(p,r.node,r.el.p,true);
                            }
                        }
                    }
                }
                p.report.caret=valid(p.focus.caret);p.report.caretBox=p.focus.caret;p.report.caretSource=p.caretSource;
                p.report.selectedMode=p.mode;p.report.virtualResult=p.virtualFound;
                AcquireSRWLockExclusive(&s->lock);
                if(s->ask==fg&&s->request==ticket&&s->layout==layout){
                    s->foundFor=fg;s->host=p.foundHost;s->found=rect(p.result);s->findMode=p.mode;s->caretSource=p.caretSource;s->virtualFound=p.virtualFound;
                    s->stamp=GetTickCount64();
                    // Legacy HKL need not equal the real TSF input profile.
                    // Exact official ID / old dedicated View checks also run
                    // at low rate with other layouts. Compact-row inference
                    // remains strictly Chinese-layout and caret-gated.
                    s->interval=p.score?130:cjk(layout)?(p.nodes.empty()?400:230):(s->diagnostics?400:(p.nodes.empty()?900:600));
                    if(s->diagnostics)s->debug=std::move(p.report);
                }
                ReleaseSRWLockExclusive(&s->lock);
            }
            if(menuOpen)u->RemoveAutomationEventHandler(UIA_MenuOpenedEventId,eventDesktop.p,menuHandler.p);
            if(menuClose)u->RemoveAutomationEventHandler(UIA_MenuClosedEventId,eventDesktop.p,menuHandler.p);
            // Release any retained UIA sender on this MTA thread before COM teardown.
            IUIAutomationElement* leftover=nullptr;
            AcquireSRWLockExclusive(&s->lock);leftover=s->menuElement;s->menuElement=nullptr;s->menuFg=nullptr;s->menuPid=0;
            s->trustedEventPids.clear();ReleaseSRWLockExclusive(&s->lock);
            if(leftover)leftover->Release();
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
                if(s->ask){s->ask=nullptr;++s->request;s->foundFor=nullptr;s->host=nullptr;s->virtualFound=false;s->layout=0;s->eventHint=nullptr;}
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
        bool signal=false,found=false,semantic=false;HWND host=nullptr;unsigned mode=0,caretSource=0;
        auto now=GetTickCount64();
        AcquireSRWLockExclusive(&s->lock);
        HWND hint=(hintedFor==fg&&now-hintedAt<5000)?hinted:nullptr;
        if(s->ask!=fg||s->layout!=f.lang){
            s->ask=fg;s->layout=f.lang;++s->request;s->foundFor=nullptr;s->host=nullptr;s->virtualFound=false;signal=true;
        }else if(now-s->stamp>=s->interval){signal=true;}
        if(hintChanged||hint!=s->eventHint){
            if(hint!=s->eventHint)++s->request; // invalidate in-flight old discovery
            // An IME-hide notification invalidates a snapshot rooted in
            // that same HWND. A new hint schedules a prompt fresh read.
            if(s->eventHint&&!hint&&(s->host==s->eventHint||s->virtualFound)){s->foundFor=nullptr;s->host=nullptr;s->virtualFound=false;}
            s->eventHint=hint;signal=true;hintChanged=false;
        }
        found=s->foundFor==fg&&(s->host||s->virtualFound)&&now-s->stamp<=(s->virtualFound?900:800);
        if(found){out=s->found;host=s->host;mode=s->findMode;caretSource=s->caretSource;semantic=s->virtualFound;}
        ReleaseSRWLockExclusive(&s->lock);
        if(signal)SetEvent(s->ping);
        // Recheck physical native-window visibility, current foreground and
        // the caret after taking the asynchronous snapshot. A closed child
        // or old English-layout snapshot must not keep the cat perched.
        if(!found||(!semantic&&!visibleFast(host))||GetForegroundWindow()!=fg)return false;
        if(mode==3&&caretSource==1&&!closeCaret(box(out),f.caret,monitorDpi(box(out),fg)))return false;
        // UIA-derived caret/virtual-root snapshots are refreshed off thread,
        // invalidated on foreground/layout change and never read on the UI thread.
        if(mode==3&&caretSource==4&&!hinted)return false;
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
    log<<L"CatCursor IME geometry diagnosis v3 (20 seconds, local only)\n";
    log<<L"Probe outcomes: 1 official conversion ID; 2 old candidate View; 3 compact modern selection row; 4 rejected; 5 provider absent/timeout; 6 hidden native proxy; 7 geometry rejected; 8 exact ID absent; 9 no safe caret; 10 no list; 11 trusted desktop UIA child.\n";
    log<<L"ID category: 0 other/unknown, 1 fixed IME_Candidate_Window, 2 fixed IME_Prediction_Window, 3 denied foreign panel, 4 nonstandard candidate alias (weak only).\n";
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
            log<<L" caretSource="<<d.caretSource;
            if(d.caret){log<<L" caret_rect=";printBox(d.caretBox);}
            if(hit){log<<L" rect=";printBox(box(result));}
            log<<L"\n";
            log<<L"  stages nativeTop="<<d.top<<L" nativeChild="<<d.child<<L" knownInputPids="<<d.trustedPid
               <<L" modernPid="<<d.modernPid<<L" legacyPid="<<d.legacyPid<<L" framePid="<<d.framePid<<L" trustedNodes="<<d.nativeNodes<<L" hiddenProxy="<<d.hiddenNative<<L" farProxy="<<d.farNative
               <<L" untrusted="<<d.untrusted<<L" bridge="<<d.bridge<<L" imeEventHint="<<d.evtHint
               <<L" uiMenuHook="<<d.uiEventHook<<L" uiMenuSender="<<d.uiMenuEvent<<L" desktopRoots="<<d.desktopRoots<<L" desktopEmptyOrFail="<<d.desktopFail<<L" nativeUiRootFail="<<d.uiRootFail
               <<L" exactSearch="<<d.idSearch<<L" exactAbsentOrFail="<<d.idMissing<<L" exactCount="<<d.idCount
               <<L" exactGeometryOrTrustReject="<<d.idRejected<<L" noCaret="<<d.noCaret
               <<L" rowSearch="<<d.structSearch<<L" rowCount="<<d.structCount<<L" rowReject="<<d.structRejected
               <<L" noUi="<<d.noUi<<L" limits="<<d.timeout<<L" method="<<d.selectedMode<<L" virtual="<<d.virtualResult<<L"\n";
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

