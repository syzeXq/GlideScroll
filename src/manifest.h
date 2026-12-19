#ifndef GLIDE_MANIFEST_H
#define GLIDE_MANIFEST_H
#include <string.h>
#include <stdint.h>
#include "version.h"
#define MAX_UPDATE_BYTES (8u*1024*1024)
typedef struct {
    char version[16];
    unsigned parts[3], length;
    unsigned char sha[32];
} Release;

static int parseVersion(const char *s,unsigned *out){
    for(int i=0;i<3;i++)out[i]=0;
    for(int i=0;i<3;i++){
        if(*s<'0'||*s>'9'||(*s=='0' && s[1]>='0' && s[1]<='9'))return 0;
        do{
            out[i]=out[i]*10+(*s++-'0');
            if(out[i]>9999)return 0;
        }while(*s>='0'&&*s<='9');
        if(!*s)return i>0;
        if(*s++!='.')return 0;
    }
    return 0;
}
static int newer(const Release *r){
    unsigned local[3];
    if(!parseVersion(GLIDE_VERSION,local))return 0;
    for(int i=0;i<3;i++)if(local[i]!=r->parts[i])return r->parts[i]>local[i];
    return 0;
}
static int parseManifest(const char *data,size_t n,Release *r){
    // A single ASCII line. The server cannot specify URLs, commands or paths.
    if(n && data[n-1]=='\n')n--;
    if(n && data[n-1]=='\r')n--;
    if(n<70 || n>96 || memchr(data,0,n))return 0;
    memset(r,0,sizeof *r);
    const char *sep=memchr(data,' ',n);
    if(!sep || (size_t)(sep-data)>=sizeof r->version)return 0;
    memcpy(r->version,data,sep-data);
    if(!parseVersion(r->version,r->parts))return 0;
    const char *s=sep+1,*end=data+n;
    while(s<end && *s>='0' && *s<='9'){
        r->length=r->length*10+(*s++-'0');
        if(r->length>MAX_UPDATE_BYTES)return 0;
    }
    if(r->length<4096 || end-s!=65 || *s++!=' ')return 0;
    for(int i=0;i<64;i++){
        const char *digits="0123456789abcdef";
        const char *pos=strchr(digits,s[i]);
        if(!pos)return 0;
        r->sha[i/2]=(unsigned char)(r->sha[i/2]*16+(pos-digits));
    }
    return 1;
}
#endif
