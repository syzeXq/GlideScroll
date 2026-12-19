// UI thread only. Store basenames, never full paths or window titles.
#define MAX_APPS 128
#define PER_PAGE 6
typedef wchar_t AppName[260];
static AppName excluded[MAX_APPS],available[MAX_APPS];
static int excludedCount,availableCount,pageIndex,choosing;
static int tabIndex,theme,accent;
static AppName recentName;
static DWORD recentPid;
static HANDLE recentHandle;

static int isExe(LPCWSTR name){
    size_t n=wcslen(name);
    return n>4 && n<260 && !wcspbrk(name,L"\\/:*?\"<>|") && !lstrcmpiW(name+n-4,L".exe");
}
static int contains(AppName *names,int count,LPCWSTR name){
    for(int i=0;i<count;i++)if(!lstrcmpiW(names[i],name))return 1;
    return 0;
}
static int executable(HANDLE process,AppName out){
    wchar_t path[4096];DWORD size=ARRAYSIZE(path);
    if(!QueryFullProcessImageNameW(process,0,path,&size))return 0;
    LPCWSTR base=wcsrchr(path,L'\\');
    base=base?base+1:path;
    if(!isExe(base))return 0;
    lstrcpyW(out,base);return 1;
}
static int excludedPoint(POINT p){
    if(!excludedCount && tabIndex!=1)return 0;
    HWND h=root(p);
    if(h==wnd)return tabIndex==1;
    if(!excludedCount)return 0;
    DWORD pid=0;
    GetWindowThreadProcessId(h,&pid);
    if(!pid)return 1;
    if(pid!=recentPid || !recentHandle || WaitForSingleObject(recentHandle,0)!=WAIT_TIMEOUT){
        if(recentHandle)CloseHandle(recentHandle);
        recentHandle=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION|SYNCHRONIZE,FALSE,pid);
        recentPid=pid;recentName[0]=0;
        if(!recentHandle || !executable(recentHandle,recentName))return 1;
    }
    return !recentName[0] || contains(excluded,excludedCount,recentName);
}
static void loadApps(void){
    static wchar_t buf[MAX_APPS*260+2];
    DWORD size=sizeof buf;
    if(!RegGetValueW(HKEY_CURRENT_USER,key,L"ExcludedApps",RRF_RT_REG_MULTI_SZ,NULL,buf,&size)){
        buf[ARRAYSIZE(buf)-1]=0;
        for(WCHAR *s=buf;s<buf+ARRAYSIZE(buf)-1 && *s && excludedCount<MAX_APPS;s+=wcslen(s)+1)
            if(isExe(s) && !contains(excluded,excludedCount,s))lstrcpyW(excluded[excludedCount++],s);
    }else{
        DWORD old=0;size=sizeof old;
        if(!RegGetValueW(HKEY_CURRENT_USER,key,L"SkipWeb22",RRF_RT_REG_DWORD,NULL,&old,&size) && old){
            lstrcpyW(excluded[excludedCount++],L"chrome.exe");
            lstrcpyW(excluded[excludedCount++],L"msedge.exe");
        }
    }
}
static void saveApps(void){
    static wchar_t buf[MAX_APPS*260+2];
    int n=0;
    for(int i=0;i<excludedCount;i++){
        lstrcpyW(buf+n,excluded[i]);n+=lstrlenW(excluded[i])+1;
    }
    if(!n)buf[n++]=0;
    buf[n++]=0;
    if(RegSetKeyValueW(HKEY_CURRENT_USER,key,L"ExcludedApps",REG_MULTI_SZ,buf,n*sizeof(WCHAR)))
        MessageBoxW(wnd,L"Список исключений сохранится только до выхода.",title,MB_ICONWARNING);
}
static void addApp(LPCWSTR name){
    if(!isExe(name))return;
    int i=0;
    while(i<excludedCount && lstrcmpiW(excluded[i],name))i++;
    if(i==excludedCount){
        if(i>=MAX_APPS){MessageBoxW(wnd,L"В списке уже 128 программ.",title,MB_OK);return;}
        lstrcpyW(excluded[excludedCount++],name);
        saveApps();
    }
    choosing=0;pageIndex=i/PER_PAGE;
}
static void removeApp(int i){
    if(i<0 || i>=excludedCount)return;
    excludedCount--;
    memmove(excluded+i,excluded+i+1,(excludedCount-i)*sizeof(AppName));
    if(pageIndex && pageIndex*PER_PAGE>=excludedCount)pageIndex--;
    saveApps();
}
static BOOL CALLBACK collectWindow(HWND h,LPARAM unused){
    if(!IsWindowVisible(h) || !GetWindowTextLengthW(h) || h==wnd)return TRUE;
    DWORD pid=0;GetWindowThreadProcessId(h,&pid);
    if(!pid || pid==GetCurrentProcessId())return TRUE;
    HANDLE process=OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION,FALSE,pid);
    if(process){
        AppName name;
        if(executable(process,name) && !contains(excluded,excludedCount,name) &&
            !contains(available,availableCount,name))lstrcpyW(available[availableCount++],name);
        CloseHandle(process);
    }
    return availableCount<MAX_APPS;
}
static int compareNames(const void *a,const void *b){return lstrcmpiW(a,b);}
static void listWindows(void){
    choosing=1;pageIndex=0;availableCount=0;
    EnumWindows(collectWindow,0);
    qsort(available,availableCount,sizeof(AppName),compareNames);
}
static void browseFile(void){
    WCHAR file[4096]={0};
    OPENFILENAMEW f={0};
    f.lStructSize=sizeof f;f.hwndOwner=wnd;f.lpstrFile=file;f.nMaxFile=ARRAYSIZE(file);
    f.lpstrTitle=L"Отключить Glide для программы";
    f.lpstrFilter=L"Программы (*.exe)\0*.exe\0";
    f.Flags=OFN_FILEMUSTEXIST|OFN_PATHMUSTEXIST|OFN_NOCHANGEDIR|OFN_EXPLORER;
    if(GetOpenFileNameW(&f)){
        if(isExe(file+f.nFileOffset))addApp(file+f.nFileOffset);
        else MessageBoxW(wnd,L"Выберите файл программы с расширением .exe.",title,MB_OK);
    }
}
