// Native Windows presentation adapted from ntvdm/pc/pc.cxx.
static HWND window;
static void toggleFullscreen(HWND hwnd) {
    static WINDOWPLACEMENT saved{sizeof(WINDOWPLACEMENT)};
    LONG_PTR style=GetWindowLongPtrW(hwnd,GWL_STYLE);
    constexpr UINT flags=SWP_FRAMECHANGED|SWP_NOOWNERZORDER;
    if (style & WS_OVERLAPPEDWINDOW) {
        MONITORINFO monitor{sizeof(MONITORINFO)};
        if (!GetWindowPlacement(hwnd,&saved) ||
            !GetMonitorInfoW(MonitorFromWindow(hwnd,MONITOR_DEFAULTTONEAREST),&monitor)) return;
        const RECT& r=monitor.rcMonitor;
        SetWindowLongPtrW(hwnd,GWL_STYLE,style & ~LONG_PTR(WS_OVERLAPPEDWINDOW));
        SetWindowPos(hwnd,HWND_TOP,r.left,r.top,r.right-r.left,r.bottom-r.top,flags);
    } else {
        SetWindowLongPtrW(hwnd,GWL_STYLE,style | WS_OVERLAPPEDWINDOW);
        SetWindowPlacement(hwnd,&saved);
        SetWindowPos(hwnd,nullptr,0,0,0,0,flags|SWP_NOMOVE|SWP_NOSIZE|SWP_NOZORDER);
    }
}

static LRESULT CALLBACK windowProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_KEYDOWN:
            if (wp==VK_F11 && !(lp&(1L<<30))) toggleFullscreen(hwnd);
            if (wp==VK_DELETE) keys.push_back(8);
            return 0;
        case WM_CHAR:
            if (wp>0 && wp<128) keys.push_back(char(wp));
            return 0;
        case WM_LBUTTONDOWN:
        case WM_RBUTTONDOWN: {
            RECT rc;
            GetClientRect(hwnd,&rc);
            int size=std::min(rc.right,rc.bottom);
            if (size) click((int(LOWORD(lp))-(rc.right-size)/2)*CRT::width/size,
                            (int(HIWORD(lp))-(rc.bottom-size)/2)*CRT::height/size,
                            msg==WM_LBUTTONDOWN?1:-1);
            return 0;
        }
        case WM_ERASEBKGND: return 1;
        case WM_PAINT: {
            PAINTSTRUCT paint;
            HDC dc=BeginPaint(hwnd,&paint);
            RECT rc;
            GetClientRect(hwnd,&rc);
            int w=std::min(rc.right,rc.bottom), h=w;
            int x=(rc.right-w)/2,y=(rc.bottom-h)/2;
            if (pixels && w>0 && h>0) {
                BITMAPINFO bmi{};
                bmi.bmiHeader={sizeof(BITMAPINFOHEADER),CRT::width,-CRT::height,1,32,BI_RGB};
                SetStretchBltMode(dc,HALFTONE);
                SetBrushOrgEx(dc,0,0,nullptr);
                StretchDIBits(dc,x,y,w,h,0,0,CRT::width,CRT::height,pixels,&bmi,DIB_RGB_COLORS,SRCCOPY);
                ExcludeClipRect(dc,x,y,x+w,y+h);
            }
            FillRect(dc,&rc,(HBRUSH)GetStockObject(BLACK_BRUSH));
            EndPaint(hwnd,&paint);
            return 0;
        }
        case WM_DESTROY: PostQuitMessage(0); return 0;
    }
    return DefWindowProcW(hwnd,msg,wp,lp);
}

static bool openWindow() {
    SetProcessDPIAware();
    WNDCLASSW wc{};
    wc.hInstance=GetModuleHandleW(nullptr);
    wc.lpfnWndProc=windowProc;
    wc.lpszClassName=L"SanyoVM4092";
    wc.hCursor=LoadCursor(nullptr,IDC_ARROW);
    if (!RegisterClassW(&wc)) return false;
    RECT area{};
    SystemParametersInfoW(SPI_GETWORKAREA,0,&area,0);
    int size=std::min(int(CRT::width),int(std::min(area.right-area.left,area.bottom-area.top)*9/10));
    RECT r{0,0,size,size};
    AdjustWindowRect(&r,WS_OVERLAPPEDWINDOW,FALSE);
    window=CreateWindowW(wc.lpszClassName,L"Apple-1  |  SANYO VM-4092",WS_OVERLAPPEDWINDOW|WS_VISIBLE,
        CW_USEDEFAULT,CW_USEDEFAULT,r.right-r.left,r.bottom-r.top,nullptr,nullptr,wc.hInstance,nullptr);
    return window!=nullptr;
}
static void poll() {
    MSG msg;
    while (PeekMessageW(&msg,nullptr,0,0,PM_REMOVE)) {
        if (msg.message==WM_QUIT) closed=true;
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}
static void present() {
    InvalidateRect(window,nullptr,FALSE);
    UpdateWindow(window);
}
