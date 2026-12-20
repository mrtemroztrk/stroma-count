// 8-bit Huffman JPEG. Standalone images and JPEG-compressed TIFF blocks.
// Decoding is bounded to the current segment or tile.
#include "image.h"
typedef struct {int count[17],len;Byte val[256];} JHuff;
typedef struct {
    int id,h,v,tq,td,ta,dc,bw,bh,has_dc;
    int16_t *coeff;
    Byte *samples;
} Component;
typedef struct {
    JHuff ht[2][4];
    int q[4][64],w,h,n,hmax,vmax,mx,my,progressive,restart,adobe,scans;
    Component comp[3];
} JPEG;
typedef struct {const Byte *cur,*end;unsigned reg;int n,bad;} Input;
static const int zig[64]={
 0,1,8,16,9,2,3,10,17,24,32,25,18,11,4,5,12,19,26,33,40,48,41,34,27,20,13,6,7,14,21,28,
 35,42,49,56,57,50,43,36,29,22,15,23,30,37,44,51,58,59,52,45,38,31,39,46,53,60,61,54,47,55,62,63};
static int bits(Input *r,int n){
    if(r->bad)return 0;
    while(r->n<n){
        if(r->cur==r->end){r->bad=1;return 0;}
        unsigned x=*r->cur++;
        if(x==255&&(r->cur==r->end||*r->cur++!=0)){r->bad=1;return 0;}
        r->reg=(r->reg<<8)|x;r->n+=8;
    }
    r->n-=n;
    return (r->reg>>r->n)&((1u<<n)-1);
}
static int decode(Input *r,const JHuff *t){
    int k=0,s=0;
    for(int j=1;j<=16;j++){
        k=2*k+bits(r,1);
        if(k<t->count[j])return t->val[s+k];
        k-=t->count[j];s+=t->count[j];
    }
    r->bad=1;return 0;
}
static int receive(Input *r,int n){
    if(!n)return 0;
    int x=bits(r,n);
    return x<(1<<(n-1))?x+1-(1<<n):x;
}
static int refine(Input *r,int16_t *v,int bit){
    if(bits(r,1)&&!(abs(*v)&bit)){
        int x=*v+(*v<0?-bit:bit);
        if(abs(x)>32767)return 0;
        *v=(int16_t)x;
    }
    return !r->bad;
}
static int block(JPEG *j,Input *r,Component *c,int16_t *v,int start,int end,int high,int low,int *run){
    int k=start,bit=1<<low;
    if(!start){
        if(high)v[0]=(int16_t)(v[0]|(bits(r,1)*bit));
        else{
            int len=decode(r,&j->ht[0][c->td]);
            if(len>11)return 0;
            c->dc+=receive(r,len);
            if(abs(c->dc)>32767/bit)return 0;
            v[0]=(int16_t)(c->dc*bit);
        }
        if(end==0)return !r->bad;
        k=1;
    }
    if(!high){
        if(*run){--*run;return 1;}
        while(k<=end){
            int b=decode(r,&j->ht[1][c->ta]),z=b>>4,len=b&15;
            if(!len){
                if(z==15){k+=16;if(k>end+1)return 0;continue;}
                *run=(1<<z)-1+bits(r,z);break;
            }
            k+=z;
            if(k>end||len>10)return 0;
            int x=receive(r,len)*bit;if(abs(x)>32767)return 0;
            v[zig[k++]]=(int16_t)x;
        }
    }else{
        while(k<=end&&!*run){
            int b=decode(r,&j->ht[1][c->ta]),z=b>>4,len=b&15,add=0;
            if(len>1)return 0;
            if(len)add=bits(r,1)?bit:-bit;
            else if(z<15){*run=(1<<z)+bits(r,z);break;}
            else z=16;
            while(k<=end){
                int16_t *p=v+zig[k];
                if(*p){if(!refine(r,p,bit))return 0;}
                else if(z)--z;
                else break;
                k++;
                if(!add&&!z)break;
            }
            if(add){if(k>end)return 0;v[zig[k++]]=(int16_t)add;}
        }
        if(*run){
            for(;k<=end;k++)if(v[zig[k]]&&!refine(r,v+zig[k],bit))return 0;
            --*run;
        }
    }
    return !r->bad;
}
static int scan(JPEG *j,const Byte *p,size_t n,Input *in){
    if(!n||!j->n||++j->scans>128)return 0;
    int count=*p;
    if(count<1||count>j->n||n!=(size_t)(4+2*count))return 0;
    Component *list[3]={0};
    int start=p[n-3],last=p[n-2],hi=p[n-1]>>4,lo=p[n-1]&15;
    if(start>last||last>=64||lo>13||hi>13||(hi&&hi!=lo+1))return 0;
    if(j->progressive?(start?count!=1:last!=0):(start||last!=63||hi||lo))return 0;
    for(int i=0;i<count;++i){
        for(int k=0;k<j->n;k++)if(j->comp[k].id==p[1+2*i])list[i]=j->comp+k;
        Component *c=list[i];if(!c)return 0;
        for(int k=0;k<i;++k)if(c==list[k])return 0;
        c->td=p[2+2*i]>>4;c->ta=p[2+2*i]&15;c->dc=0;
        if(c->td>3||c->ta>3)return 0;
        if(!start&&!hi){if(c->has_dc)return 0;c->has_dc=1;}
        else if(!c->has_dc)return 0;
    }
    int mx=j->mx,my=j->my;
    if(count==1){
        mx=(j->w*list[0]->h+8*j->hmax-1)/(8*j->hmax);
        my=(j->h*list[0]->v+8*j->vmax-1)/(8*j->vmax);
    }
    int run=0,rst=0;
    for(int y=0;y<my;y++)for(int x=0;x<mx;x++){
        int m=y*mx+x;
        if(j->restart&&m&&!(m%j->restart)){
            in->n=0;in->reg=0;
            if(in->cur==in->end||*in->cur!=255)return 0;
            while(in->cur<in->end&&*in->cur==255)++in->cur;
            if(in->cur==in->end||*in->cur++!=208+(rst++%8))return 0;
            run=0;for(int k=0;k<count;++k)list[k]->dc=0;
        }
        for(int a=0;a<count;a++){
            Component *c=list[a];int hh=count==1?1:c->h,vv=count==1?1:c->v;
            for(int b=0;b<vv;b++)for(int l=0;l<hh;l++){
                size_t off=((size_t)(y*vv+b)*c->bw+x*hh+l)*64;
                if(!block(j,in,c,c->coeff+off,start,last,hi,lo,&run))return 0;
            }
        }
    }
    return !in->bad;
}
static int frame(JPEG *j,const Byte *p,size_t n,int marker){
    if(j->n||n<6||p[0]!=8||p[5]!=3||n!=15)return 0;
    j->w=be16(p+3);j->h=be16(p+1);j->n=p[5];j->progressive=marker==194;
    if(!dimensions(j->w,j->h))return 0;
    for(int i=0;i<j->n;i++){
        Component *c=j->comp+i;
        c->id=p[6+i*3];c->h=p[7+i*3]>>4;c->v=p[7+i*3]&15;c->tq=p[8+i*3];
        if(!c->h||!c->v||c->h>4||c->v>4||c->tq>3)return 0;
        if(c->h>j->hmax)j->hmax=c->h;
        if(c->v>j->vmax)j->vmax=c->v;
    }
    j->mx=(j->w+8*j->hmax-1)/(8*j->hmax);j->my=(j->h+8*j->vmax-1)/(8*j->vmax);
    for(int i=0;i<j->n;i++){
        Component *c=j->comp+i;c->bw=j->mx*c->h;c->bh=j->my*c->v;
        c->coeff=calloc((size_t)c->bw*c->bh*64,sizeof(*c->coeff));
        if(!c->coeff)return 0;
    }
    return 1;
}
static int parse(JPEG *j,const Byte *s,size_t size,int tables){
    if(size<4||be16(s)!=0xffd8)return 0;
    const Byte *p=s+2,*end=s+size;
    while(p<end){
        if(*p!=255)return 0;
        while(p<end&&*p==255)p++;
        if(p==end)return 0;
        int tag=*p++;
        if(tag==217)return tables||j->scans;
        if(end-p<2)return 0;
        size_t len=be16(p);if(len<2||len>(size_t)(end-p))return 0;
        const Byte *v=p+2;p+=len;len-=2;
        if(tag==219){
            while(v<p){
                int id=*v++,q=id&15,b=1+(id>>4);
                if(q>3||b>2||p-v<64*b)return 0;
                for(int i=0;i<64;i++,v+=b)j->q[q][zig[i]]=b==1?*v:be16(v);
            }
        }else if(tag==196){
            while(v<p){
                int id=*v++,cls=id>>4,k=id&15;
                if(cls>1||k>3||p-v<16)return 0;
                JHuff *t=&j->ht[cls][k];t->len=0;int room=1;
                for(int a=1;a<=16;a++){
                    t->len+=(t->count[a]=*v++);room=room*2-t->count[a];if(room<0)return 0;
                }
                if(t->len>256||t->len>p-v)return 0;
                memcpy(t->val,v,t->len);v+=t->len;
            }
        }else if(tag==221){if(len!=2)return 0;j->restart=be16(v);}
        else if(tag==238&&len>=12&&!memcmp(v,"Adobe",5))j->adobe=v[11];
        else if(tag==192||tag==193||tag==194){
            if(tables||!frame(j,v,len,tag))return 0;
        }else if(tag==218){
            Input in={.cur=p,.end=end};
            if(tables||!scan(j,v,len,&in))return 0;
            p=in.cur;
        }else if(tag<224&&tag!=254)return 0;
    }
    return 0;
}
static int reconstruct(JPEG *j,Image *im,int rgb){
    double basis[8][8];
    for(int x=0;x<8;x++)for(int k=0;k<8;k++)
        basis[x][k]=k?.5*cos((2*x+1)*k*3.141592653589793/16):.3535533905932738;
    for(int a=0;a<3;a++){
        Component *c=j->comp+a;
        if(!c->has_dc||!j->q[c->tq][0])return 0;
        c->samples=malloc((size_t)c->bw*c->bh*64);
        if(!c->samples)return 0;
        for(int by=0;by<c->bh;by++)for(int bx=0;bx<c->bw;bx++){
            int16_t *co=c->coeff+64*((size_t)by*c->bw+bx);
            double v[8][8];
            for(int u=0;u<8;u++)for(int x=0;x<8;x++){
                double t=0;
                for(int k=0;k<8;k++)t+=basis[x][k]*co[u*8+k]*j->q[c->tq][u*8+k];
                v[u][x]=t;
            }
            for(int y=0;y<8;y++)for(int x=0;x<8;x++){
                double t=128;
                for(int k=0;k<8;k++)t+=basis[y][k]*v[k][x];
                c->samples[(size_t)(by*8+y)*c->bw*8+bx*8+x]=clip(t);
            }
        }
    }
    im->rgb=malloc((size_t)j->w*j->h*3);if(!im->rgb)return 0;
    for(int y=0;y<j->h;++y)for(int x=0;x<j->w;++x){
        Byte *dst=im->rgb+3*((size_t)y*j->w+x);
        for(int k=0;k<3;k++){
            Component *c=j->comp+k;
            dst[k]=c->samples[(size_t)(y*c->v/j->vmax)*c->bw*8+x*c->h/j->hmax];
        }
        if(!(rgb||j->adobe==0||j->comp[0].id==82)){
            double l=dst[0],u=dst[1]-128,v=dst[2]-128;
            dst[0]=clip(l+1.402*v);dst[1]=clip(l-.344136*u-.714136*v);dst[2]=clip(l+1.772*u);
        }
    }
    im->w=j->w;im->h=j->h;im->format="JPEG";return 1;
}
int sc_jpeg(const Byte *s,size_t n,Image *im,const Byte *tables,size_t tn,int rgb){
    JPEG j={.adobe=-1};
    int ok=(!tn||parse(&j,tables,tn,1))&&parse(&j,s,n,0)&&reconstruct(&j,im,rgb);
    for(int i=0;i<3;i++){free(j.comp[i].coeff);free(j.comp[i].samples);}
    return ok;
}
