#pragma once
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <uiautomationclient.h>
#include <oleauto.h>
#include <cmath>
#include <limits>
#include "ime_candidate_policy.h"

namespace catime {
struct CaretEvidence {Box bounds{};int source=0;};

namespace caret_geometry_detail {
template<class T> class Ref {
    T* p_=nullptr;
public:
    Ref()=default;
    Ref(const Ref&)=delete;
    Ref& operator=(const Ref&)=delete;
    ~Ref(){if(p_)p_->Release();}
    T* get()const{return p_;}
    T* operator->()const{return p_;}
    explicit operator bool()const{return p_!=nullptr;}
    T** put(){if(p_)p_->Release();p_=nullptr;return &p_;}
    void swap(Ref& x){T* t=p_;p_=x.p_;x.p_=t;}
};
inline bool before(ULONGLONG deadline){return GetTickCount64()<deadline;}
inline bool inOwner(Box b,Box owner,double dpi) {
    if(!valid(b)||!valid(owner)||!std::isfinite(dpi)||dpi<=0||dpi>8)return false;
    const long m=static_cast<long>(3*dpi+1);
    return b.l>=owner.l-m&&b.r<=owner.r+m&&b.t>=owner.t-m&&b.b<=owner.b+m;
}
inline Box boundedRect(double x,double y,double w,double h,Box owner,double dpi,double maxW) {
    if(!std::isfinite(x)||!std::isfinite(y)||!std::isfinite(w)||!std::isfinite(h)||w<0||h<=0||
       !std::isfinite(dpi)||dpi<=0||dpi>8||w/dpi>maxW||h/dpi<5||h/dpi>80)return {};
    // Coordinates are screen pixels, including negative monitor origins.
    constexpr double maxCoord=10000000.;
    if(std::abs(x)>maxCoord||std::abs(y)>maxCoord||std::abs(x+w)>maxCoord||std::abs(y+h)>maxCoord)return {};
    const long l=static_cast<long>(std::floor(x)),t=static_cast<long>(std::floor(y));
    const long r=static_cast<long>(std::ceil(x+w)),b=static_cast<long>(std::ceil(y+h));
    Box result{l,t,std::max(l+1,r),b};
    return inOwner(result,owner,dpi)?result:Box{};
}
inline Box rangeBounds(IUIAutomationTextRange* range,Box owner,double dpi,double maxW,ULONGLONG deadline){
    if(!range||!before(deadline))return {};
    SAFEARRAY* a=nullptr;
    HRESULT hr=range->GetBoundingRectangles(&a);
    if(FAILED(hr)||!a){if(a)SafeArrayDestroy(a);return {};}
    Box result{};
    // One visible rectangle only. A provider that unexpectedly expands a
    // character to a line/page never qualifies as local caret geometry.
    LONG lo=0,hi=-1;
    VARTYPE vt=VT_EMPTY;
    if(before(deadline)&&SafeArrayGetDim(a)==1&&SafeArrayGetElemsize(a)==sizeof(double)&&
       SUCCEEDED(SafeArrayGetVartype(a,&vt))&&vt==VT_R8&&
       SUCCEEDED(SafeArrayGetLBound(a,1,&lo))&&SUCCEEDED(SafeArrayGetUBound(a,1,&hi))&&
       static_cast<long long>(hi)-lo==3){
        double* data=nullptr;
        if(SUCCEEDED(SafeArrayAccessData(a,reinterpret_cast<void**>(&data)))){
            if(data)result=boundedRect(data[0],data[1],data[2],data[3],owner,dpi,maxW);
            SafeArrayUnaccessData(a);
        }
    }
    SafeArrayDestroy(a);
    return before(deadline)?result:Box{};
}
inline Box neighbor(IUIAutomationTextRange* base,bool next,Box owner,double dpi,ULONGLONG deadline){
    Ref<IUIAutomationTextRange> copy;
    if(!before(deadline)||FAILED(base->Clone(copy.put()))||!copy||!before(deadline))return {};
    int moved=0;
    if(FAILED(copy->MoveEndpointByUnit(next?TextPatternRangeEndpoint_End:TextPatternRangeEndpoint_Start,
            TextUnit_Character,next?1:-1,&moved))||moved!=(next?1:-1))return {};
    return rangeBounds(copy.get(),owner,dpi,45.,deadline);
}
inline Box adjacentEvidence(Box prev,Box next,double dpi,Box owner){
    if(!valid(prev))return next;
    if(!valid(next))return prev;
    // Same line, neighboring glyphs only. Avoid taking a giant union at a
    // wrap, bidirectional run or a provider's distant rectangle.
    const double vertical=std::abs((prev.t+prev.b)*.5-(next.t+next.b)*.5)/dpi;
    const double gap=std::max<long>({0,prev.l-next.r,next.l-prev.r})/dpi;
    if(vertical>12||gap>12)return {};
    Box b{std::min(prev.l,next.l),std::min(prev.t,next.t),std::max(prev.r,next.r),std::max(prev.b,next.b)};
    return width(b)/dpi<=90&&inOwner(b,owner,dpi)?b:Box{};
}
inline bool focusStill(HWND root){return root&&IsWindow(root)&&IsWindowVisible(root)&&!IsIconic(root)&&
    GetAncestor(GetForegroundWindow(),GA_ROOT)==root;}
inline bool focusedBelongs(IUIAutomation* u,IUIAutomationElement* e,HWND root,ULONGLONG deadline){
    if(!before(deadline)||!u||!e||!focusStill(root))return false;
    DWORD rootPid=0;GetWindowThreadProcessId(root,&rootPid);if(!rootPid)return false;
    int elementPid=0;
    if(FAILED(e->get_CurrentProcessId(&elementPid))||!before(deadline)||elementPid<=0)return false;
    const bool pidMatches=static_cast<DWORD>(elementPid)==rootPid;
    BOOL focus=FALSE,off=TRUE,enabled=FALSE;
    if(FAILED(e->get_CurrentHasKeyboardFocus(&focus))||!focus||!before(deadline)||
       FAILED(e->get_CurrentIsOffscreen(&off))||off||!before(deadline)||
       FAILED(e->get_CurrentIsEnabled(&enabled))||!enabled)return false;
    Ref<IUIAutomationTreeWalker> raw;
    if(!before(deadline)||FAILED(u->get_RawViewWalker(raw.put()))||!raw)return false;
    Ref<IUIAutomationElement> parent;
    IUIAutomationElement* cur=e;
    bool linked=false;
    for(int i=0;i<20&&cur&&before(deadline);++i){
        BOOL password=TRUE;
        if(FAILED(cur->get_CurrentIsPassword(&password))||password||!before(deadline))return false;
        UIA_HWND native{};
        if(SUCCEEDED(cur->get_CurrentNativeWindowHandle(&native))&&native){
            HWND h=reinterpret_cast<HWND>(native);
            if(!IsWindow(h)||GetAncestor(h,GA_ROOT)!=root)return false;
            linked=true;
            if(h==root)return before(deadline)&&focusStill(root);
            // Same root established. Continue the ancestry for password flags.
        }
        Ref<IUIAutomationElement> next;
        if(!before(deadline)||FAILED(raw->GetParentElement(cur,next.put())))return false;
        if(!next)return before(deadline)&&focusStill(root)&&(linked||pidMatches);
        parent.swap(next);cur=parent.get();
    }
    // Bounded ancestry; same root/PID must have been observed, and failure
    // from timeout must not promote a guessed rectangle.
    return before(deadline)&&focusStill(root)&&(linked||pidMatches);
}
} // namespace caret_geometry_detail

// Worker-thread only. This method asks the *focused* provider for its real
// caret and rectangle geometry, never for any text or textual properties.
// It modifies only ephemeral client-side cloned TextRange endpoints.
inline CaretEvidence queryUiaCaret(IUIAutomation* u,HWND foreground,Box owner,double dpi,ULONGLONG deadline){
    using namespace caret_geometry_detail;
    if(!u||!foreground||!valid(owner)||!std::isfinite(dpi)||dpi<=0||dpi>8||!before(deadline))return {};
    HWND root=GetAncestor(foreground,GA_ROOT);
    if(!focusStill(root))return {};
    wchar_t rootClass[160]{};
    if(!GetClassNameW(root,rootClass,160))return {};
    const auto wc=classifyWindow(rootClass);
    if(wc==WindowClass::LegacyHost||wc==WindowClass::LegacyView||
       wc==WindowClass::LegacyRole||wc==WindowClass::ModernBridge)return {};
    Ref<IUIAutomationElement> e;
    if(FAILED(u->GetFocusedElement(e.put()))||!e||!focusedBelongs(u,e.get(),root,deadline))return {};
    CONTROLTYPEID ct=0;
    if(!before(deadline)||FAILED(e->get_CurrentControlType(&ct))||
       (ct!=UIA_EditControlTypeId&&ct!=UIA_DocumentControlTypeId))return {};
    auto finish=[&](Box b,int source)->CaretEvidence{
        return valid(b)&&before(deadline)&&focusStill(root)?CaretEvidence{b,source}:CaretEvidence{};
    };
    constexpr GUID iid{0x506a921a,0xfcc9,0x409f,{0xb2,0x3b,0x37,0xeb,0x74,0x10,0x68,0x72}};
    Ref<IUIAutomationTextPattern2> pattern;
    if(before(deadline)&&SUCCEEDED(e->GetCurrentPatternAs(UIA_TextPattern2Id,iid,reinterpret_cast<void**>(pattern.put())))&&pattern){
        BOOL active=FALSE;
        Ref<IUIAutomationTextRange> caret;
        if(!before(deadline))return {};
        const HRESULT caretHr=pattern->GetCaretRange(&active,caret.put());
        if(SUCCEEDED(caretHr)&&active&&caret&&before(deadline)){
            int cmp=1;
            if(SUCCEEDED(caret->CompareEndpoints(TextPatternRangeEndpoint_Start,caret.get(),TextPatternRangeEndpoint_End,&cmp))&&cmp==0&&before(deadline)){
                Box exact=rangeBounds(caret.get(),owner,dpi,8.,deadline);
                if(valid(exact))return finish(exact,2);
                // Microsoft's UIA contract permits a zero-length range's
                // rectangle array to be empty; only adjacent geometry can help.
                Box next=neighbor(caret.get(),true,owner,dpi,deadline);
                Box prev=neighbor(caret.get(),false,owner,dpi,deadline);
                Box approx=adjacentEvidence(prev,next,dpi,owner);
                if(valid(approx))return finish(approx,3);
            }
        }else if(SUCCEEDED(caretHr)&&!active)return {}; // explicitly inactive caret is not corroboration
    }
    // Weak last resort: bounded single-line Edit only. Caller MUST require
    // a separately validated, recent native IME geometry/show hint.
    if(ct==UIA_EditControlTypeId&&before(deadline)){
        RECT r{};
        if(SUCCEEDED(e->get_CurrentBoundingRectangle(&r))){
            Box b{r.left,r.top,r.right,r.bottom};
            if(inOwner(b,owner,dpi)&&width(b)/dpi<=1000&&height(b)/dpi>=12&&height(b)/dpi<=70)return finish(b,4);
        }
    }
    return {};
}
} // namespace catime
