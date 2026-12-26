// Loaded only by main.cpp. --v8-test exercises the same menu dispatch,
// pointer handling, DIB canvas and Win32 layered-window presentation as normal
// operation, but uses synthetic coordinates and its own synthetic panel.
int runFeatureTest(HINSTANCE hInst){
    App a;a.hInst=hInst;a.selfTest=a.featureTest=true;
    a.randomTrips=a.followRime=a.deepSleep=false;
    WNDCLASSW sc{};sc.lpfnWndProc=spriteWndProc;sc.hInstance=hInst;
    sc.lpszClassName=L"CatCursorV8TestSprite";RegisterClassW(&sc);
    if(!a.catWin.create(hInst,sc.lpszClassName)||!a.yarnWin.create(hInst,sc.lpszClassName))return 1;
    POINT pt{GetSystemMetrics(SM_CXSCREEN)/2,GetSystemMetrics(SM_CYSCREEN)/2};
    a.updateMonitorFor(pt);double t=nowMs();
    const RECT m=a.monRect;const LONG mx=(m.left+m.right)/2,my=(m.top+m.bottom)/2;
    pt={mx,my};
    auto step=[&](){t+=1000./60;a.pollPointer(pt,t);a.renderFrame(t);};
    auto visible=[&](){unsigned n=0;const auto* p=a.catWin.bits();if(p)
        for(int i=0;i<a.catWin.width()*a.catWin.height();++i)n+=(p[i]>>24)>24;return n;};
    auto transparent=[](HWND w){LONG_PTR s=GetWindowLongPtrW(w,GWL_EXSTYLE);
        constexpr LONG_PTR mask=WS_EX_LAYERED|WS_EX_TRANSPARENT|WS_EX_NOACTIVATE;
        return (s&mask)==mask&&SendMessageW(w,WM_NCHITTEST,0,0)==HTTRANSPARENT;};
    unsigned errors=0,previews=0,edges=0,phases=0,airFrames=0;
    step();
    if(!transparent(a.catWin.hwnd())||!transparent(a.yarnWin.hwnd()))++errors;
    for(UINT id=1101;id<=1109;++id){
        if(!a.startPreview(id,t)){++errors;continue;}
        for(int i=0;i<34;++i)step();
        if(a.habits.current==cat::Habits::Action(id-1100)&&(id==1104?a.habits.edgeActive():visible()>100))++previews;else ++errors;
        if(a.habits.edgeActive()) {
            a.habits.peek.returnSoon=true;for(int j=0;j<80&&a.habits.edgeActive();++j)step();
        }
    }
    const POINT edgesToTry[]={{m.left,my},{m.right-1,my},{mx,m.top},{mx,m.bottom-1}};
    unsigned externalEdges=0;
    for(auto e:edgesToTry){
        a.habits.interrupt();pt={mx,my};step();pt=e;step();
        if(a.outerEdgeInput(a.hunt.last).entry==cat::EdgeSide::None)continue;
        ++externalEdges;
        for(int i=0;i<720&&!a.habits.peek.settled();++i)step();
        if(a.habits.edgeActive()&&a.habits.peek.settled())++edges;else ++errors;
        pt={mx,my};for(int i=0;i<85&&a.habits.edgeActive();++i)step();
    }
    pt={mx,my};for(int i=0;i<85&&a.habits.edgeActive();++i)step();
    if(a.habits.current==cat::Habits::Peek)++errors;
    WNDCLASSW wc{};wc.lpfnWndProc=spriteWndProc;wc.hInstance=hInst;
    wc.lpszClassName=L"CatCursorV8TestPanel";RegisterClassW(&wc);
    HWND panel=CreateWindowExW(WS_EX_LAYERED|WS_EX_TOPMOST|WS_EX_TOOLWINDOW|WS_EX_NOACTIVATE,
        wc.lpszClassName,L"",WS_POPUP,mx+20,my-35,140,36,nullptr,nullptr,hInst,nullptr);
    bool arrived=false,returned=false;
    if(panel){
        SetLayeredWindowAttributes(panel,0,0,LWA_ALPHA);ShowWindow(panel,SW_SHOWNOACTIVATE);a.followRime=true;
        for(int i=0;i<100;++i)step();
        arrived=a.perch.active&&a.perch.arrived;
        ShowWindow(panel,SW_HIDE);bool sawReturn=false;
        for(int i=0;i<360&&a.perch.active;++i){step();sawReturn|=a.perch.returning&&a.perch.active;}
        returned=sawReturn&&!a.perch.active;DestroyWindow(panel);
    }
    if(!arrived||!returned)++errors;
    a.followRime=false;
    if(!a.startPreview(IDM_HOLE_PREVIEW,t))++errors;
    double least=1e30,most=-1e30;
    for(int i=0;i<280&&a.hole.busy();++i){
        pt.x=mx+LONG(60*std::sin(i*.22));pt.y=my+LONG(12*std::cos(i*.1));step();
        phases|=1u<<a.hole.phase;
        if(a.hole.phase==cat::HoleTrip::Falling){++airFrames;least=std::min(least,a.hunt.last.x);most=std::max(most,a.hunt.last.x);}
    }
    auto landed=a.hunt.last;step();
    bool handoff=!a.hole.busy()&&std::hypot(landed.x-a.hunt.last.x,landed.y-a.hunt.last.y)<32;
    if((phases&0xfeu)!=0xfeu||airFrames<3||most-least<15||!handoff)++errors;
    bool interrupted=false;
    if(a.startPreview(IDM_HOLE_PREVIEW,t)){
        step();a.mouseRing.push({WM_MOUSEWHEEL,pt,120});a.handleMouseEvents(t);interrupted=!a.hole.busy();
    }
    if(!interrupted||a.presents<100||a.presentErrors)++errors;
    std::ofstream log(std::filesystem::path{getExeDir()+L"\\v8-test.log"},std::ios::trunc);
    log<<"status="<<(errors?"FAIL":"PASS")<<" errors="<<errors<<" previews="<<previews<<"/9 edges="<<edges
       <<"/"<<externalEdges<<" synthetic_outer_edges synthetic_perch_arrive="<<arrived<<" return="<<returned<<" hole_phase_mask="<<phases
       <<" falling_frames="<<airFrames<<" x_travel="<<most-least<<" handoff="<<handoff
       <<" click_preempts="<<interrupted<<" presented="<<a.presents<<" present_errors="<<a.presentErrors<<"\n";
    return errors?4:0;
}

