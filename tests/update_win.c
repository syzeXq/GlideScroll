// Build this test into a disposable directory alongside a copy of updates/Glide.exe
// and windows-x64.txt. The last test replaces only the running test executable.
#define UNICODE
#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include "../src/download.h"
#include "../src/install.h"
#define CHECK(x) do{if(!(x)){printf("FAIL line %d Win32=%lu\n",__LINE__,GetLastError());return 1;}}while(0)
static int scenario;
static int fixture(LPCWSTR path,LPCWSTR unused,BYTE *out,DWORD cap,DWORD *n){
    int manifest=!wcscmp(path,REPOSITORY L"windows-x64.txt?ref=main");
    if(!manifest && wcscmp(path,REPOSITORY L"Glide.exe?ref=v9999.1"))return NETWORK;
    if(scenario==1)return ACCESS;
    if(scenario==2)return NETWORK;
    FILE *file=fopen(manifest?"windows-x64.txt":"Glide.exe","rb");
    if(!file)return NOT_FOUND;
    *n=(DWORD)fread(out,1,cap,file);fclose(file);
    if(manifest && scenario!=0){
        char *space=memchr(out,' ',*n);
        if(!space || cap<*n+10)return BAD_FILE;
        size_t rest=*n-(space-(char*)out);
        memmove(out+6,space,rest);memcpy(out,"9999.1",6);*n=(DWORD)rest+6;
    }else if(!manifest){
        if(scenario==3)out[*n-1]^=1;
        if(scenario==4)(*n)--;
        if(scenario==5)out[0]=0;
    }
    return CURRENT;
}
int main(int argc,char **argv){
    CHECK(argc==2 && !strcmp(argv[1],"--replace-test-exe"));
    WCHAR self[MAX_PATH];CHECK(GetModuleFileNameW(NULL,self,MAX_PATH));
    CHECK(wcsrchr(self,L'\\') && !wcscmp(wcsrchr(self,L'\\'),L"\\updater-test.exe"));
    int expected[]={CURRENT,ACCESS,NETWORK,BAD_FILE,BAD_FILE,BAD_FILE,READY};
    CHECK(!validToken(L"abc") && !validToken(L"github_pat_123456789012345678901234567890\r\n"));
    for(scenario=0;scenario<7;scenario++){
        CheckJob j={0};
        int result=downloadNew(&j,fixture);
        printf("scenario %d: %d\n",scenario,result);
        CHECK(result==expected[scenario]);
        if(scenario==3)CHECK(installImage(&j)==BAD_FILE);
        if(result==READY){
            int rc=installImage(&j);
            printf("replace: %d\n",rc);
            CHECK(rc==READY);
        }
        free(j.image);
    }
    puts("updater OK");
    return 0;
}
