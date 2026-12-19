#define UNICODE
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <shellapi.h>
#include <stdio.h>
#include "motion.h"
#include "pacing.h"

#define MARK ((ULONG_PTR)0x474c4432UL)
static HWND wnd,target,buttons[3];
static HHOOK hook;
static HANDLE timer;
static LARGE_INTEGER freq;
static NOTIFYICONDATAW tray;
static Motion motion;
static UINT taskbar,lines=3,original;
static int speed=1,duration=1,paused,menuOpen,accel=1,precise=1,whole,running;
static const int times[]={170,420,720}, amounts[]={2,3,4,6};
static const wchar_t key[]=L"Software\\GlideScroll";
static const wchar_t title[]=L"Glide Scroll 2.2";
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
static void icon(DWORD action){
    tray.hIcon=paused?pausedIcon:activeIcon;
    lstrcpyW(tray.szTip,paused?L"Glide Scroll • Пауза":L"Glide Scroll • Включено");
    Shell_NotifyIconW(action,&tray);
}
static void update(void){
    SetWindowTextW(buttons[0],paused?L"Включить":L"Пауза");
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
static void menu(void){
    if(menuOpen)return;
    menuOpen=1;
    stop();
    readLines();
    HMENU m=CreatePopupMenu();
    AppendMenuW(m,MF_STRING,3,L"Окно проверки");
    AppendMenuW(m,MF_STRING,1,paused?L"Включить":L"Пауза");
    AppendMenuW(m,MF_SEPARATOR,0,NULL);
    AppendMenuW(m,MF_GRAYED,0,L"Шаг колеса");
    LPCWSTR speeds[]={L"2 строки",L"3 строки",L"4 строки",L"6 строк"};
    for(int j=0;j<4;j++)AppendMenuW(m,MF_STRING,10+j,speeds[j]);
    CheckMenuRadioItem(m,10,13,10+speed,MF_BYCOMMAND);
    AppendMenuW(m,MF_SEPARATOR,0,NULL);
    AppendMenuW(m,MF_GRAYED,0,L"Длительность");
    LPCWSTR modes[]={L"Быстро     170 мс",L"Плавно     420 мс",L"Мягко       720 мс"};
    for(int j=0;j<3;j++)AppendMenuW(m,MF_STRING,20+j,modes[j]);
    CheckMenuRadioItem(m,20,22,20+duration,MF_BYCOMMAND);
    AppendMenuW(m,MF_SEPARATOR,0,NULL);
    AppendMenuW(m,accel?MF_CHECKED:0,30,L"Ускорение при быстром вращении");
    AppendMenuW(m,precise?MF_CHECKED:0,31,L"Сглаживать дробные шаги");
    AppendMenuW(m,(original?MF_CHECKED:0)|(paused||(!original&&lines==1)?MF_GRAYED:0),32,L"Временно задать 1 строку в Windows");
    AppendMenuW(m,(whole?MF_CHECKED:0)|(paused||lines!=1?MF_GRAYED:0),33,L"Только целые шаги для старых программ");
    AppendMenuW(m,MF_SEPARATOR,0,NULL);
    HMENU sub=CreatePopupMenu();
    AppendMenuW(sub,MF_STRING,40,L"Авто по монитору");
    for(int j=1;j<(int)ARRAYSIZE(rates);j++){
        wchar_t hz[24];swprintf(hz,24,L"%d Гц",rates[j]);
        AppendMenuW(sub,MF_STRING,40+j,hz);
    }
    CheckMenuRadioItem(sub,40,39+ARRAYSIZE(rates),40+rateMode,MF_BYCOMMAND);
    AppendMenuW(m,MF_POPUP,(UINT_PTR)sub,L"Частота обновления");
    AppendMenuW(m,skipWeb?MF_CHECKED:0,34,L"Пропускать Chrome и Edge");
    AppendMenuW(m,MF_STRING,2,L"Выход");
    POINT p;
    GetCursorPos(&p);
    SetForegroundWindow(wnd);
    int id=TrackPopupMenu(m,TPM_RETURNCMD|TPM_RIGHTBUTTON,p.x,p.y,0,wnd,NULL);
    PostMessageW(wnd,WM_NULL,0,0);
    DestroyMenu(m);
    if(id==32 && !oneLine(!original))
        MessageBoxW(wnd,L"Проверьте параметры колеса в настройках Windows.",title,MB_OK);
    menuOpen=0;
    if(id==2){DestroyWindow(wnd);return;}
    if(id==1)pauseGlide();
    if(id==3)show();
    if(id>=10 && id<=13)speed=id-10;
    if(id>=20 && id<=22)duration=id-20;
    if(id==34){
        skipWeb=!skipWeb;
        RegSetKeyValueW(HKEY_CURRENT_USER,key,L"SkipWeb22",REG_DWORD,&skipWeb,sizeof skipWeb);
    }
    if(id==30)accel=!accel;
    if(id==31)precise=!precise;
    if(id==33 && lines==1)whole=!whole;
    if(id>=40 && id<40+(int)ARRAYSIZE(rates)){
        rateMode=id-40;
        RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Rate21",REG_DWORD,&rateMode,sizeof rateMode);
    }
    rate=rateAt(p);
    DWORD value=speed+4*duration+16*accel+32*precise;
    if(id>=10)RegSetKeyValueW(HKEY_CURRENT_USER,key,L"Profile2",REG_DWORD,&value,sizeof value);
    update();
}

// Only messages actually delivered to the test window affect this display.
static double offset,started,received,lastPaint;
static unsigned frames;
static HFONT normal,large;
static void fill(HDC dc,int x,int y,int w,int h,COLORREF color){
    RECT r={x,y,x+w,y+h};
    HBRUSH b=CreateSolidBrush(color);FillRect(dc,&r,b);DeleteObject(b);
}
static void label(HDC dc,int x,int y,COLORREF color,LPCWSTR str){
    SetTextColor(dc,color);TextOutW(dc,x,y,str,lstrlenW(str));
}
static void paint(HWND h){
    PAINTSTRUCT ps;
    HDC out=BeginPaint(h,&ps);
    HDC dc=CreateCompatibleDC(out);
    HBITMAP bmp=CreateCompatibleBitmap(out,500,398);
    HGDIOBJ old=SelectObject(dc,bmp);
    SetBkMode(dc,TRANSPARENT);
    COLORREF ink=RGB(25,43,55),muted=RGB(69,89,104),teal=RGB(0,116,110);
    fill(dc,0,0,500,398,RGB(246,249,250));
    SelectObject(dc,large);
    label(dc,22,16,ink,L"Glide Scroll 2.2");
    SelectObject(dc,normal);
    label(dc,368,24,paused?muted:teal,paused?L"На паузе":L"Включено");
    wchar_t txt[160];
    swprintf(txt,160,L"%d мс   /   Шаг %d   /   %ls%d Гц   /   %ls",times[duration],amounts[speed],rateMode?L"":L"Авто ",rate,whole?L"По строкам":(lines==1?L"Windows: 1":L"Плавно"));
    label(dc,24,61,muted,txt);
    label(dc,24,94,ink,L"Прокрутите на один щелчок и сравните с паузой.");
    if(!lines||lines==WHEEL_PAGESCROLL)
        label(dc,24,121,muted,L"В Windows выберите прокрутку на несколько строк.");
    else{
        swprintf(txt,160,L"Событий колеса: %u     Длительность: %.0f мс",frames,received-started);
        label(dc,24,121,teal,txt);
    }
    SaveDC(dc);
    IntersectClipRect(dc,22,154,478,325);
    int base=(int)floor(offset/40);
    for(int j=0;j<6;j++){
        int n=base+j,y=154+(int)round(n*40-offset);
        fill(dc,22,y,456,40,(n&1)?RGB(225,240,239):RGB(255,255,255));
        swprintf(txt,160,L"%02d",1+((n%100+100)%100));
        label(dc,38,y+10,teal,txt);
        int w=105+((n*47%235+235)%235);
        fill(dc,86,y+17,w,6,RGB(99,163,156));
    }
    RestoreDC(dc,-1);
    BitBlt(out,0,0,500,398,dc,0,0,SRCCOPY);
    SelectObject(dc,old);DeleteObject(bmp);DeleteDC(dc);EndPaint(h,&ps);
}
static int hasTray;
static LRESULT CALLBACK proc(HWND h,UINT msg,WPARAM w,LPARAM l){
    if(taskbar && msg==taskbar){icon(NIM_ADD);return 0;}
    switch(msg){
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
    case WM_MOUSEWHEEL:{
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
        if(w==7){KillTimer(h,7);InvalidateRect(h,NULL,FALSE);}
        return 0;
    case WM_PAINT:paint(h);return 0;
    case WM_DISPLAYCHANGE:
        stop();refreshScreens();return 0;
    case WM_SETTINGCHANGE:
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
    HANDLE mutex=CreateMutexW(NULL,FALSE,L"Local\\GlideScroll_1");
    if(!mutex || GetLastError()==ERROR_ALREADY_EXISTS){
        HWND existing=FindWindowW(L"GlideScrollWindow2",NULL);
        if(existing && FindWindowW(L"GlideScrollWindow2",title)){ShowWindow(existing,SW_RESTORE);SetForegroundWindow(existing);}
        else MessageBoxW(NULL,L"Закройте предыдущую версию Glide Scroll в трее.",title,MB_OK);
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
    if(!RegGetValueW(HKEY_CURRENT_USER,key,L"SkipWeb22",RRF_RT_REG_DWORD,NULL,&v,&n))skipWeb=v==1;
    refreshScreens();
    POINT cursor={0};
    GetPhysicalCursorPos(&cursor);rate=rateAt(cursor);
    normal=font(16,400); large=font(28,650);
    activeIcon=makeIcon(0xff007e86); pausedIcon=makeIcon(0xff666666);
    WNDCLASSW wc={0};
    wc.lpfnWndProc=proc;wc.hInstance=instance;wc.lpszClassName=L"GlideScrollWindow2";
    wc.hIcon=activeIcon;wc.hCursor=LoadCursorW(NULL,IDC_ARROW);
    RegisterClassW(&wc);
    DWORD style=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU|WS_MINIMIZEBOX|WS_CLIPCHILDREN;
    RECT rect={0,0,500,398};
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
        MessageBoxW(NULL,L"Не удалось запустить прокрутку.",title,MB_ICONERROR);
        return 1;
    }
    hasTray=Shell_NotifyIconW(NIM_ADD,&tray);
    LPCWSTR names[]={L"Пауза",L"Настройки",L"Выход"};
    for(int j=0;j<3;j++){
        buttons[j]=CreateWindowW(L"BUTTON",names[j],WS_VISIBLE|WS_CHILD|BS_PUSHBUTTON,
            22+j*156,344,144,34,wnd,(HMENU)(INT_PTR)(j+1),instance,NULL);
        SendMessageW(buttons[j],WM_SETFONT,(WPARAM)normal,TRUE);
    }
    update();show();
    MSG msg;
    while(GetMessageW(&msg,NULL,0,0)>0){
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
