#pragma once
#include <algorithm>
#include <string>
#include <cwctype>
#include <vector>
#include <cmath>
namespace catime {
struct Box {long l=0,t=0,r=0,b=0;};
inline bool intersects(Box a,Box b){return a.l<b.r&&b.l<a.r&&a.t<b.b&&b.t<a.b;}
inline bool valid(Box a){return a.r>a.l&&a.b>a.t;}
inline long width(Box b){return b.r-b.l;}
inline long height(Box b){return b.b-b.t;}
inline std::wstring lower(std::wstring s){for(auto& c:s)c=std::towlower(c);return s;}
enum class Host { Untrusted, Legacy, Modern, Frame };
enum class WindowClass { Other, LegacyHost, LegacyView, LegacyRole, ModernBridge, Frame };
inline WindowClass classifyWindow(std::wstring c){
    c=lower(c);
    if(c==L"microsoft.ime.uimanager.candidatewindow.host")return WindowClass::LegacyHost;
    if(c==L"microsoft.ime.candidatewindow.view")return WindowClass::LegacyView;
    if(c.rfind(L"mscandui",0)==0)return WindowClass::LegacyRole;
    if(c==L"applicationframewindow")return WindowClass::Frame;
    if(c==L"windows.ui.core.corewindow"||c==L"windows.ui.input.inputsite.windowclass"||
       c==L"windows.ui.composition.desktopwindowcontentbridge"||c==L"microsoft.ui.content.desktopchildsitebridge"||
       c==L"desktopwindowxamlsource"||c==L"textinputhost")return WindowClass::ModernBridge;
    return WindowClass::Other;
}
inline bool hostBasename(std::wstring n){
    n=lower(n);
    return n==L"textinputhost.exe"||n==L"inputapp.exe"||n==L"chsime.exe"||n==L"ctfmon.exe"||
        n==L"jpnime.exe"||n==L"imekr.exe"||n==L"applicationframehost.exe";
}
inline bool microsoftInputPackage(std::wstring f){
    f=lower(f);
    return f==L"microsoftwindows.client.cbs_cw5n1h2txyewy"||f==L"microsoftwindows.client.core_cw5n1h2txyewy"||
         f==L"microsoft.windows.cortana_cw5n1h2txyewy"||f==L"microsoft.windows.inputapp_cw5n1h2txyewy";
}
inline Host classifyHost(std::wstring path,std::wstring windows,std::wstring verifiedFamily={}){
    path=lower(path);windows=lower(windows);
    while(!windows.empty()&&(windows.back()==L'\\'||windows.back()==L'/'))windows.pop_back();
    if(windows.empty())return Host::Untrusted;
    if(path.rfind(L"\\\\?\\",0)==0)path.erase(0,4);
    auto start=[&](const std::wstring& p){return path.compare(0,p.size(),p)==0;};
    const bool system=start(windows+L"\\system32\\")||start(windows+L"\\syswow64\\")||start(windows+L"\\systemapps\\");
    if(!system&&!microsoftInputPackage(verifiedFamily))return Host::Untrusted;
    // No lexical parent traversal accepted here.
    if(path.find(L"\\..\\")!=std::wstring::npos)return Host::Untrusted;
    auto k=path.rfind(L'\\');if(k==std::wstring::npos)return Host::Untrusted;
    auto n=path.substr(k+1);
    if(n==L"applicationframehost.exe")return system?Host::Frame:Host::Untrusted; // enumeration bridge, never candidate by itself
    if(n==L"textinputhost.exe"||n==L"inputapp.exe")return Host::Modern;
    if(system&&(n==L"chsime.exe"||n==L"ctfmon.exe"||n==L"jpnime.exe"||n==L"imekr.exe"))return Host::Legacy;
    return Host::Untrusted;
}
inline bool trustedHost(std::wstring path,std::wstring windows){auto h=classifyHost(path,windows);return h==Host::Modern||h==Host::Legacy;}
inline bool cjk(unsigned lang){const unsigned p=lang&0x3ff;return p==4||p==0x11||p==0x12;}
inline bool chinese(unsigned lang){return (lang&0x3ff)==4;}
inline bool usable(Box rect,Box owner,Box host,Box mon,double scale,bool offscreen,bool foreground,bool candidateId,double minW=45){
    if(!candidateId||offscreen||!foreground||!valid(rect)||!valid(owner)||!valid(host)||!valid(mon)||scale<=0)return false;
    const auto w=width(rect)/scale,h=height(rect)/scale;
    if(w<minW||h<14||w>1300||h>440)return false;
    if(!intersects(rect,host)||!intersects(rect,mon))return false;
    const long margin=static_cast<long>(180*scale);
    return intersects(rect,{owner.l-margin,owner.t-margin,owner.r+margin,owner.b+margin});
}
inline bool semanticGeometry(Box r,Box owner,Box mon,double dpi,bool foreground,bool providerVerified){
    if(!foreground||!providerVerified||!valid(r)||!valid(owner)||!valid(mon)||dpi<=0)return false;
    const double w=width(r)/dpi,h=height(r)/dpi;
    const long m=static_cast<long>(180*dpi);
    return w>=32&&w<=1300&&h>=14&&h<=440&&intersects(r,mon)&&intersects(r,{owner.l-m,owner.t-m,owner.r+m,owner.b+m});
}
inline bool closeCaret(Box b,Box caret,double dpi){
    if(!valid(b)||!valid(caret)||dpi<=0)return false;
    // Candidate list is anchored just left/right and above/below the caret.
    // Both axes must be close, not merely in the large active application.
    const double dx=std::max<long>({0,b.l-caret.r,caret.l-b.r})/dpi;
    const double dy=std::max<long>({0,b.t-caret.b,caret.t-b.b})/dpi;
    return dx<=100&&dy<=88;
}
inline bool legacyVisible(Host host,WindowClass c,bool pair,Box r,Box caret,double dpi){
    if(host!=Host::Legacy&&host!=Host::Modern)return false;
    // Exact old child class, not just a persistent Host or arbitrary small
    // IME window. A visible trusted child of the named Host is required;
    // an unpaired View must independently be adjacent to the real caret.
    if(c!=WindowClass::LegacyView||!valid(r)||dpi<=0)return false;
    const double w=width(r)/dpi,h=height(r)/dpi;
    if(w<32||w>1100||h<14||h>350)return false;
    return pair||closeCaret(r,caret,dpi);
}
struct Item {Box box{};bool selectable=false;};
inline bool compactCandidateRow(Box r,Box caret,double dpi,unsigned lang,Host host,
                                 const std::vector<Item>& items,bool selectionContainer,bool foreignContent,const std::vector<Box>& trailing={}){
    // This conservative compatibility path is only for horizontal conversion
    // candidates in a trusted modern Chinese IME host. For vertical/unknown
    // UI, use the exact ID or old dedicated popup instead of guessing.
    if(host!=Host::Modern||!chinese(lang)||!selectionContainer||foreignContent||
       !closeCaret(r,caret,dpi)||items.size()<2||items.size()>12)return false;
    const double w=width(r)/dpi,h=height(r)/dpi;
    if(w<65||w>1250||h<18||h>108||w/h<2.2||trailing.size()>5)return false;
    double minCy=1e30,maxCy=-1e30,minHeight=1e30,maxHeight=0;
    std::vector<double> centers;centers.reserve(items.size());double furthest=-1e30;
    for(auto i:items){
        if(!i.selectable||!valid(i.box)||!intersects(i.box,r))return false;
        const double iw=width(i.box)/dpi,ih=height(i.box)/dpi;
        if(iw<12||ih<12||ih>90||iw>650)return false;
        const double cy=(i.box.t+i.box.b)*.5/dpi;
        minCy=std::min(minCy,cy);maxCy=std::max(maxCy,cy);
        minHeight=std::min(minHeight,ih);maxHeight=std::max(maxHeight,ih);
        centers.push_back((i.box.l+i.box.r)*.5/dpi);furthest=std::max(furthest,i.box.r/dpi);
    }
    std::sort(centers.begin(),centers.end());
    if(maxCy-minCy>std::max(10.,minHeight*.30)||maxHeight>minHeight*1.8)return false;
    for(size_t i=1;i<centers.size();++i)if(centers[i]-centers[i-1]<8)return false;
    if(centers.back()-centers.front()<20)return false;
    for(auto b:trailing){
        if(!valid(b)||!intersects(b,r))return false;
        const double bw=width(b)/dpi,bh=height(b)/dpi;
        const double bx=b.l/dpi,cy=(b.t+b.b)*.5/dpi;
        // Navigation affordances only: on the trailing side of the actual
        // candidate row, compact and aligned; reject an arbitrary button grid.
        if(bw<4||bw>64||bh<4||bh>80||bx<furthest-8||
           cy<minCy-30||cy>maxCy+30||b.r>r.r+3*dpi||bx<(r.r/dpi)-200)return false;
    }
    return true;
}
enum class FixedId { Other, Conversion, Prediction, Foreign, CandidateHint };
inline FixedId idKind(std::wstring id){
    id=lower(id);
    if(id==L"ime_candidate_window")return FixedId::Conversion;
    if(id==L"ime_prediction_window")return FixedId::Prediction;
    // Nonstandard aliases are *weak structure hints* only. They never
    // authorize a candidate without trusted provider + row/caret evidence.
    if(id==L"candidatelist"||id==L"candidatelistview"||id==L"candidatewindow"||
       id==L"candidatepanel"||id==L"conversioncandidatelist")return FixedId::CandidateHint;
    // Explicit negative tokens only, never treated as evidence of conversion.
    for(auto key:{L"emoji",L"clipboard",L"touchkeyboard",L"gifpanel",L"symbolpicker",L"handwriting",L"prediction",L"searchbox"})
        if(id.find(key)!=std::wstring::npos)return FixedId::Foreign;
    return FixedId::Other;
}
}

