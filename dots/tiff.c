// Classic TIFF and BigTIFF. Decode strips or tiles without loading the full pyramid.
#include "image.h"
typedef struct {const Byte *s;size_t n;int le,big;} File;
typedef struct {const Byte *p;size_t count;int size,type;} Field;
typedef struct {
    Field v[348];uint64_t next;
    int w,h,tw,th,bps,channels,codec,tiled,planar,predict,color;
    double mpp;
} Page;
static uint64_t val(const File *f,const Byte *p,int b) {
    uint64_t q=0;
    for(int k=0;k<b;k++)q=q*256+p[f->le?b-1-k:k];
    return q;
}
static uint64_t get(const File *f,Field a,size_t i){
    return i>=a.count?0:val(f,a.p+a.size*i,a.size);
}
static int number(const File *f,Page *p,int tag,int def){
    if(!p->v[tag].count)return def;
    uint64_t x=get(f,p->v[tag],0);return x>INT32_MAX?-1:(int)x;
}
static int directory(const File *f,uint64_t at,Page *p){
    int b=f->big?8:4,u=f->big?8:2;
    memset(p,0,sizeof(*p));
    if(!fits(f->n,at,u))return 0;
    uint64_t entries=val(f,f->s+at,u);at+=u;
    if(entries>8192||!fits(f->n,at,entries*(4+2*b)+b))return 0;
    for(size_t i=0;i<entries;i++,at+=4+2*b){
        const Byte *q=f->s+at;
        int t=val(f,q,2),type=val(f,q+2,2);
        if(t>=348)continue;
        int sizes[]={0,1,1,2,4,8,1,1,2,4,8,4,8,4,0,0,8,8,8};
        if(type>18||!sizes[type])continue;
        int z=sizes[type];uint64_t count=val(f,q+4,b);
        if(!count||count>f->n/(unsigned)z)continue;
        uint64_t pos=at+4+b;
        if(count*z>(uint64_t)b)pos=val(f,f->s+pos,b);
        if(!fits(f->n,pos,count*z))return 0;
        p->v[t]=(Field){f->s+pos,(size_t)count,z,type};
    }
    p->next=val(f,f->s+at,b);
    p->w=number(f,p,256,0);p->h=number(f,p,257,0);
    p->tiled=p->v[324].count>0;
    p->tw=p->tiled?number(f,p,322,0):p->w;
    p->th=p->tiled?number(f,p,323,0):number(f,p,278,p->h);
    if(!p->tiled&&(p->th>p->h||p->th<0))p->th=p->h;
    p->bps=number(f,p,258,1);p->channels=number(f,p,277,1);
    p->planar=number(f,p,284,1);p->codec=number(f,p,259,1);
    p->predict=number(f,p,317,1);p->color=number(f,p,262,0);
    Field d=p->v[270];
    for(size_t k=0;k+5<d.count&&k<32768;++k)if(!memcmp(d.p+k,"MPP =",5)||!memcmp(d.p+k,"MPP= ",5)){
        char text[48]={0};size_t len=d.count-k-5;if(len>47)len=47;
        memcpy(text,d.p+k+5,len);p->mpp=strtod(text,NULL);break;
    }
    Field xr=p->v[282];
    if(!(p->mpp>.05&&p->mpp<=20)&&xr.type==5&&xr.count){
        int unit=number(f,p,296,2);double den=val(f,xr.p,4);
        if(den>0&&(unit==2||unit==3))p->mpp=(unit==2?25400.:10000.)*val(f,xr.p+4,4)/den;
    }
    if(!(p->mpp>=.05&&p->mpp<=20))p->mpp=0;
    return p->w>0&&p->h>0&&p->w<=2000000&&p->h<=2000000;
}
static int supported(const File *f,Page *p){
    if(p->tw<=0||p->th<=0||p->tw>2000000||p->th>2000000||
       (p->bps!=8&&p->bps!=16)||(p->channels!=3&&p->channels!=4)||
       (p->planar!=1&&p->planar!=2)||(p->predict!=1&&p->predict!=2)||
       number(f,p,274,1)!=1||number(f,p,339,1)!=1)return 0;
    for(size_t k=1;k<p->v[258].count;k++)if(get(f,p->v[258],k)!=(unsigned)p->bps)return 0;
    if(p->codec==7)return p->planar==1&&p->channels==3&&p->bps==8&&(p->color==2||p->color==6);
    return p->color==2&&(p->codec==1||p->codec==5||p->codec==8||p->codec==32946||p->codec==32773);
}
static int lzw(const Byte *in,size_t n,Byte *out,size_t total){
    uint16_t prev[4096];Byte tail[4096],stack[4096];
    int bits=9,next=258,old=-1,first=0;size_t at=0,used=0;
    while(used<total){
        if(at/8>=n)return 0;
        int code=0;
        for(int i=0;i<bits;i++,at++){
            if(at/8>=n)return 0;
            code=(code<<1)|((in[at/8]>>(7-at%8))&1);
        }
        if(code==256){next=258;bits=9;old=-1;continue;}
        if(code==257||code>next||(old<0&&code>=256))return 0;
        int cur=code,k=0;
        if(cur==next){stack[k++]=first;cur=old;}
        while(cur>=258){
            if(cur>=next||k>=4095)return 0;
            stack[k++]=tail[cur];cur=prev[cur];
        }
        first=cur;stack[k++]=first;
        if((size_t)k>total-used)return 0;
        while(k)out[used++]=stack[--k];
        if(old>=0&&next<4096){
            prev[next]=old;tail[next++]=first;
            if(next==(1<<bits)-1&&bits<12)bits++;
        }
        old=code;
    }
    return used==total;
}
static int expand(int codec,const Byte *p,size_t n,Byte *dst,size_t want){
    if(codec==1){if(n<want)return 0;memcpy(dst,p,want);return 1;}
    if(codec==5)return lzw(p,n,dst,want);
    if(codec==8||codec==32946)return sc_inflate(p,n,dst,want,1);
    size_t i=0,o=0;
    while(i<n&&o<want){
        int v=p[i++];if(v==128)continue;
        size_t k=v<128?v+1:257-v;
        if(k>want-o)return 0;
        if(v<128){if(k>n-i)return 0;memcpy(dst+o,p+i,k);i+=k;}
        else{if(i>=n)return 0;memset(dst+o,p[i++],k);}
        o+=k;
    }
    return o==want;
}
static int raster(const File *f,Page *p,Image *im){
    int nx=(p->w+p->tw-1)/p->tw,ny=(p->h+p->th-1)/p->th;
    int planes=p->planar==2?p->channels:1,channels=p->channels/planes,b=p->bps/8;
    Field offsets=p->v[p->tiled?324:273],sizes=p->v[p->tiled?325:279];
    size_t count=(size_t)nx*ny*planes;
    if(count>10000000||count>offsets.count||count>sizes.count||
       (size_t)p->tw*p->th>64000000)return 0;
    // Bound the preview even on single-level scans. Pixel coordinates are reported at this level.
    int step=(int)fmax(1.,ceil(fmax(p->w,p->h)/6000.));
    if(im->mpp>0)step=(int)fmax(step,round(3./im->mpp));
    im->mpp*=step;im->w=(p->w+step-1)/step;im->h=(p->h+step-1)/step;
    if(!dimensions(im->w,im->h))return 0;
    size_t pixels=(size_t)im->w*im->h;
    im->rgb=malloc(3*pixels);if(!im->rgb)return 0;
    memset(im->rgb,255,3*pixels);
    int ok=0;Byte *buf=NULL;
    int extra=number(f,p,338,0);
    for(size_t k=0;k<count;k++){
        uint64_t pos=get(f,offsets,k),len=get(f,sizes,k);
        int x0=(int)(k%nx)*p->tw,y0=(int)(k/nx%ny)*p->th,plane=(int)(k/nx/ny);
        int tw=p->tw,th=!p->tiled&&p->th>p->h-y0?p->h-y0:p->th;
        if(!pos&&!len)continue;
        if(!pos||!len||!fits(f->n,pos,len))goto done;
        const Byte *data=f->s+pos;
        if(p->codec==7){
            Image tile={0};
            if(!sc_jpeg(data,len,&tile,p->v[347].p,p->v[347].count*p->v[347].size,p->color==2))goto done;
            buf=tile.rgb;
            if(tile.w!=tw||tile.h!=th)goto done;
        }else{
            size_t size=(size_t)tw*th*channels*b;
            buf=malloc(size);
            if(!buf||!expand(p->codec,data,len,buf,size))goto done;
            if(p->predict==2)for(int y=0;y<th;y++){
                Byte *r=buf+(size_t)y*tw*channels*b;
                for(int i=channels;i<tw*channels;i++){
                    if(b==1)r[i]+=r[i-channels];
                    else{
                        unsigned v=val(f,r+2*i,2)+val(f,r+2*(i-channels),2);
                        r[2*i+f->le]=v>>8;r[2*i+!f->le]=v;
                    }
                }
            }
        }
        for(int yy=(y0+step-1)/step;yy<im->h&&yy*step<y0+th;++yy)
         for(int xx=(x0+step-1)/step;xx<im->w&&xx*step<x0+tw;++xx){
            Byte *dest=im->rgb+3*((size_t)yy*im->w+xx);
            const Byte *in=buf+((size_t)(yy*step-y0)*tw+xx*step-x0)*channels*b+(b==2&&f->le);
            if(planes>1&&plane<3)dest[plane]=*in;
            if(planes==1)for(int i=0;i<3;i++)dest[i]=in[i*b];
            if(p->channels==4&&(planes==1||plane==3)&&(extra==1||extra==2)){
                int a=in[(channels-1)*b];
                for(int i=0;i<3;++i)dest[i]=extra==1?clip(dest[i]+255-a):255-(255-dest[i])*a/255;
            }
        }
        free(buf);buf=NULL;
    }
    ok=1;
done:
    free(buf);if(!ok){free(im->rgb);im->rgb=NULL;}
    return ok;
}
int sc_tiff(const Byte *s,size_t n,Image *im,int level){
    if(n<8)return 0;
    File f={.s=s,.n=n,.le=s[0]=='I'};
    int magic=val(&f,s+2,2);f.big=magic==43;
    if(f.big?(n<16||val(&f,s+4,2)!=8||val(&f,s+6,2)):magic!=42)return 0;
    uint64_t queue[128]={val(&f,s+(f.big?8:4),f.big?8:4)};
    int count=1,chosen=-1;Page base={0},best={0};double error=1e30;
    for(int i=0;i<count;i++){
        Page p;
        if(!directory(&f,queue[i],&p))return 0;
        if(!i)base=p;
        Field sub=p.v[330];
        if(p.next&&count<128)queue[count++]=p.next;
        for(size_t k=0;k<sub.count&&count<128;k++)queue[count++]=get(&f,sub,k);
        if(level>=0&&level!=i)continue;
        if(level<0&&i&&(!p.tiled||p.w>=base.w||
           fabs((double)p.w*base.h/(p.h*(double)base.w)-1.)>.04))continue;
        if(!supported(&f,&p)){if(level==i)return 0;continue;}
        double scale=(double)base.w/p.w;
        double wanted=im->mpp>0?im->mpp:base.mpp;
        double cost=wanted>0?fabs(log(wanted*scale/3.)):fabs(log(fmax(p.w,p.h)/3000.));
        if(i==0&&!wanted&&fmax(p.w,p.h)<=6000)cost=0;
        if(cost<error){error=cost;best=p;chosen=i;}
        if(level>=0||error==0)break;
    }
    if(chosen<0)return 0;
    im->level=chosen;im->format=f.big?"BigTIFF":"TIFF";
    im->mpp=(im->mpp>0?im->mpp:base.mpp)*base.w/best.w;
    return raster(&f,&best,im);
}
