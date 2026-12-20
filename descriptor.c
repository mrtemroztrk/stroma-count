// Measure concentric disks independently of other dots.

#include <math.h>
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdlib.h>

enum { NF=16 };
typedef unsigned char Pixel;
typedef struct {
    double card_light,light[2], span[2], red_rank[256], hue_rank[511];
} Reference;

static int tissue(const Pixel *p) {
    return p[1]<235 && (p[0]-p[1]>=10 || p[2]-p[1]>=10);
}

// Use a histogram for the intensity quantiles.
static double quantile(const size_t *hist,size_t count,double fraction) {
    if (!count) return 0;
    double z=fraction*(count-1);
    size_t i=(size_t)z, n=0;
    int a=0;
    while (a<255 && n+hist[a]<=i) n+=hist[a++];
    if (z==i || n+hist[a]>i+1) return a;
    int b=a+1;
    while (b<255 && !hist[b]) ++b;
    return a+(b-a)*(z-i);
}

static void reference(const Pixel *rgb,size_t size,Reference *ref) {
    size_t hist[2][256]={{0}},hue[511]={0},n=0;
    for (size_t i=0;i<size;++i) {
        const Pixel *p=rgb+i*3;
        if (!tissue(p)) continue;
        ++hist[0][p[0]]; ++hist[1][p[1]]; ++hue[255+p[2]-p[0]]; ++n;
    }
    for (int c=0;c<2;++c) {
        ref->light[c]=quantile(hist[c],n,.90);
        ref->span[c]=fmax(1.,quantile(hist[c],n,.95)-quantile(hist[c],n,.01));
    }
    double red=0,blue=0;
    for (int i=0;i<511;++i) {
        if (i<256) {
            ref->red_rank[i]=(red+.5*hist[0][i])/(n?n:1);
            red+=hist[0][i];
        }
        ref->hue_rank[i]=(blue+.5*hue[i])/(n?n:1);
        blue+=hue[i];
    }
    int k=0;
    while (k<255 && ref->red_rank[k]<.90) ++k;
    ref->card_light=k;
}

typedef struct {
    size_t red[256], green[256], area, count;
    double g,gg,b,bb,gb,gap;
} Disk;

static double spread(double s,double ss,double n) {
    return sqrt(fmax(0,ss/n-(s/n)*(s/n)));
}

// Weight local edge alignment by center darkness.

static void alignment(const Pixel *p,ptrdiff_t row,int u,double span,double *num,double *den) {
    ptrdiff_t a=3*(ptrdiff_t)u,b=row*u,delta[]={a,b,b-a,b+a};
    double xx=0,yy=0,xy=0,ring=0;
    for (int j=0;j<4;++j) for (int k=-1;k<=1;k+=2) {
        const Pixel *v=p+k*delta[j];
        double x=v[3]-v[-3],y=v[row]-v[-row];
        xx+=x*x; yy+=y*y; xy+=x*y; ring+=v[0];
    }
    double depth=fmax(0,(ring*.125-p[0])/span);
    *num+=depth*(hypot(xx-yy,2*xy)/(xx+yy+1.));
    *den+=depth;
}

