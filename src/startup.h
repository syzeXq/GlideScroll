#ifndef GLIDE_STARTUP_H
#define GLIDE_STARTUP_H

// Register only on an explicit toggle. An in-place update keeps this path valid.
static const WCHAR runKey[]=L"Software\\Microsoft\\Windows\\CurrentVersion\\Run";
static const WCHAR runName[]=L"GlideScroll";
static const WCHAR trayOption[]=L"--tray";
static int startAtLogin;

enum LoginState {LOGIN_OFF,LOGIN_ON,LOGIN_OTHER,LOGIN_ERROR};
static enum LoginState loginState(WCHAR command[MAX_PATH]){
    WCHAR path[MAX_PATH],value[MAX_PATH];
    DWORD len=GetModuleFileNameW(NULL,path,MAX_PATH);
    // Run values have a 260-character command-line limit, including quoting.
    if(!len || len+3+ARRAYSIZE(trayOption)>MAX_PATH)return LOGIN_ERROR;
    swprintf(command,MAX_PATH,L"\"%ls\" %ls",path,trayOption);
    DWORD size=sizeof value;
    LSTATUS rc=RegGetValueW(HKEY_CURRENT_USER,runKey,runName,RRF_RT_REG_SZ,NULL,value,&size);
    if(rc==ERROR_FILE_NOT_FOUND || rc==ERROR_PATH_NOT_FOUND)return LOGIN_OFF;
    if(rc!=ERROR_SUCCESS)return LOGIN_ERROR;
    return !lstrcmpiW(command,value)?LOGIN_ON:LOGIN_OTHER;
}
static void refreshStartup(void){
    WCHAR command[MAX_PATH];
    startAtLogin=loginState(command)==LOGIN_ON;
}
static void toggleStartup(void){
    WCHAR command[MAX_PATH];
    enum LoginState state=loginState(command);
    int enable=!startAtLogin;
    if(state==LOGIN_OTHER && enable &&
       MessageBoxW(wnd,tr(UI_LoginReplace),title,MB_YESNO|MB_DEFBUTTON2|MB_ICONQUESTION)!=IDYES)
        return;
    LSTATUS rc=ERROR_SUCCESS;
    if(state==LOGIN_ERROR)rc=ERROR_INVALID_DATA;
    else if(enable && state!=LOGIN_ON)
        rc=RegSetKeyValueW(HKEY_CURRENT_USER,runKey,runName,REG_SZ,command,
                           (DWORD)((wcslen(command)+1)*sizeof(WCHAR)));
    else if(!enable && state==LOGIN_ON)
        rc=RegDeleteKeyValueW(HKEY_CURRENT_USER,runKey,runName);
    refreshStartup();
    if(rc!=ERROR_SUCCESS || startAtLogin!=enable)
        MessageBoxW(wnd,tr(UI_LoginError),title,MB_OK|MB_ICONWARNING);
}
#endif
