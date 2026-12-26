#include "src/ime_candidate_policy.h"
#include <cassert>
#include <iostream>
using namespace catime;
int main(){
    int checks=0;
    auto check=[&](bool yes){++checks;assert(yes);};
    const auto root=L"C:\\Windows";
    check(classifyHost(L"C:\\Windows\\SystemApps\\MicrosoftWindows.Client.CBS_test\\TextInputHost.exe",root)==Host::Modern);
    check(classifyHost(L"C:\\Windows\\SystemApps\\InputApp\\InputApp.exe",root)==Host::Modern);
    check(classifyHost(L"C:\\Windows\\System32\\InputMethod\\CHS\\ChsIME.exe",root)==Host::Legacy);
    check(classifyHost(L"C:\\Windows\\System32\\ApplicationFrameHost.exe",root)==Host::Frame);
    check(!trustedHost(L"C:\\Windows\\System32\\ApplicationFrameHost.exe",root));
    check(!trustedHost(L"C:\\Users\\user\\TextInputHost.exe",root));
    check(!trustedHost(L"C:\\WindowsFake\\System32\\ctfmon.exe",root));
    check(!trustedHost(L"C:\\Windows\\System32\\notepad.exe",root));
    check(!trustedHost(L"C:\\Windows\\System32\\..\\TextInputHost.exe",root));
    check(cjk(0x0804)&&cjk(0x0411)&&!cjk(0x0409));
    check(chinese(0x0804)&&!chinese(0x0411));
    check(classifyWindow(L"Microsoft.IME.UIManager.CandidateWindow.Host")==WindowClass::LegacyHost);
    check(classifyWindow(L"Microsoft.IME.CandidateWindow.View")==WindowClass::LegacyView);
    check(classifyWindow(L"MSCandUIWindow")==WindowClass::LegacyRole);
    check(classifyWindow(L"Windows.UI.Core.CoreWindow")==WindowClass::ModernBridge);
    check(classifyWindow(L"ApplicationFrameWindow")==WindowClass::Frame);
    check(classifyWindow(L"Windows.UI.Core.CoreWindow.fake")==WindowClass::Other);
    Box owner{0,0,900,700},host{0,0,1920,1080},mon=host,candidate{100,200,400,240};
    check(usable(candidate,owner,host,mon,1,false,true,true));
    check(!usable(candidate,owner,host,mon,1,true,true,true));
    check(!usable(candidate,owner,host,mon,1,false,false,true));
    check(!usable(candidate,owner,host,mon,1,false,true,false));
    check(!usable({20,20,1600,990},owner,host,mon,1,false,true,true));
    check(!usable({1600,800,1800,840},owner,host,mon,1,false,true,true));
    check(!usable({20,20,21,21},owner,host,mon,1,false,true,true));
    check(usable({100,200,135,220},owner,host,mon,1,false,true,true,32));
    check(usable({-160,20,45,65},{-500,0,0,700},{-600,0,100,700},{-600,0,0,900},1.25,false,true,true));
    Box caret{100,172,102,192};
    check(legacyVisible(Host::Legacy,WindowClass::LegacyView,true,candidate,{},1));
    check(legacyVisible(Host::Modern,WindowClass::LegacyView,false,candidate,caret,1));
    check(!legacyVisible(Host::Legacy,WindowClass::LegacyHost,true,candidate,caret,1)); // persistent host alone
    check(!legacyVisible(Host::Untrusted,WindowClass::LegacyView,true,candidate,caret,1));
    check(!legacyVisible(Host::Modern,WindowClass::LegacyView,false,candidate,{},1));
    check(!legacyVisible(Host::Modern,WindowClass::LegacyView,true,host,caret,1)); // full screen
    const std::vector<Item> row{{{105,202,152,238},true},{{160,202,205,238},true},{{220,202,280,238},true}};
    check(compactCandidateRow(candidate,caret,1,0x0804,Host::Modern,row,true,false));
    check(!compactCandidateRow(candidate,caret,1,0x0409,Host::Modern,row,true,false));
    check(!compactCandidateRow(candidate,caret,1,0x0411,Host::Modern,row,true,false));
    check(!compactCandidateRow(candidate,caret,1,0x0804,Host::Frame,row,true,false));
    check(!compactCandidateRow(candidate,caret,1,0x0804,Host::Untrusted,row,true,false));
    check(!compactCandidateRow(candidate,{},1,0x0804,Host::Modern,row,true,false));
    check(!compactCandidateRow(candidate,{1200,800,1202,821},1,0x0804,Host::Modern,row,true,false));
    check(!compactCandidateRow(candidate,caret,1,0x0804,Host::Modern,row,false,false));
    check(!compactCandidateRow(candidate,caret,1,0x0804,Host::Modern,row,true,true)); // emoji or clipboard branch
    check(!compactCandidateRow({100,200,400,390},caret,1,0x0804,Host::Modern,row,true,false)); // big panel
    auto notSelected=row;notSelected[1].selectable=false;
    check(!compactCandidateRow(candidate,caret,1,0x0804,Host::Modern,notSelected,true,false));
    auto grid=row;grid[1].box={165,255,195,290};
    check(!compactCandidateRow({100,200,400,298},caret,1,0x0804,Host::Modern,grid,true,false));
    auto vertical=row;vertical[1].box={105,240,155,270};vertical[2].box={105,270,155,298};
    check(!compactCandidateRow({100,200,400,300},caret,1,0x0804,Host::Modern,vertical,true,false));
    check(idKind(L"IME_Candidate_Window")==FixedId::Conversion);
    check(idKind(L"IME_Prediction_Window")==FixedId::Prediction);
    check(idKind(L"EmojiPickerList")==FixedId::Foreign);
    check(idKind(L"ClipboardHistory")==FixedId::Foreign);
    check(idKind(L"TouchKeyboardInput")==FixedId::Foreign);
    check(idKind(L"unknown") == FixedId::Other);
    // V10.2 synthetic Win11-like 927×54 horizontal strip. No user text,
    // screenshot, typed strings or diagnostic records are part of this fixture.
    const Box rowWide{100,220,1027,274};
    const Box browserWindow{0,0,1440,1000};
    const Box monitor{0,0,1920,1080};
    const Box uiCaret{115,196,117,217}; // geometry-only UIA range substitute
    const Box noNativeCaret{};
    const std::vector<Item> seven{
        {{112,225,186,267},true},{{197,225,304,267},true},
        {{315,225,414,267},true},{{425,225,537,267},true},
        {{548,225,661,267},true},{{672,225,788,267},true},{{799,225,902,267},true}};
    const std::vector<Box> arrowTools{{912,235,935,257},{944,235,967,257},{980,234,1009,259}};
    check(compactCandidateRow(rowWide,uiCaret,1,2052,Host::Modern,seven,true,false,arrowTools));
    check(!compactCandidateRow(rowWide,noNativeCaret,1,2052,Host::Modern,seven,true,false,arrowTools));
    check(!compactCandidateRow(rowWide,uiCaret,1,2052,Host::Untrusted,seven,true,false,arrowTools));
    check(!compactCandidateRow(rowWide,uiCaret,1,2052,Host::Frame,seven,true,false,arrowTools));
    check(!compactCandidateRow(rowWide,uiCaret,1,2052,Host::Modern,seven,true,true,arrowTools)); // forbidden parent
    check(!compactCandidateRow(rowWide,{1400,900,1402,920},1,2052,Host::Modern,seven,true,false,arrowTools));
    auto wrong=arrowTools;wrong[0]={330,232,349,253};
    check(!compactCandidateRow(rowWide,uiCaret,1,2052,Host::Modern,seven,true,false,wrong));
    auto numerous=arrowTools;numerous.insert(numerous.end(),arrowTools.begin(),arrowTools.end());
    check(!compactCandidateRow(rowWide,uiCaret,1,2052,Host::Modern,seven,true,false,numerous));
    auto bigTool=arrowTools;bigTool[0]={908,225,1010,269};
    check(!compactCandidateRow(rowWide,uiCaret,1,2052,Host::Modern,seven,true,false,bigTool));
    auto gridWide=seven;gridWide[2].box={315,253,414,295};
    check(!compactCandidateRow({100,220,1027,300},uiCaret,1,2052,Host::Modern,gridWide,true,false,arrowTools));
    check(semanticGeometry(rowWide,browserWindow,monitor,1,true,true)); // virtual host, no native bounds
    check(!usable(rowWide,browserWindow,{},monitor,1,false,true,true));
    check(!semanticGeometry(rowWide,browserWindow,monitor,1,true,false)); // unverified provider
    check(!semanticGeometry(rowWide,browserWindow,monitor,1,false,true)); // stale foreground
    check(!semanticGeometry({10,20,1800,1000},browserWindow,monitor,1,true,true)); // large generic panel
    for(double ds:{1.0,1.25,1.5,2.0}){
        auto scaleBox=[&](Box b){return Box{long(std::lround(b.l*ds)),long(std::lround(b.t*ds)),long(std::lround(b.r*ds)),long(std::lround(b.b*ds))};};
        auto items=seven;for(auto& i:items)i.box=scaleBox(i.box);
        auto tools=arrowTools;for(auto& b:tools)b=scaleBox(b);
        check(compactCandidateRow(scaleBox(rowWide),scaleBox(uiCaret),ds,2052,Host::Modern,items,true,false,tools));
    }
    check(classifyHost(L"C:\\Windows\\SysWOW64\\InputMethod\\CHS\\ChsIME.exe",root)==Host::Legacy);
    check(classifyHost(L"C:\\Program Files\\WindowsApps\\MicrosoftWindows.Client.CBS_1\\TextInputHost.exe",root,L"MicrosoftWindows.Client.CBS_cw5n1h2txyewy")==Host::Modern);
    check(classifyHost(L"C:\\Program Files\\WindowsApps\\MicrosoftWindows.Client.CBS_1\\TextInputHost.exe",root,L"unrelated_app")==Host::Untrusted);
    check(!hostBasename(L"explorer.exe")&&!hostBasename(L"chrome.exe"));
    check(idKind(L"CandidateList")==FixedId::CandidateHint);
    check(idKind(L"EmojiPickerCandidateList")==FixedId::Foreign);
    std::cout<<"IME policy: "<<checks<<" checks passed\n";
}

