#pragma once
#include <algorithm>
#include <string>
#include <cwctype>
namespace catime {
struct Box {long l=0,t=0,r=0,b=0;};
inline bool intersects(Box a,Box b){return a.l<b.r&&b.l<a.r&&a.t<b.b&&b.t<a.b;}
inline bool valid(Box a){return a.r>a.l&&a.b>a.t;}
inline std::wstring lower(std::wstring s){for(auto& c:s)c=std::towlower(c);return s;}
inline bool trustedHost(std::wstring path,std::wstring windows){
    path=lower(path);windows=lower(windows);if(windows.empty())return false;
    auto start=[&](const std::wstring& p){return path.compare(0,p.size(),p)==0;};
    if(!start(windows+L"\\system32\\")&&!start(windows+L"\\systemapps\\"))return false;
    auto k=path.rfind(L'\\'); if(k==std::wstring::npos)return false;
    const auto name=path.substr(k+1);
    return name==L"textinputhost.exe"||name==L"inputapp.exe"||name==L"chsime.exe"||name==L"ctfmon.exe"||name==L"jpnime.exe"||name==L"imekr.exe";
}
inline bool cjk(unsigned lang){const unsigned p=lang&0x3ff;return p==4||p==0x11||p==0x12;}
inline bool usable(Box rect,Box owner,Box host,Box mon,double scale,bool offscreen,
                   bool foreground, bool candidateId){
    if(!candidateId||offscreen||!foreground||!valid(rect)||!valid(owner)||!valid(host)||!valid(mon)||scale<=0)return false;
    const auto w=(rect.r-rect.l)/scale,h=(rect.b-rect.t)/scale;
    if(w<45||h<15||w>1100||h>440)return false;
    if(!intersects(rect,host)||!intersects(rect,mon))return false;
    const long margin=static_cast<long>(180*scale);
    Box vicinity{owner.l-margin,owner.t-margin,owner.r+margin,owner.b+margin};
    return intersects(rect,vicinity);
}
}
