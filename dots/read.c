#include "image.h"
#include <ctype.h>

static int bmp(const Byte *p,size_t n,Image *im){
    if(n<54||le32(p+14)<40||le16(p+26)!=1||le32(p+30))return 0;
    int w=(int)le32(p+18),height=(int)le32(p+22),b=le16(p+28);
    if(height==INT32_MIN||!dimensions(w,abs(height))||(b!=24&&b!=32))return 0;
    int h=abs(height);size_t stride=((w*b+31)/32)*4u,start=le32(p+10);
    if(start<54||!fits(n,start,stride*h))return 0;
    Byte *rgb=malloc(3*(size_t)w*h);if(!rgb)return 0;
    for(int j=0;j<h;j++){
        const Byte *r=p+start+stride*(height<0?j:h-1-j);
        for(int i=0;i<w;++i,r+=b/8)for(int k=0;k<3;k++)rgb[3*(j*w+i)+k]=r[2-k];
    }
    im->w=w;im->h=h;im->rgb=rgb;im->format="BMP";return 1;
}
static int ppm(const Byte *p,size_t n,Image *im){
    size_t j=2;unsigned v[3]={0};
    for(int k=0;k<3;k++){
        while(j<n&&(isspace(p[j])||p[j]=='#')){
            if(p[j]=='#')while(j<n&&p[j]!='\n')j++;
            else j++;
        }
        while(j<n&&isdigit(p[j])){if(v[k]>100000)return 0;v[k]=v[k]*10+p[j++]-'0';}
        if(j>=n||!isspace(p[j]))return 0;
    }
    if(!dimensions(v[0],v[1])||v[2]!=255)return 0;
    size_t bytes=3*(size_t)v[0]*v[1];
    if(p[j]=='\r'&&j+1<n&&p[j+1]=='\n')++j;
    if(!fits(n,j+1,bytes))return 0;
    im->rgb=malloc(bytes);if(!im->rgb)return 0;
    memcpy(im->rgb,p+j+1,bytes);im->w=v[0];im->h=v[1];im->format="PPM";return 1;
}
static int decode(const Byte *p,size_t n,Image *im,int level){
    if(n<8)return 0;
    if(!memcmp(p,"II",2)||!memcmp(p,"MM",2))return sc_tiff(p,n,im,level);
    if(level>0)return 0;
    if(!memcmp(p,"\211PNG\r\n\032\n",8))return sc_png(p,n,im);
    if(p[0]==255&&p[1]==216)return sc_jpeg(p,n,im,NULL,0,0);
    if(!memcmp(p,"BM",2))return bmp(p,n,im);
    if(!memcmp(p,"P6",2))return ppm(p,n,im);
    return 0;
}
int sc_read(const Byte *p,size_t n,Image *im,int level){
    if(n<18||memcmp(p,"\037\213\010",3))return decode(p,n,im,level);
    unsigned f=p[3],size=le32(p+n-4);size_t at=10;
    if((f&224)||!size||size>400000000)return 0;
    if(f&4)at+=2+le16(p+10);
    for(int bit=8;bit<=16;bit*=2)if(f&bit){while(at<n&&p[at])++at;++at;}
    if(f&2)at+=2;
    if(at>=n-8)return 0;
    Byte *raw=malloc(size);if(!raw)return 0;
    int ok=sc_inflate(p+at,n-at-8,raw,size,0)&&decode(raw,size,im,level);
    free(raw);return ok;
}
