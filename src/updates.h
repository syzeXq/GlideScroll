#include "download.h"
#include "install.h"

#define WM_CHECK_DONE (WM_APP+8)
#define CHECK_TIMER 83
static int connected,autoUpdate,checkStatus,editingToken,restartRequested;
static HWND tokenEdit;
static WCHAR pendingVersion[16];
static const WCHAR *messages[]={
    L"Подключите GitHub для получения обновлений.",
    L"Готово к проверке.",
    L"Проверяем версию и загружаем обновление…",
    L"Установлена актуальная версия.",
    L"Обновление установлено. Перезапустите Glide.",
    L"Нет связи с GitHub. Повторите проверку позже.",
    L"Нужен действующий fine-grained токен GitHub.",
    L"Файл не прошёл проверку. Обновление отменено.",
    L"Не удалось изменить данные в хранилище Windows.",
    L"Нет доступа к записи. Переместите Glide в личную папку.",
    L"Восстановите Glide.exe из файла .bak в папке программы.",
    L"Недостаточно ресурсов для проверки.",
    L"Проверьте доступ к GlideScroll или повторите позже.",
    L"Проверьте право Contents: Read или лимит GitHub."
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
    if(!j->connecting && !readToken(j->token))j->result=ACCESS;
    else j->result=downloadNew(j,fetchGitHub);
    if(!PostMessageW(wnd,WM_CHECK_DONE,0,0)){
        // The UI owns the allocation until process shutdown.
        SecureZeroMemory(j->token,sizeof j->token);
    }
    return 0;
}
static CheckJob *activeJob;
static HANDLE checkThread;
static void beginCheck(int connecting){
    if(activeJob || checkStatus==READY || checkStatus==RECOVERY)return;
    CheckJob *j=calloc(1,sizeof *j);
    if(!j){checkStatus=NO_MEMORY;return;}
    j->connecting=connecting;
    if(connecting){
        GetWindowTextW(tokenEdit,j->token,TOKEN_CAP);
        SetWindowTextW(tokenEdit,L"");SendMessageW(tokenEdit,EM_EMPTYUNDOBUFFER,0,0);
        if(!validToken(j->token)){
            discardCheck(j);checkStatus=ACCESS;SetFocus(tokenEdit);return;
        }
        editingToken=0;ShowWindow(tokenEdit,SW_HIDE);SetFocus(wnd);
    }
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
    if(j->connecting && (state==CURRENT || state==READY)){
        if(storeToken(j->token)){connected=1;saveAuto(1);}
        else state=STORAGE;
    }
    SecureZeroMemory(j->token,sizeof j->token);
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
        lstrcpyW(info.szInfo,messages[state]);
        Shell_NotifyIconW(NIM_MODIFY,&info);
    }
    InvalidateRect(wnd,NULL,FALSE);
}
static void closeTokenBox(void){
    if(editingToken){
        editingToken=0;
        SetWindowTextW(tokenEdit,L"");SendMessageW(tokenEdit,EM_EMPTYUNDOBUFFER,0,0);ShowWindow(tokenEdit,SW_HIDE);SetFocus(wnd);
    }
}
static void initializeUpdates(HFONT font){
    tokenEdit=CreateWindowExW(WS_EX_CLIENTEDGE,L"EDIT",L"",WS_CHILD|ES_PASSWORD|ES_AUTOHSCROLL,
                  248,366,510,32,wnd,NULL,GetModuleHandleW(NULL),NULL);
    SendMessageW(tokenEdit,EM_SETLIMITTEXT,TOKEN_CAP-1,0);
    SendMessageW(tokenEdit,WM_SETFONT,(WPARAM)font,TRUE);
    WCHAR token[TOKEN_CAP]={0};
    connected=readToken(token);SecureZeroMemory(token,sizeof token);
    DWORD enabled=1,n=sizeof enabled;
    RegGetValueW(HKEY_CURRENT_USER,key,L"AutoUpdate24",RRF_RT_REG_DWORD,NULL,&enabled,&n);
    autoUpdate=connected && enabled==1;
    checkStatus=connected?WAITING:NEED_AUTH;
    SetTimer(wnd,CHECK_TIMER,12*60*60*1000,NULL);
    if(autoUpdate)SetTimer(wnd,84,4000,NULL);
}
static void updateAction(int id){
    if(id==154){
        ShellExecuteW(wnd,L"open",L"https://github.com/settings/personal-access-tokens/new?name=GlideScroll&contents=read",
                      NULL,NULL,SW_SHOWNORMAL);return;
    }
    if(activeJob)return;
    if(id==150 && connected){
        saveAuto(!autoUpdate);
        if(autoUpdate)beginCheck(0);
    }
    if(id==151 && connected)beginCheck(0);
    if(id==152){
        if(!tokenEdit){checkStatus=NO_MEMORY;return;}
        editingToken=1;ShowWindow(tokenEdit,SW_SHOW);SetFocus(tokenEdit);
    }
    if(id==153)beginCheck(1);
    if(id==155)closeTokenBox();
    if(id==156 && connected){
        if(CredDeleteW(CRED_NAME,CRED_TYPE_GENERIC,0)||GetLastError()==ERROR_NOT_FOUND){
            connected=0;saveAuto(0);
            if(checkStatus!=READY && checkStatus!=RECOVERY)checkStatus=NEED_AUTH;
        }else if(checkStatus!=READY && checkStatus!=RECOVERY)checkStatus=STORAGE;
    }
}
