// Opt-in Windows test: one child-owned, standard local test window.
// The observer is restricted to that child; no system cursor or mouse hook.
int v9Fixture(HINSTANCE inst){
    WNDCLASSW cl{};cl.hInstance=inst;cl.lpszClassName=L"CatCursorV9Fixture";cl.lpfnWndProc=DefWindowProcW;
    if(!RegisterClassW(&cl))return 6;
    HWND h=CreateWindowExW(WS_EX_APPWINDOW,cl.lpszClassName,L"CatCursor V9 · 本地测试窗",WS_OVERLAPPEDWINDOW,
        CW_USEDEFAULT,CW_USEDEFAULT,430,210,nullptr,nullptr,inst,nullptr);if(!h)return 7;
    auto pump=[&](DWORD period){        ULONGLONG end=GetTickCount64()+period;
        while(GetTickCount64()<end&&IsWindow(h)){
            MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
            auto n=GetTickCount64();if(n<end)MsgWaitForMultipleObjects(0,nullptr,FALSE,DWORD(end-n),QS_ALLINPUT);
        }};
    ShowWindow(h,SW_SHOWNOACTIVATE);pump(850);
    ShowWindow(h,SW_MINIMIZE);pump(800);
    ShowWindow(h,SW_RESTORE);pump(580);
    DestroyWindow(h);return 0;
}
struct V9Probe{
    winreact::DesktopWatch w;DWORD pid=0;HWND childWindow=nullptr;
    int opened=0,minimized=0,closed=0;UINT rawMsg=WM_APP+31,tabMsg=WM_APP+32;
};
LRESULT CALLBACK v9CheckProc(HWND h,UINT m,WPARAM wp,LPARAM lp){
    auto* p=reinterpret_cast<V9Probe*>(GetWindowLongPtrW(h,GWLP_USERDATA));
    if(m==WM_NCCREATE){auto cs=reinterpret_cast<CREATESTRUCTW*>(lp);
        SetWindowLongPtrW(h,GWLP_USERDATA,LONG_PTR(cs->lpCreateParams));}
    if(p&&m==WM_TIMER&&wp==9){p->w.check();return 0;}
    if(p&&m==p->rawMsg){
        winreact::Notice n;while(p->w.take(n)){
            if(n.kind==winreact::Event::Open){DWORD id=0;GetWindowThreadProcessId(n.root,&id);
                if(id==p->pid){p->childWindow=n.root;++p->opened;}}
            else if(n.root==p->childWindow){if(n.kind==winreact::Event::Minimize)++p->minimized;
                else if(n.kind==winreact::Event::Close)++p->closed;}
        }return 0;
    }
    return DefWindowProcW(h,m,wp,lp);
}
int runV9Check(HINSTANCE inst){
    V9Probe probe;WNDCLASSW c{};c.hInstance=inst;c.lpfnWndProc=v9CheckProc;c.lpszClassName=L"CatCursorV9Probe";
    if(!RegisterClassW(&c))return 8;
    HWND sink=CreateWindowExW(0,c.lpszClassName,L"",0,0,0,0,0,HWND_MESSAGE,nullptr,inst,&probe);if(!sink)return 9;
    std::wstring cmd=L"\""+getExePath()+L"\" --v9-fixture";STARTUPINFOW st{sizeof(st)};PROCESS_INFORMATION pi{};
    if(!CreateProcessW(nullptr,cmd.data(),nullptr,nullptr,FALSE,CREATE_SUSPENDED,nullptr,nullptr,&st,&pi)){DestroyWindow(sink);return 10;}
    probe.pid=pi.dwProcessId;probe.w.configure(sink,probe.rawMsg,probe.tabMsg,9,probe.pid);
    bool hooks=probe.w.start();ResumeThread(pi.hThread);CloseHandle(pi.hThread);
    ULONGLONG deadline=GetTickCount64()+7800,afterEnd=0;
    bool winExited=false;
    while(GetTickCount64()<deadline){
        MSG m;while(PeekMessageW(&m,nullptr,0,0,PM_REMOVE)){TranslateMessage(&m);DispatchMessageW(&m);}
        if(!winExited&&WaitForSingleObject(pi.hProcess,0)==WAIT_OBJECT_0){winExited=true;afterEnd=GetTickCount64()+250;}
        if(winExited&&GetTickCount64()>=afterEnd)break;
        MsgWaitForMultipleObjects(0,nullptr,FALSE,35,QS_ALLINPUT);
    }
    CloseHandle(pi.hProcess);probe.w.shutdown();DestroyWindow(sink);
    // Real preview/render entry, but isolated normal-coordinate tests, no
    // desktop monitoring, preferences changes, hooks, or cursor replacement.
    App app;app.hInst=inst;app.selfTest=app.featureTest=true;app.randomTrips=app.followRime=app.deepSleep=false;
    WNDCLASSW sprite{};sprite.hInstance=inst;sprite.lpfnWndProc=spriteWndProc;sprite.lpszClassName=L"CatCursorV9PreviewFixture";
    RegisterClassW(&sprite);
    int previews=0;
    if(app.catWin.create(inst,sprite.lpszClassName)&&app.yarnWin.create(inst,sprite.lpszClassName)){
        POINT pt{GetSystemMetrics(SM_CXSCREEN)/2,GetSystemMetrics(SM_CYSCREEN)/2};
        double t=nowMs();app.pollPointer(pt,t);app.renderFrame(t);
        for(UINT id:{IDM_HISS,IDM_CONFUSED,IDM_CURIOUS}){
            if(!app.startPreview(id,t))continue;
            unsigned live=0;for(int j=0;j<155;j++){t+=1000./60;app.pollPointer(pt,t);app.renderFrame(t);if(app.reaction.active())++live;}
            if(live>40&&!app.reaction.active())++previews;
        }
    }
    bool ok=hooks&&winExited&&probe.opened==1&&probe.minimized==1&&probe.closed==1&&previews==3&&app.presentErrors==0;
    std::ofstream log(std::filesystem::path{getExeDir()+L"\\v9-test.log"},std::ios::trunc);
    log<<"status="<<(ok?"PASS":"FAIL")<<" hook_setup="<<hooks<<" fixture_exit="<<winExited
       <<" window_open="<<probe.opened<<" minimize="<<probe.minimized<<" destroy="<<probe.closed
       <<" preview="<<previews<<"/3 presented="<<app.presents<<" present_errors="<<app.presentErrors
       <<"\nBrowser tab providers are NOT tested by this synthetic window test.\n";
    app.catWin.destroy();app.yarnWin.destroy();return ok?0:11;
}

