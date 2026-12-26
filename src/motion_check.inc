// A real local layered-window path with synthetic pointer coordinates.
// No input hooks, settings writes, actual IME or protected user data.
int runMotionContinuityCheck(HINSTANCE inst){
    App a;a.hInst=inst;a.selfTest=a.featureTest=true;a.randomTrips=a.followRime=a.deepSleep=false;
    WNDCLASSW wc{};wc.hInstance=inst;wc.lpfnWndProc=spriteWndProc;wc.lpszClassName=L"CatCursorV101MotionCheck";
    RegisterClassW(&wc);
    if(!a.catWin.create(inst,wc.lpszClassName)||!a.yarnWin.create(inst,wc.lpszClassName))return 2;
    POINT pt{GetSystemMetrics(SM_CXSCREEN)/2,GetSystemMetrics(SM_CYSCREEN)/2};
    double t=nowMs();a.updateMonitorFor(pt,t);
    auto m=a.monRect;pt={LONG(m.left+(m.right-m.left)*.25),LONG(m.top+(m.bottom-m.top)*.53)};
    auto step=[&](){t+=1000./60.;a.pollPointer(pt,t);a.renderFrame(t);};
    step();
    unsigned returns=0,frames=0,errors=0;
    auto chase=[&](){
        bool seen=a.returning.active;auto prev=a.hunt.last;
        for(unsigned i=0;i<900&&a.returning.active;++i){
            // Move the synthetic pointer again while the cat is pursuing.
            if(i==15)pt.x=LONG(m.left+(m.right-m.left)*.68);
            if(i==45)pt.y=LONG(m.top+(m.bottom-m.top)*.40);
            step();auto f=a.hunt.last;
            const double travel=std::hypot((f.x-prev.x)/f.scale,(f.y-prev.y)/(f.scale*cat::CatRig::SE));
            if(travel>cat::ReturnFollow::maxRunSpeed/60.+.12)++errors;
            prev=f;++frames;
        }
        if(seen&&!a.returning.active)++returns;else ++errors;
    };
    for(UINT id:{IDM_HISS,IDM_CONFUSED,IDM_CURIOUS}){
        pt={LONG(m.left+(m.right-m.left)*.24),LONG(m.top+(m.bottom-m.top)*.53)};
        step();
        if(!a.startPreview(id,t)){++errors;continue;}
        for(unsigned i=0;i<180&&a.reaction.active();++i){
            if(i==12)pt.x=LONG(m.left+(m.right-m.left)*.77);
            step();
        }
        chase();
    }
    // Replay a real charge/release state machine without installing a mouse hook.
    const auto start=a.hunt.last;const double tx=a.viewW*.40,ty=a.viewH*.55;
    a.hunt.down(start.hotX,start.hotY,t);
    a.hunt.move(tx,ty,t+25);t+=1000.;a.hunt.up(tx,ty,t);a.hasPrevPt=false;
    pt={LONG(m.left+(m.right-m.left)*.80),LONG(m.top+(m.bottom-m.top)*.56)};
    for(unsigned j=0;j<90&&a.hunt.busy();++j)step();
    chase();
    if(returns!=4||!frames||a.presentErrors)++errors;
    std::ofstream log(std::filesystem::path{getExeDir()+L"\\v101-test.log"},std::ios::trunc);
    log<<"status="<<(errors?"FAIL":"PASS")<<" return_cases="<<returns<<"/4 bounded_frames="<<frames<<" errors="<<errors<<" present_errors="<<a.presentErrors<<"\n";
    return errors?5:0;
}
