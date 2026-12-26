#include "src/ime_candidate_policy.h"
#include <cassert>
#include <iostream>
using namespace catime;
int main(){
 const auto root=L"C:\\Windows";
 assert(trustedHost(L"C:\\Windows\\SystemApps\\MicrosoftWindows.Client.CBS_test\\TextInputHost.exe",root));
 assert(trustedHost(L"C:\\Windows\\System32\\InputMethod\\CHS\\ChsIME.exe",root));
 assert(!trustedHost(L"C:\\Users\\user\\TextInputHost.exe",root));
 assert(!trustedHost(L"C:\\WindowsFake\\System32\\ctfmon.exe",root));
 assert(!trustedHost(L"C:\\Windows\\System32\\notepad.exe",root));
 assert(cjk(0x0804)&&cjk(0x0411)&&!cjk(0x0409));
 Box owner{0,0,900,700},host{0,0,1920,1080},mon=host,candidate{100,200,400,240};
 assert(usable(candidate,owner,host,mon,1,false,true,true));
 assert(!usable(candidate,owner,host,mon,1,true,true,true));
 assert(!usable(candidate,owner,host,mon,1,false,false,true));
 assert(!usable(candidate,owner,host,mon,1,false,true,false)); // emoji / clipboard / generic popup
 assert(!usable({20,20,1600,990},owner,host,mon,1,false,true,true));
 assert(!usable({1600,800,1800,840},owner,host,mon,1,false,true,true));
 assert(!usable({20,20,21,21},owner,host,mon,1,false,true,true));
 assert(usable({-160,20,45,65},{-500,0,0,700},{-600,0,100,700},{-600,0,0,900},1.25,false,true,true));
 std::cout<<"IME candidate policy: 14 checks passed\n";
}
