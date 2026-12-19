#include <winhttp.h>
#include <bcrypt.h>
#include "manifest.h"

#define REPOSITORY L"/syzeXq/GlideScroll/refs/"
#define MANIFEST_PATH REPOSITORY L"heads/main/updates/windows-x64.txt"
enum CheckResult {WAITING,CHECKING,CURRENT,READY,NETWORK,BAD_FILE,
                  NO_WRITE,RECOVERY,NO_MEMORY,NOT_FOUND,FORBIDDEN};
static int fetchGitHub(LPCWSTR path,BYTE *out,DWORD cap,DWORD *length){
    int result=NETWORK;
    HINTERNET session=NULL,connection=NULL,request=NULL;
    DWORD status=0,size=sizeof status,disable=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES;
    *length=0;
    session=WinHttpOpen(L"GlideScroll/" VERSION_W,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if(!session)goto cleanup;
    WinHttpSetTimeouts(session,6000,8000,10000,15000);
    connection=WinHttpConnect(session,L"raw.githubusercontent.com",INTERNET_DEFAULT_HTTPS_PORT,0);
    if(!connection)goto cleanup;
    request=WinHttpOpenRequest(connection,L"GET",path,NULL,WINHTTP_NO_REFERER,
                               WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH);
    if(!request || !WinHttpSetOption(request,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof disable))goto cleanup;
    if(!WinHttpSendRequest(request,WINHTTP_NO_ADDITIONAL_HEADERS,0,NULL,0,0,0) ||
       !WinHttpReceiveResponse(request,NULL) ||
       !WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX))goto cleanup;
    if(status!=200){
        if(status==401||status==403||status==429)result=FORBIDDEN;
        if(status==404)result=NOT_FOUND;
        goto cleanup;
    }
    while(*length<cap){
        DWORD got=0;
        if(!WinHttpReadData(request,out+*length,cap-*length,&got))goto cleanup;
        if(!got){result=CURRENT;goto cleanup;}
        *length+=got;
    }
    result=BAD_FILE;
cleanup:
    if(request)WinHttpCloseHandle(request);
    if(connection)WinHttpCloseHandle(connection);
    if(session)WinHttpCloseHandle(session);
    return result;
}
static int verifyImage(BYTE *bytes,DWORD len,const Release *r){
    if(len!=r->length || len<4096 || len>MAX_UPDATE_BYTES)return 0;
    DWORD pe=0;
    memcpy(&pe,bytes+0x3c,sizeof pe);
    if(bytes[0]!='M'||bytes[1]!='Z'||pe<64||pe>len-96||
       memcmp(bytes+pe,"PE\0\0\x64\x86",6)||bytes[pe+24]!=11||bytes[pe+25]!=2)return 0;
    BCRYPT_ALG_HANDLE alg=NULL;
    BYTE digest[32];
    if(BCryptOpenAlgorithmProvider(&alg,BCRYPT_SHA256_ALGORITHM,NULL,0)<0)return 0;
    NTSTATUS rc=BCryptHash(alg,NULL,0,bytes,len,digest,sizeof digest);
    BCryptCloseAlgorithmProvider(alg,0);
    return rc>=0 && !memcmp(digest,r->sha,32);
}
typedef struct {
    int result;
    Release release;
    BYTE *image;
} CheckJob;
typedef int (*Fetcher)(LPCWSTR,BYTE*,DWORD,DWORD*);
static int downloadNew(CheckJob *job,Fetcher fetch){
    BYTE manifest[128];
    DWORD n;
    int status=fetch(MANIFEST_PATH,manifest,sizeof manifest,&n);
    if(status!=CURRENT)return status;
    Release *r=&job->release;
    if(!parseManifest((char*)manifest,n,r))return BAD_FILE;
    if(!newer(r))return CURRENT;
    WCHAR path[180],version[16];
    MultiByteToWideChar(CP_UTF8,0,r->version,-1,version,16);
    swprintf(path,ARRAYSIZE(path),REPOSITORY L"tags/v%ls/updates/Glide.exe",version);
    job->image=malloc(r->length+1);
    if(!job->image)return NO_MEMORY;
    status=fetch(path,job->image,r->length+1,&n);
    if(status!=CURRENT)return status;
    return verifyImage(job->image,n,r)?READY:BAD_FILE;
}
