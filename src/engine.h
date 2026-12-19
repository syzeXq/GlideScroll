// UI thread produces wheel packets. Only the output thread owns the timer,
// the motion integrator and SendInput. No lock spans a Windows API call.
typedef struct {
    POINT point;
    LONG generation;
    int delta, hz, duration, accel, quantum;
    double units, time;
} Packet;
static Packet ring[512];
static SRWLOCK queueLock=SRWLOCK_INIT;
static unsigned head,tail;
static volatile LONG generation;
static HANDLE wake,quitEvent,worker;
static int skipWeb;
static LONG currentGeneration(void){return InterlockedCompareExchange(&generation,0,0);}
static void stop(void){
    InterlockedIncrement(&generation);
    if(wake)SetEvent(wake);
}
static int enqueue(Packet packet){
    int ok=0;
    AcquireSRWLockExclusive(&queueLock);
    if(tail-head<ARRAYSIZE(ring)){
        ring[tail++%ARRAYSIZE(ring)]=packet;
        ok=1;
    }
    ReleaseSRWLockExclusive(&queueLock);
    if(ok)SetEvent(wake);
    return ok;
}
static int dequeue(Packet *p){
    int ok=0;
    AcquireSRWLockExclusive(&queueLock);
    if(head!=tail){
        *p=ring[head++%ARRAYSIZE(ring)];
        ok=1;
    }
    ReleaseSRWLockExclusive(&queueLock);
    return ok;
}
static int webBrowser(POINT point){
    static DWORD lastPID;
    static int match;
    DWORD pid=0;
    GetWindowThreadProcessId(root(point),&pid);
    if(!pid)return 0;
    if(pid!=lastPID){
        HANDLE h=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
        DWORD n=1024; WCHAR path[1024];
        match=0;
        if(h){
            if(QueryFullProcessImageNameW(h,0,path,&n)){
                WCHAR *base=wcsrchr(path,L'\\');
                if(base)match=!lstrcmpiW(base+1,L"chrome.exe")||!lstrcmpiW(base+1,L"msedge.exe");
            }
            CloseHandle(h);
        }
        lastPID=pid;
    }
    return match;
}
static LRESULT CALLBACK wheel(int code,WPARAM msg,LPARAM lp){
    if(code==HC_ACTION && msg==WM_MOUSEWHEEL && !paused && !menuOpen){
        MSLLHOOKSTRUCT *e=(void*)lp;
        if(e->dwExtraInfo!=MARK){
            int d=(short)HIWORD(e->mouseData);
            if(d && (precise || !(d%120)) && lines && lines!=WHEEL_PAGESCROLL &&
               !bypass() && !(skipWeb && webBrowser(e->pt))){
                rate=rateAt(e->pt);
                Packet p={e->pt,currentGeneration(),d,rate,times[duration],accel,
                          whole?120:1,120.0*amounts[speed]/lines,nowMs()};
                if(enqueue(p))return 1;
            }
            stop();
        }
    }
    return CallNextHookEx(NULL,code,msg,lp);
}
static void cancelOutput(void){
    if(running)CancelWaitableTimer(timer);
    running=0;target=NULL;motion=(Motion){0};
}
static DWORD WINAPI outputLoop(void *unused){
    HANDLE handles[]={quitEvent,timer,wake};
    Packet p,active={0};
    POINT last={0};
    HWND focus=NULL;
    SetThreadPriority(GetCurrentThread(),THREAD_PRIORITY_ABOVE_NORMAL);
    for(;;){
        DWORD result=WaitForMultipleObjects(3,handles,FALSE,INFINITE);
        if(result==WAIT_OBJECT_0 || result==WAIT_FAILED)break;
        int tick=result==WAIT_OBJECT_0+1 && running;
        if(active.generation!=currentGeneration()){cancelOutput();tick=0;}
        for(int j=0;j<512 && dequeue(&p);j++){
            if(p.generation!=currentGeneration())continue;
            if(!running || p.generation!=active.generation ||
               last.x!=p.point.x || last.y!=p.point.y){
                HWND h=root(p.point);
                if(h!=target || p.generation!=active.generation){cancelOutput();tick=0;}
                target=h;last=p.point;focus=GetForegroundWindow();
            }
            active=p;
            if(!running){
                startClock(&clockState,p.time,p.hz);
                if(!schedule(fmax(.1,clockState.deadline-nowMs())))goto fail;
            }
            double stamp=fmin(p.time,clockState.phase+clockState.period);
            addStep(&motion,stamp,p.delta,p.units,p.accel);
        }
        if(!tick || !running)continue;
        POINT pos;
        if(active.generation!=currentGeneration() || !GetPhysicalCursorPos(&pos) ||
           bypass() || GetForegroundWindow()!=focus){
            cancelOutput();continue;
        }
        // Avoid synchronous hit testing against a stationary browser every frame.
        if(pos.x!=last.x || pos.y!=last.y){
            if(root(pos)!=target){cancelOutput();continue;}
            last=pos;
        }
        double time=frameTime(&clockState,nowMs());
        int d=sample(&motion,time,active.duration,active.quantum);
        if(d && active.generation==currentGeneration()){
            INPUT i={0};
            i.type=INPUT_MOUSE;
            i.mi.dwFlags=MOUSEEVENTF_WHEEL;
            i.mi.mouseData=(DWORD)d;
            i.mi.dwExtraInfo=MARK;
            if(!SendInput(1,&i,sizeof i))goto fail;
        }
        if(!motion.count)running=0;
        else if(!schedule(nextDelay(&clockState,nowMs())))goto fail;
        continue;
fail:
        cancelOutput();stop();
        PostMessageW(wnd,WM_APP+2,0,0);
    }
    cancelOutput();
    return 0;
}
