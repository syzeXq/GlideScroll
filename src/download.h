#include <winhttp.h>
#include <wincred.h>
#include <bcrypt.h>
#include "manifest.h"

#define REPOSITORY L"/repos/syzeXq/GlideScroll/contents/updates/"
#define TOKEN_CAP 256
#define CRED_NAME L"GlideScroll:github.com/syzeXq/GlideScroll"
enum CheckResult {NEED_AUTH,WAITING,CHECKING,CURRENT,READY,NETWORK,ACCESS,BAD_FILE,
                  STORAGE,NO_WRITE,RECOVERY,NO_MEMORY,NOT_FOUND,FORBIDDEN};
static int validToken(const WCHAR *s){
    if(wcsncmp(s,L"github_pat_",11) || wcslen(s)<32 || wcslen(s)>=TOKEN_CAP)return 0;
    for(;*s;s++)if(!((*s>='a'&&*s<='z')||(*s>='A'&&*s<='Z')||(*s>='0'&&*s<='9')||*s=='_'))return 0;
    return 1;
}
static int readToken(WCHAR *out){
    PCREDENTIALW c=NULL;
    if(!CredReadW(CRED_NAME,CRED_TYPE_GENERIC,0,&c))return 0;
    DWORD n=c->CredentialBlobSize;
    int ok=n>0 && n<TOKEN_CAP*sizeof(WCHAR) && n%sizeof(WCHAR)==0;
    if(ok){
        memcpy(out,c->CredentialBlob,n);out[n/sizeof(WCHAR)]=0;
        ok=validToken(out);
    }
    if(n)SecureZeroMemory(c->CredentialBlob,n);
    CredFree(c);
    return ok;
}
static int storeToken(WCHAR *token){
    CREDENTIALW c={0};
    c.Type=CRED_TYPE_GENERIC;c.TargetName=CRED_NAME;
    c.UserName=L"GlideScroll";c.Persist=CRED_PERSIST_LOCAL_MACHINE;
    c.CredentialBlob=(LPBYTE)token;c.CredentialBlobSize=(DWORD)(wcslen(token)*sizeof(WCHAR));
    return CredWriteW(&c,0);
}
static int fetchGitHub(LPCWSTR path,LPCWSTR token,BYTE *out,DWORD cap,DWORD *length){
    int result=NETWORK;
    HINTERNET session=NULL,connection=NULL,request=NULL;
    WCHAR headers[512]={0};
    DWORD status=0,size=sizeof status,disable=WINHTTP_DISABLE_REDIRECTS|WINHTTP_DISABLE_COOKIES;
    *length=0;
    if(!validToken(token))return ACCESS;
    session=WinHttpOpen(L"GlideScroll/" VERSION_W,WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY,
                        WINHTTP_NO_PROXY_NAME,WINHTTP_NO_PROXY_BYPASS,0);
    if(!session)goto cleanup;
    WinHttpSetTimeouts(session,6000,8000,10000,15000);
    connection=WinHttpConnect(session,L"api.github.com",INTERNET_DEFAULT_HTTPS_PORT,0);
    if(!connection)goto cleanup;
    request=WinHttpOpenRequest(connection,L"GET",path,NULL,WINHTTP_NO_REFERER,
                               WINHTTP_DEFAULT_ACCEPT_TYPES,WINHTTP_FLAG_SECURE|WINHTTP_FLAG_REFRESH);
    if(!request || !WinHttpSetOption(request,WINHTTP_OPTION_DISABLE_FEATURE,&disable,sizeof disable))goto cleanup;
    swprintf(headers,ARRAYSIZE(headers),L"Accept: application/vnd.github.raw+json\r\n"
        L"X-GitHub-Api-Version: 2022-11-28\r\nAuthorization: Bearer %ls\r\n",token);
    if(!WinHttpSendRequest(request,headers,(DWORD)-1,NULL,0,0,0) ||
       !WinHttpReceiveResponse(request,NULL) ||
       !WinHttpQueryHeaders(request,WINHTTP_QUERY_STATUS_CODE|WINHTTP_QUERY_FLAG_NUMBER,
                            WINHTTP_HEADER_NAME_BY_INDEX,&status,&size,WINHTTP_NO_HEADER_INDEX))goto cleanup;
    if(status!=200){
        if(status==401)result=ACCESS;
        if(status==403||status==429)result=FORBIDDEN;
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
    SecureZeroMemory(headers,sizeof headers);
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
    WCHAR token[TOKEN_CAP];
    int connecting,result;
    Release release;
    BYTE *image;
} CheckJob;
typedef int (*Fetcher)(LPCWSTR,LPCWSTR,BYTE*,DWORD,DWORD*);
static int downloadNew(CheckJob *job,Fetcher fetch){
    BYTE manifest[128];
    DWORD n;
    int status=fetch(REPOSITORY L"windows-x64.txt?ref=main",job->token,manifest,sizeof manifest,&n);
    if(status!=CURRENT)return status;
    Release *r=&job->release;
    if(!parseManifest((char*)manifest,n,r))return BAD_FILE;
    if(!newer(r))return CURRENT;
    WCHAR path[180],version[16];
    MultiByteToWideChar(CP_UTF8,0,r->version,-1,version,16);
    swprintf(path,ARRAYSIZE(path),REPOSITORY L"Glide.exe?ref=v%ls",version);
    job->image=malloc(r->length+1);
    if(!job->image)return NO_MEMORY;
    status=fetch(path,job->token,job->image,r->length+1,&n);
    if(status!=CURRENT)return status;
    return verifyImage(job->image,n,r)?READY:BAD_FILE;
}
