#ifndef SC_IMAGE_H
#define SC_IMAGE_H
#include <stdint.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
typedef unsigned char Byte;
typedef struct {
    int w,h,level;
    double mpp;
    const char *format;
    Byte *rgb;
} Image;
static inline int dimensions(uint64_t w,uint64_t h) {
    return w && h && w<=100000 && h<=100000 && w*h<=64000000;
}
static inline unsigned be16(const Byte *p){return 256u*p[0]+p[1];}
static inline unsigned be32(const Byte *p){return 65536u*be16(p)+be16(p+2);}
static inline unsigned le16(const Byte *p){return p[0]+256u*p[1];}
static inline unsigned le32(const Byte *p){return le16(p)+65536u*le16(p+2);}
static inline int fits(size_t n,uint64_t offset,uint64_t len){return offset<=n && len<=n-offset;}
static inline Byte clip(double x){return x<=0?0:x>=255?255:(Byte)(x+.5);}
int sc_inflate(const Byte *,size_t,Byte *,size_t,int);
int sc_png(const Byte *,size_t,Image *);
int sc_jpeg(const Byte *,size_t,Image *,const Byte *,size_t,int);
int sc_tiff(const Byte *,size_t,Image *,int);
int sc_read(const Byte *,size_t,Image *,int);
#endif
