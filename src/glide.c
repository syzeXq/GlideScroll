#define UNICODE
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <windowsx.h>
#include <commdlg.h>
#include <dwmapi.h>
#include <stdio.h>
#include "version.h"
#include "language.h"
#include "motion.h"
#include "pacing.h"

#define MARK ((ULONG_PTR)0x474c4432UL)
static HWND wnd,target;
static HHOOK hook;
static HANDLE timer;
static LARGE_INTEGER freq;
static NOTIFYICONDATAW tray;
static Motion motion;
static UINT taskbar,lines=3,original;
static int speed=1,duration=1,paused,menuOpen,accel=1,precise=1,whole,running;
static const int times[]={170,420,720}, amounts[]={2,3,4,6};
static const wchar_t key[]=L"Software\\GlideScroll";
static const wchar_t title[]=L"Glide Scroll " VERSION_W;
static double nowMs(void){
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart*1000.0/freq.QuadPart;
}
static Pacer clockState;
static int rateMode,rate=240;
static const int rates[]={0,120,144,165,180,200,240,280,300,360,480};
typedef struct { HMONITOR id; int hz; } Screen;
static Screen screens[16];
static int screenCount;
static BOOL CALLBACK scanScreen(HMONITOR id,HDC dc,LPRECT rect,LPARAM lp){
    MONITORINFOEXW info={0};
    DEVMODEW mode={0};
    info.cbSize=sizeof info; mode.dmSize=sizeof mode;
    if(screenCount<16 && GetMonitorInfoW(id,(MONITORINFO*)&info) &&
       EnumDisplaySettingsW(info.szDevice,ENUM_CURRENT_SETTINGS,&mode)){
        int hz=(int)mode.dmDisplayFrequency;
        if(hz>=40 && hz<=600){
            while(hz<120) hz*=2;
            screens[screenCount++]=(Screen){id,hz>480?480:hz};
        }
    }
    return TRUE;
}
static void refreshScreens(void){
    screenCount=0;
    EnumDisplayMonitors(NULL,NULL,scanScreen,0);
}
static int rateAt(POINT p){
    if(rateMode)return rates[rateMode];
    HMONITOR id=MonitorFromPoint(p,MONITOR_DEFAULTTONEAREST);
    for(int i=0;i<screenCount;i++)if(screens[i].id==id)return screens[i].hz;
    return 240;
}
static int schedule(double ms){
    LARGE_INTEGER due;
    due.QuadPart=-(LONGLONG)(10000.0*ms);
    running=SetWaitableTimer(timer,&due,0,NULL,NULL,FALSE);
    return running;
}
static void readLines(void){
    UINT v;
    if(SystemParametersInfoW(SPI_GETWHEELSCROLLLINES,0,&v,0)){
        lines=v;
        if(v!=1){original=0;whole=0;}
    }
}
static int oneLine(int enable){
    readLines();
    if(!enable && !original) return 1;
    if(enable && (lines==0 || lines==WHEEL_PAGESCROLL))return 0;
    if(enable && lines==1)return 1;
    UINT before=lines;
    if(!SystemParametersInfoW(SPI_SETWHEELSCROLLLINES,enable?1:original,NULL,SPIF_SENDCHANGE))return 0;
    original=enable?before:0;
    readLines();
    return 1;
}
static int bypass(void){
    return (GetAsyncKeyState(VK_CONTROL)|GetAsyncKeyState(VK_SHIFT)|
            GetAsyncKeyState(VK_MENU)|GetAsyncKeyState(VK_LWIN)|
            GetAsyncKeyState(VK_RWIN)) & 0x8000;
}
static HWND root(POINT p){return GetAncestor(WindowFromPhysicalPoint(p),GA_ROOT);}
#include "apps.h"
#include "engine.h"
static HICON makeIcon(DWORD background){
    DWORD pixels[256];
    BYTE mask[32]={0};
    for(int y=0;y<16;y++)for(int x=0;x<16;x++){
        int dx=x<8 ? 7-x : x-8;
        int line=(dx<=4 && (y+dx==7 || y+dx==8 || y+dx==12 || y+dx==13));
        pixels[(15-y)*16+x]=line?0xffffffff:background;
    }
    return CreateIcon(GetModuleHandleW(NULL),16,16,1,32,mask,(BYTE*)pixels);
}
static HICON activeIcon,pausedIcon;
static int icon(DWORD action){
    tray.hIcon=paused?pausedIcon:activeIcon;
    lstrcpyW(tray.szTip,paused?tr(UI_TrayOff):tr(UI_TrayOn));
    return Shell_NotifyIconW(action,&tray);
}
static void update(void){

    icon(NIM_MODIFY);
    InvalidateRect(wnd,NULL,FALSE);
}
static void pauseGlide(void){
    stop();
    paused=!paused;
    if(paused){whole=0;oneLine(0);}
    update();
}
static void show(void){
    ShowWindow(wnd,SW_RESTORE);
    SetForegroundWindow(wnd);
}
#include "updates.h"
#include "startup.h"
#include "ui.h"
static int hasTray,trayRetries;
#define TRAY_TIMER 86
static void registerTray(void){
    hasTray=icon(NIM_ADD) || icon(NIM_MODIFY);
    if(hasTray){
        KillTimer(wnd,TRAY_TIMER);
        trayRetries=0;
    }else if(++trayRetries>=10 || !SetTimer(wnd,TRAY_TIMER,1000,NULL)){
        // If the shell never becomes ready, keep the controls accessible.
        KillTimer(wnd,TRAY_TIMER);
        show();
    }
}
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(taskbar && msg==taskbar){registerTray();return 0;}
    switch(msg){
    case WM_ACTIVATE:
        if(LOWORD(w)!=WA_INACTIVE){refreshStartup();InvalidateRect(h,NULL,FALSE);}
        break;
    case WM_CHECK_DONE:finishCheck();return 0;
    case WM_APP+2:if(!paused)pauseGlide();return 0;
    case WM_APP+1:
        if(l==WM_RBUTTONUP)menu();
        if(l==WM_LBUTTONUP)pauseGlide();
        return 0;
    case WM_COMMAND:
        if(LOWORD(w)==1)pauseGlide();
        if(LOWORD(w)==2)menu();
        if(LOWORD(w)==3)DestroyWindow(h);
        return 0;
    case WM_MOUSEMOVE:{
        int id=atPoint(GET_X_LPARAM(l),GET_Y_LPARAM(l));
        if(id!=hover){
            hover=id;InvalidateRect(h,NULL,FALSE);
            TRACKMOUSEEVENT tm={sizeof tm,TME_LEAVE,h,0};TrackMouseEvent(&tm);
        }
        SetCursor(LoadCursorW(NULL,id?IDC_HAND:IDC_ARROW));
        return 0;
    }
    case WM_MOUSELEAVE:hover=0;InvalidateRect(h,NULL,FALSE);return 0;
    case WM_LBUTTONDOWN:
        focused=0;pressed=atPoint(GET_X_LPARAM(l),GET_Y_LPARAM(l));
        if(pressed)SetCapture(h);
        InvalidateRect(h,NULL,FALSE);return 0;
    case WM_CAPTURECHANGED:pressed=0;InvalidateRect(h,NULL,FALSE);return 0;
    case WM_LBUTTONUP:{
        int id=pressed;pressed=0;ReleaseCapture();
        if(id && id==atPoint(GET_X_LPARAM(l),GET_Y_LPARAM(l)))action(id);
        return 0;
    }
    case WM_KEYDOWN:
        if(w==VK_TAB && hitCount){
            int i=0,back=GetKeyState(VK_SHIFT)&0x8000;
            while(i<hitCount && hits[i].id!=focused)i++;
            if(i==hitCount)i=back?0:-1;
            focused=hits[(i+hitCount+(back?-1:1))%hitCount].id;
            InvalidateRect(h,NULL,FALSE);return 0;
        }
        if(w==VK_RETURN || w==VK_SPACE){
            for(int i=0;i<hitCount;i++)if(focused==hits[i].id){action(focused);break;}
            return 0;
        }
        if(w==VK_ESCAPE){if(choosing)action(110);else SendMessageW(h,WM_CLOSE,0,0);return 0;}
        break;
    case WM_MOUSEWHEEL:{
        if(tabIndex==1){
            int count=choosing?availableCount:excludedCount;
            if(GET_WHEEL_DELTA_WPARAM(w)<0 && (pageIndex+1)*PER_PAGE<count)action(114);
            else if(GET_WHEEL_DELTA_WPARAM(w)>0 && pageIndex)action(113);
            return 0;
        }
        if(tabIndex!=0)return 0;
        double t=nowMs();
        if(!frames || t-received>220){frames=0;started=t;}
        frames++;received=t;
        offset=fmod(offset-GET_WHEEL_DELTA_WPARAM(w)/120.0*40*(lines<=100?lines:3),4000);
        if(t-lastPaint>=1000.0/rate-0.5){
            lastPaint=t;
            InvalidateRect(h,NULL,FALSE);
        } else SetTimer(h,7,18,NULL);
        return 0;
    }
    case WM_TIMER:
        if(w==TRAY_TIMER){registerTray();return 0;}
        if(w==CHECK_TIMER || w==84){
            if(w==84)KillTimer(h,84);
            if(autoUpdate)beginCheck();
        }
        if(w==85){KillTimer(h,85);finishCheck();}
        if(w==7){KillTimer(h,7);InvalidateRect(h,NULL,FALSE);}
        return 0;
    case WM_PAINT:paint(h);return 0;
    case WM_DISPLAYCHANGE:
        stop();refreshScreens();return 0;
    case WM_SETTINGCHANGE:
        if(!theme){setPalette();InvalidateRect(h,NULL,FALSE);}
        if(w==SPI_SETWHEELSCROLLLINES){stop();readLines();InvalidateRect(h,NULL,FALSE);}
        return 0;
    case WM_ENTERSIZEMOVE:stop();return 0;
    case WM_CLOSE:
        if(hasTray)ShowWindow(h,SW_HIDE);
        else DestroyWindow(h);
        return 0;
    case WM_ENDSESSION:if(w)oneLine(0);return 0;
    case WM_DESTROY:
        stop();
        if(hook)UnhookWindowsHookEx(hook);
        if(recentHandle)CloseHandle(recentHandle);
        if(worker){SetEvent(quitEvent);WaitForSingleObject(worker,1500);CloseHandle(worker);}
        oneLine(0);
        Shell_NotifyIconW(NIM_DELETE,&tray);
        PostQuitMessage(0);return 0;
    }
    return DefWindowProcW(h,msg,w,l);
}
static HFONT font(int size,int weight){
    return CreateFontW(-size,0,0,0,weight,0,0,0,DEFAULT_CHARSET,0,0,CLEARTYPE_QUALITY,0,L"Segoe UI");
}
int WINAPI wWinMain(HINSTANCE instance,HINSTANCE prev,PWSTR cmd,int showMode){
    DWORD lang=0,bytes=sizeof lang;
    if(!RegGetValueW(HKEY_CURRENT_USER,key,L"Language25",RRF_RT_REG_DWORD,NULL,&lang,&bytes) && lang<3)
        language=lang;
    int trayLaunch=!lstrcmpiW(cmd,trayOption);
    HANDLE mutex=CreateMutexW(NULL,FALSE,L"Local\\GlideScroll_1");
    if(!mutex || GetLastError()==ERROR_ALREADY_EXISTS){
        if(trayLaunch)return 0;
        HWND existing=FindWindowW(L"GlideScrollWindow2",NULL);
        if(existing && FindWindowW(L"GlideScrollWindow2",title)){ShowWindow(existing,SW_RESTORE);SetForegroundWindow(existing);}
        else MessageBoxW(NULL,tr(UI_CloseOld),title,MB_OK);
        return 0;
    }
    QueryPerformanceFrequency(&freq);
    timer=CreateWaitableTimerExW(NULL,NULL,2,TIMER_ALL_ACCESS);
    if(!timer) timer=CreateWaitableTimerW(NULL,FALSE,NULL);
    readLines();
    DWORD v=0,n=sizeof v;
    if(!RegGetValueW(HKEY_CURRENT_USER,key,L"Profile2",RRF_RT_REG_DWORD,NULL,&v,&n)&&v<64&&(v&15)<12){
        speed=v%4;duration=(v/4)%4;accel=(v>>4)&1;precise=(v>>5)&1;
    }
    n=sizeof v;
    if(!RegGetValueW(HKEY_CURRENT_USER,key,L"Rate21",RRF_RT_REG_DWORD,NULL,&v,&n)&&v<ARRAYSIZE(rates))
        rateMode=(int)v;

    n=sizeof v;
    if(!RegGetValueW(HKEY_CURRENT_USER,key,L"Style23",RRF_RT_REG_DWORD,NULL,&v,&n) && v<20 && v%4<3){
        theme=v%4;accent=v/4;
    }
    loadApps();setPalette();
    refreshScreens();
    POINT cursor={0};
    GetPhysicalCursorPos(&cursor);rate=rateAt(cursor);
    normal=font(15,400);tiny=font(14,400);bold=font(15,600);heading=font(28,700);brand=font(19,700);
    activeIcon=makeIcon(0xff007e86); pausedIcon=makeIcon(0xff666666);
    WNDCLASSW wc={0};
    wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=L"GlideScrollWindow2";
    wc.hIcon=activeIcon;wc.hCursor=LoadCursorW(NULL,IDC_ARROW);
    RegisterClassW(&wc);
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT rect={0,0,WIDTH,HEIGHT};
    AdjustWindowRect(&rect,style,FALSE);
    wnd=CreateWindowW(wc.lpszClassName,title,style,CW_USEDEFAULT,CW_USEDEFAULT,
        rect.right-rect.left,rect.bottom-rect.top,NULL,NULL,instance,NULL);
    taskbar=RegisterWindowMessageW(L"TaskbarCreated");
    tray.cbSize=sizeof tray;tray.hWnd=wnd;tray.uID=1;
    tray.uFlags=NIF_ICON|NIF_MESSAGE|NIF_TIP;
    tray.uCallbackMessage=WM_APP+1;tray.hIcon=activeIcon;
    wake=CreateEventW(NULL,FALSE,FALSE,NULL);
    quitEvent=CreateEventW(NULL,TRUE,FALSE,NULL);
    if(!wnd || !timer || !wake || !quitEvent ||
        !(worker=CreateThread(NULL,0,outputLoop,NULL,0,NULL)) || !(hook=SetWindowsHookExW(WH_MOUSE_LL,wheel,instance,0))){
        if(wnd)DestroyWindow(wnd);
        MessageBoxW(NULL,tr(UI_StartError),title,MB_ICONERROR);
        return 1;
    }
    refreshStartup();
    registerTray();
    setPalette();
    initializeUpdates();
    if(!trayLaunch)show();
    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)>0){
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if(restartRequested){
        CloseHandle(mutex);
        STARTUPINFOW startup={0};PROCESS_INFORMATION process={0};
        startup.cb=sizeof startup;
        if(CreateProcessW(installedPath,NULL,NULL,NULL,FALSE,0,NULL,NULL,&startup,&process)){
            CloseHandle(process.hThread);CloseHandle(process.hProcess);
        }else MessageBoxW(NULL,tr(UI_RestartError),title,MB_ICONWARNING);
    }
    return 0;
}
