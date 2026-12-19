// Commit only a verified in-memory image. Keep the old executable for rollback.
// All three names are on the same volume. Never overwrite an unrelated file.
static WCHAR installedPath[MAX_PATH];
static int installImage(CheckJob *j){
    if(!j->image || !newer(&j->release) ||
       !verifyImage(j->image,j->release.length,&j->release))return BAD_FILE;
    DWORD len=GetModuleFileNameW(NULL,installedPath,MAX_PATH);
    if(!len || len>=MAX_PATH-40)return NO_WRITE;
    WCHAR tmp[MAX_PATH],backup[MAX_PATH];
    swprintf(tmp,MAX_PATH,L"%ls.%lu.part",installedPath,GetCurrentProcessId());
    HANDLE file=CreateFileW(tmp,GENERIC_WRITE|GENERIC_READ,0,NULL,CREATE_NEW,
                            FILE_ATTRIBUTE_NORMAL,NULL);
    if(file==INVALID_HANDLE_VALUE)return NO_WRITE;
    DWORD size=j->release.length,n=0;
    int ok=WriteFile(file,j->image,size,&n,NULL) && n==size && FlushFileBuffers(file)
           && SetFilePointer(file,0,NULL,FILE_BEGIN)==0
           && ReadFile(file,j->image,size,&n,NULL) && n==size
           && verifyImage(j->image,n,&j->release);
    CloseHandle(file);
    if(!ok){DeleteFileW(tmp);return NO_WRITE;}
    int moved=0;
    for(int i=0;i<100;i++){
        swprintf(backup,MAX_PATH,L"%ls.v%ls.%d.bak",installedPath,VERSION_W,i);
        if(MoveFileExW(installedPath,backup,MOVEFILE_WRITE_THROUGH)){moved=1;break;}
        DWORD err=GetLastError();
        if(err!=ERROR_ALREADY_EXISTS && err!=ERROR_FILE_EXISTS)break;
    }
    if(!moved){DeleteFileW(tmp);return NO_WRITE;}
    if(MoveFileExW(tmp,installedPath,MOVEFILE_WRITE_THROUGH))return READY;
    if(!MoveFileExW(backup,installedPath,MOVEFILE_WRITE_THROUGH))return RECOVERY;
    DeleteFileW(tmp);
    return NO_WRITE;
}
