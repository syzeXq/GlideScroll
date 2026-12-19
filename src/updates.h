#include "download.h"
#include "install.h"

#define WM_CHECK_DONE (WM_APP+8)
#define CHECK_TIMER 83
static int autoUpdate,checkStatus,restartRequested;
static WCHAR pendingVersion[16];
static const enum StringId messages[]={
    UI_Idle,
    UI_Checking,
    UI_Current,
    UI_Ready,
    UI_Offline,
    UI_Invalid,
    UI_Denied,
    UI_Restore,
    UI_NoMemory,
    UI_Missing,
    UI_Limited
};
static void saveAuto(int enabled){
    autoUpdate=enabled;
    RegSetKeyValueW(HKEY_CURRENT_USER,key,L"AutoUpdate24",REG_DWORD,&autoUpdate,sizeof autoUpdate);
}
static void discardCheck(CheckJob *j){
    free(j->image);SecureZeroMemory(j,sizeof *j);free(j);
}
static DWORD WINAPI backgroundCheck(void *arg){
    CheckJob *j=arg;
    j->result=downloadNew(j,fetchGitHub);
    PostMessageW(wnd,WM_CHECK_DONE,0,0);
    return 0;
}
static CheckJob *activeJob;
static HANDLE checkThread;
static void beginCheck(void){
    if(activeJob || checkStatus==READY || checkStatus==RECOVERY)return;
    CheckJob *j=calloc(1,sizeof *j);
    if(!j){checkStatus=NO_MEMORY;return;}
    activeJob=j;
    checkStatus=CHECKING;
    checkThread=CreateThread(NULL,0,backgroundCheck,j,0,NULL);
    if(!checkThread){
        discardCheck(j);activeJob=NULL;checkStatus=NO_MEMORY;
    }
    InvalidateRect(wnd,NULL,FALSE);
}
static void finishCheck(void){
    if(!activeJob || !checkThread)return;
    // A message alone cannot authorize an install.
    if(WaitForSingleObject(checkThread,0)!=WAIT_OBJECT_0){
        SetTimer(wnd,85,60,NULL);return;
    }
    CloseHandle(checkThread);checkThread=NULL;
    CheckJob *j=activeJob;activeJob=NULL;
    int state=j->result;
    if(state==READY){
        state=installImage(j);
        if(state==READY)MultiByteToWideChar(CP_UTF8,0,j->release.version,-1,pendingVersion,16);
    }
    discardCheck(j);
    checkStatus=state;
    if(state==READY || state==RECOVERY){
        NOTIFYICONDATAW info=tray;
        info.uFlags=NIF_INFO;
        lstrcpyW(info.szInfoTitle,L"Glide Scroll");
        lstrcpyW(info.szInfo,tr(messages[state]));
        Shell_NotifyIconW(NIM_MODIFY,&info);
    }
    InvalidateRect(wnd,NULL,FALSE);
}
static void initializeUpdates(void){
    DWORD enabled=1,n=sizeof enabled;
    if(RegGetValueW(HKEY_CURRENT_USER,key,L"AutoUpdate24",RRF_RT_REG_DWORD,NULL,&enabled,&n)!=ERROR_SUCCESS)
        enabled=1;
    autoUpdate=enabled==1;
    checkStatus=WAITING;
    SetTimer(wnd,CHECK_TIMER,12*60*60*1000,NULL);
    if(autoUpdate)SetTimer(wnd,84,4000,NULL);
}
static void updateAction(int id){
    if(id==152 || id==153){
        LPCWSTR url=id==152?L"https://github.com/syzeXq/GlideScroll":
                            L"https://github.com/syzeXq/GlideScroll/releases";
        ShellExecuteW(wnd,L"open",url,NULL,NULL,SW_SHOWNORMAL);
        return;
    }
    if(activeJob)return;
    if(id==150){
        KillTimer(wnd,84);
        saveAuto(!autoUpdate);
        if(autoUpdate)beginCheck();
    }
    if(id==151){KillTimer(wnd,84);beginCheck();}
}
