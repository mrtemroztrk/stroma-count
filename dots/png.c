#include "image.h"
// PNG rows, including Adam7 passes. Only color images are meaningful for H&E.
static unsigned crc(const Byte *p,size_t n){
    unsigned r=~0u;
    while(n--){r^=*p++;for(int i=0;i<8;i++)r=(r>>1)^((r&1)?0xedb88320u:0);}
    return ~r;
}
static int paeth(int a,int b,int c){
    int x=abs(b-c),y=abs(a-c),z=abs(a+b-c-c);
    return x<=y&&x<=z?a:y<=z?b:c;
}
int sc_png(const Byte *s,size_t n,Image *im){
    if(n<33||be32(s+8)!=13||memcmp(s+12,"IHDR",4))return 0;
    unsigned w=be32(s+16),h=be32(s+20),dep=s[24],kind=s[25],interlace=s[28];
    if(!dimensions(w,h)||s[26]||s[27]||interlace>1)return 0;
    unsigned ch=kind==2?3:kind==6?4:kind==3?1:0;
    if(!ch||(kind==3?(dep!=1&&dep!=2&&dep!=4&&dep!=8):(dep!=8&&dep!=16)))return 0;
    Byte *data=NULL,*raw=NULL,*rgb=NULL,alpha[256];const Byte *pal=NULL,*key=NULL;
    memset(alpha,255,sizeof(alpha));
    size_t dn=0,at=8,total=0,pals=0;int end=0,ok=0;
    if(n>600000000)return 0;
    data=malloc(n);if(!data)return 0;
    while(fits(n,at,12)){
        size_t len=be32(s+at);const Byte *k=s+at+4,*p=k+4;
        if(!fits(n,at+12,len)||be32(p+len)!=crc(k,4+len))goto done;
        if(!memcmp(k,"IDAT",4)){memcpy(data+dn,p,len);dn+=len;}
        else if(!memcmp(k,"PLTE",4)){if(len>768||len%3)goto done;pal=p;pals=len/3;}
        else if(!memcmp(k,"tRNS",4)){
            if(kind==3&&len<=256)memcpy(alpha,p,len);
            else if(kind==2&&len==6)key=p;
            else goto done;
        }else if(!memcmp(k,"IEND",4)){end=1;break;}
        else if(!memcmp(k,"pHYs",4)&&len==9&&p[8]==1&&be32(p)>50000)
            im->mpp=1000000./be32(p);
        else if(at!=8&&!(k[0]&32))goto done;
        at+=len+12;
    }
    if(!end||!dn||(kind==3&&!pal))goto done;
    static const unsigned passes[8][4]={{0,0,1,1},{0,0,8,8},{4,0,8,8},{0,4,4,8},
        {2,0,4,4},{0,2,2,4},{1,0,2,2},{0,1,1,2}};
    unsigned bpp=(ch*dep+7)/8;
    for(int step=0;step<2;++step){
        size_t pos=0;
        for(unsigned pass=interlace;pass<=(interlace?7:0);pass++){
            const unsigned *a=passes[pass]; if(w<=a[0]||h<=a[1])continue;
            unsigned pw=(w-a[0]+a[2]-1)/a[2],ph=(h-a[1]+a[3]-1)/a[3];
            size_t stride=(pw*ch*dep+7)/8;
            if(!step){total+=ph*(stride+1);continue;}
            Byte *prev=NULL;
            for(unsigned j=0;j<ph;j++){
                unsigned f=raw[pos++];Byte *row=raw+pos;pos+=stride;
                if(f>4)goto done;
                for(size_t i=0;i<stride;i++){
                    int l=i<bpp?0:row[i-bpp],u=prev?prev[i]:0,ul=i>=bpp&&prev?prev[i-bpp]:0;
                    row[i]+=(Byte)(f==0?0:f==1?l:f==2?u:f==3?(l+u)/2:paeth(l,u,ul));
                }
                for(unsigned i=0;i<pw;i++){
                    Byte *dst=rgb+3*((j*a[3]+a[1])*w+i*a[2]+a[0]);
                    if(kind==3){
                        unsigned v=(row[i*dep/8]>>(8-dep-i*dep%8))&((1u<<dep)-1);
                        if(v>=pals)goto done;
                        for(int c=0;c<3;c++)dst[c]=255-(255-pal[3*v+c])*alpha[v]/255;
                    }else{
                        const Byte *v=row+i*bpp;
                        int opacity=kind==6?v[3*(dep/8)]:255,match=key!=NULL;
                        for(int c=0;c<3;c++){
                            const Byte *u=v+c*(dep/8);
                            if(key && (dep==16?be16(u):*u)!=be16(key+2*c))match=0;
                            dst[c]=255-(255-*u)*opacity/255;
                        }
                        if(match)memset(dst,255,3);
                    }
                }
                prev=row;
            }
        }
        if(!step){
            raw=malloc(total);rgb=malloc(3*(size_t)w*h);
            if(!raw||!rgb||!sc_inflate(data,dn,raw,total,1))goto done;
        }
    }
    im->rgb=rgb;im->w=w;im->h=h;im->format="PNG";ok=1;
done:
    free(data);free(raw);if(!ok)free(rgb);return ok;
}