static void measure(const Pixel *rgb,int w,int h,const double *q,const Reference *ref,
                    double *out,double *coverage) {
    double cx=q[0],cy=q[1],d=q[2],d2=d*d;
    ptrdiff_t row=3*(ptrdiff_t)w;
    int x0=(int)fmax(1,ceil(cx-3*d)),x1=(int)fmin(w-2,floor(cx+3*d));
    int y0=(int)fmax(1,ceil(cy-3*d)),y1=(int)fmin(h-2,floor(cy+3*d));
    int u=(int)fmax(1,round(d/9.)),a=(int)fmax(1,round(.11*d)),v=(int)round(.7071*a);
    ptrdiff_t offsets[]={3*(ptrdiff_t)a,row*a,v*row+3*v,v*row-3*v};
    double dark=0,purple=0,area=0,filled=0,aligned=0,weight=0;
    double r=0,rr=0,pink=0,pink2=0,cluster=0,near=0,near2=0,near_n=0;
    Disk disk[2]={0};
    for (int y=y0;y<=y1;++y) for (int x=x0;x<=x1;++x) {
        double dist=(x-cx)*(x-cx)+(y-cy)*(y-cy);
        if (dist>9*d2) continue;
        const Pixel *p=rgb+y*row+3*(ptrdiff_t)x;
        int ok=tissue(p);
        ++area; filled+=ok;
        if (dist>4*d2) continue;
        if (ok && x>=4*u && x<w-4*u && y>=4*u && y<h-4*u)
            alignment(p,row,u,ref->span[0],&aligned,&weight);
        if (ok && dist<=2.25*d2) {
            ++near_n; near+=p[0]; near2+=p[0]*p[0];
        }
        if (dist>d2) continue;
        int center=dist<=.25*d2;
        // Include blank pixels when measuring the brightness distribution.
        // Use stained pixels only for gradients and the dark fraction.
        double gap=0;
        if (center && ok && x>a && x<w-a-1 && y>a && y<h-a-1) {
            const Pixel *z=p+1;
            double mid=.5*z[0]+.125*(z[-3]+z[3]+z[-row]+z[row]);
            int high=0;
            for (int j=0;j<4;++j) {
                ptrdiff_t k=offsets[j];
                if (z[k]>high) high=z[k];
                if (z[-k]>high) high=z[-k];
            }
            gap=fmax(0,high-mid);
        }
        for (int i=!center;i<2;++i) {
            Disk *t=disk+i;
            ++t->area; ++t->red[p[0]]; ++t->green[p[1]];
            if (!ok) continue;
            ++t->count;
            t->g+=p[1]; t->gg+=p[1]*p[1]; t->b+=p[2]; t->bb+=p[2]*p[2];
            t->gb+=p[1]*p[2]; t->gap+=gap;
        }
        if (center && ok) {
            int hue=p[0]-p[1], around=p[-3]+p[3]+p[-row]+p[row];
            r+=p[0]; rr+=p[0]*p[0]; pink+=hue; pink2+=hue*hue;
            cluster+=p[0]<ref->card_light-45 && around<4*(ref->card_light-35);
            double rank=ref->red_rank[p[0]];
            dark+=rank<.20;
            purple+=rank<.35 && ref->hue_rank[255+p[2]-p[0]]>.65;
        }
    }
    *coverage=disk[0].area ? (double)disk[0].count/disk[0].area : 0;
    memset(out,0,NF*sizeof(double));
    if (!disk[0].count) return;
    out[0]=(ref->light[0]-quantile(disk[0].red,disk[0].area,.15))/ref->span[0];
    for (int i=0;i<2;++i) {
        Disk *t=disk+i;
        double n=(double)t->count;
        out[1+i]=(ref->light[1]-quantile(t->green,t->area,.15))/ref->span[1];
        out[6+i]=spread(t->g,t->gg,n);
        if (i==0) out[10]=t->gap/n;
    }
    out[3]=purple/disk[0].count; out[4]=dark/disk[0].count; out[5]=filled/area;
    Disk *t=disk+1;
    double n=(double)t->count;
    out[8]=(t->gb/n-t->g/n*t->b/n)/(out[7]*spread(t->b,t->bb,n)+1.);
    out[9]=aligned/(weight+.01);
    n=(double)disk[0].count;
    out[11]=spread(pink,pink2,n);
    out[12]=(r/n+210.-(ref->card_light-r/n))/2.;
    out[13]=spread(r,rr,n);
    out[14]=cluster/n;
    out[15]=spread(near,near2,near_n);
}

int sc_morph(const Pixel *rgb,int w,int h,const double *q,int count,
             double *out,int f,double *coverage) {
    if (!rgb || !q || !out || !coverage || w<3 || h<3 || count<1 || f!=NF ||
        (size_t)w>PTRDIFF_MAX/(size_t)h/3 || (size_t)count>SIZE_MAX/sizeof(double)/NF) return -1;
    Reference ref;
    reference(rgb,(size_t)w*h,&ref);
    for (int i=0;i<count;++i,q+=3,out+=NF) {
        if (!(q[0]>=0 && q[0]<w && q[1]>=0 && q[1]<h && q[2]>=1 && q[2]<=w && q[2]<=h)) return -2;
        measure(rgb,w,h,q,&ref,out,coverage+i);
    }
    return 0;
}
