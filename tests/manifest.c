#include "../src/manifest.h"
#include <assert.h>
#include <stdio.h>
int main(void){
    static const char digest[]="0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef";
    char buf[256];
    Release r;
    const char *bad[]={"2.4.","02.5","3.0.0.1","-1.1","3../4","5.0?","3","99999.0","3..4","2.4/..","2.4&bad"};
    for(unsigned i=0;i<sizeof bad/sizeof *bad;i++){
        snprintf(buf,sizeof buf,"%s 50000 %s",bad[i],digest);
        assert(!parseManifest(buf,strlen(buf),&r));
    }
    snprintf(buf,sizeof buf,"%s 50000 %s\r\n",GLIDE_VERSION,digest);
    assert(parseManifest(buf,strlen(buf),&r)&&!newer(&r));
    assert(r.sha[0]==1 && r.sha[31]==239 && r.length==50000);
    snprintf(buf,sizeof buf,"1.0 50000 %s",digest);
    assert(parseManifest(buf,strlen(buf),&r)&&!newer(&r));
    snprintf(buf,sizeof buf,"9999.10.1 50000 %s",digest);
    assert(parseManifest(buf,strlen(buf),&r)&&newer(&r));
    assert(!parseManifest(buf,strlen(buf)-1,&r));
    buf[20]='z';assert(!parseManifest(buf,strlen(buf),&r));
    snprintf(buf,sizeof buf,"3.1 8388609 %s",digest);
    assert(!parseManifest(buf,strlen(buf),&r));
    snprintf(buf,sizeof buf,"3.1 4096 %s\nignored",digest);
    assert(!parseManifest(buf,strlen(buf),&r));
    puts("manifest OK");
}
