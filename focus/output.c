#ifdef __APPLE__
#define _DARWIN_C_SOURCE
#endif
#define _POSIX_C_SOURCE 200809L
#include "output.h"
#include "view.h"
#include <stdio.h>

#include <errno.h>
#include <locale.h>

// Embed only the decoded RGB pixels. No path, scanner metadata, remote resource or service.
static void encode(FILE *fp,const Image *im){
    const char *b64="ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    char buf[8192];size_t used=0;
    for(size_t i=0;i<(size_t)im->w*im->h;++i){
        const Byte *p=im->rgb+3*i;
        unsigned a=65536u*p[0]+256u*p[1]+p[2];
        for(int s=18;s>=0;s-=6)buf[used++]=b64[(a>>s)&63];
        if(used==sizeof(buf)){fwrite(buf,1,used,fp);used=0;}
    }
    fwrite(buf,1,used,fp);
}
/* Use a temporary file next to the destination, then replace it atomically. */
int sc_html(const PathChar *path,const Image *im,const Mark *points,int n,int reference){
#ifdef _WIN32
    size_t len=wcslen(path);
    wchar_t *tmp=malloc((len+64)*sizeof(*tmp));
    if(!tmp){errno=ENOMEM;return 0;}
    int fd=-1;
    for(int i=0;i<100 && fd==-1;i++){
        swprintf(tmp,len+64,L"%ls.tmp.%lu.%lu.%d",path,GetCurrentProcessId(),GetCurrentThreadId(),i);
        errno_t err=_wsopen_s(&fd,tmp,_O_CREAT|_O_WRONLY|_O_EXCL|_O_BINARY,_SH_DENYRW,_S_IREAD|_S_IWRITE);
        if(err!=EEXIST)break;
    }
    if(fd==-1){free(tmp);return 0;}
    FILE *fp=_fdopen(fd,"wb");
    if(!fp)_close(fd);
#else
    size_t len=strlen(path);
    char *tmp=malloc(len+16);
    if(!tmp){errno=ENOMEM;return 0;}
    memcpy(tmp,path,len);strcpy(tmp+len,".tmp.XXXXXX");
    int fd=mkstemp(tmp);
    if(fd<0){free(tmp);return 0;}
    FILE *fp=fdopen(fd,"wb");
    if(!fp)close(fd);
#endif
    int ok=0;
    if(fp){
#ifdef _WIN32
        _locale_t numeric=_create_locale(LC_NUMERIC,"C");
#define PRINT(fmt,...) _fprintf_l(fp,fmt,numeric,__VA_ARGS__)
#else
        locale_t numeric=newlocale(LC_NUMERIC_MASK,"C",(locale_t)0);
#define PRINT(fmt,...) fprintf(fp,fmt,__VA_ARGS__)
#endif
        if(numeric){
#ifndef _WIN32
            locale_t old=uselocale(numeric);
#endif
            fputs(begin_html,fp);
            PRINT("{\"w\":%d,\"h\":%d,\"source\":\"%s / L%d\",\"mpp\":%.8g,\"reference\":%s,\"points\":[",
                    im->w,im->h,im->format,im->level,im->mpp,reference?"true":"false");
            for(int i=0;i<n;i++){
                const Mark *p=points+i;
                PRINT("%s[%.4f,%.4f,%d,%d,%.12g,%.12g,%d,%d,%d]",i?",":"",p->x,p->y,p->label,
                        p->truth,p->base,p->adjust,p->reason,p->alternative,p->detail);
            }
            fputs("],\"rgb\":\"",fp);encode(fp,im);fputs("\"}",fp);fputs(end_html,fp);
#ifdef _WIN32
            _free_locale(numeric);
#else
            uselocale(old);freelocale(numeric);
#endif
            ok=!ferror(fp);
        }
        if(fclose(fp)!=0)ok=0;
    }
#ifdef _WIN32
    if(ok && !MoveFileExW(tmp,path,MOVEFILE_REPLACE_EXISTING|MOVEFILE_WRITE_THROUGH)){
        ok=0;errno=EACCES;
    }
    if(!ok){int err=errno;_wunlink(tmp);errno=err?err:EIO;}
#else
    if(ok)ok=rename(tmp,path)==0;
    if(!ok){int err=errno;unlink(tmp);errno=err?err:EIO;}
#endif
    free(tmp);return ok;
}
