#include "context.h"

/* Compare like-sized tissue tiles within the same section. Neither the
   sampling pitch nor the ordering of the requested points affects the map. */
enum { RG, BR, SPREAD_RG, SPREAD_BR, FEATURES, MIN_TILES=32 };
typedef struct { double color[FEATURES],green,spread; int tissue; } Tile;

static double sd(double sum,double squares,double n){
    return sqrt(fmax(0.,squares/n-(sum/n)*(sum/n)));
}
static double clamp01(double x){return fmin(1.,fmax(0.,x));}
static int compare(const void *a,const void *b){
    double x=*(const double *)a,y=*(const double *)b;
    return (x>y)-(x<y);
}
static double rank_of(const double *sorted,int n,double x){
    int lo=0,hi=n;
    while(lo<hi){
        int i=lo+(hi-lo)/2;
        if(sorted[i]<x)lo=i+1;else hi=i;
    }
    int first=lo;hi=n;
    while(lo<hi){
        int i=lo+(hi-lo)/2;
        if(sorted[i]<=x)lo=i+1;else hi=i;
    }
    return (first+lo)*.5/n;
}
static int bright(const int *hist,int pixels){
    int total=0;
    for(int i=0;i<256;i++){
        total+=hist[i];
        if(total>=.92*pixels)return i;
    }
    return 255;
}

static Tile tile_at(const Byte *im,int w,int h,int x0,int y0,int size,int red,int green){
    double r=0,g=0,gg=0,a=0,aa=0,b=0,bb=0,texture=0,n=0;
    for(int y=y0;y<y0+size;y++)for(int x=x0;x<x0+size;x++){
        if(x<1||x>=w-1||y<1||y>=h-1)continue;
        const Byte *p=im+3*((size_t)y*w+x);
        double rg=p[0]-p[1],br=p[2]-p[0];
        r+=p[0];g+=p[1];gg+=p[1]*p[1];
        a+=rg;aa+=rg*rg;b+=br;bb+=br*br;
        texture+=fabs(p[0]-.25*(p[-3]+p[3]+p[-3*w]+p[3*w]));
        n++;
    }
    Tile t={{a/n,b/n,sd(a,aa,n),sd(b,bb,n)},g/n,sd(g,gg,n),0};
    t.tissue=r/n<red-15 && t.green<green-15 && texture/n>2;
    return t;
}

int sc_context(const Byte *im,int w,int h,const double *q,int n,Context *out){
    if(!im||!dimensions(w,h)||!q||!out||n<=0||n>300000||!(q[2]>=6&&q[2]<=64))return 0;
    for(int i=0;i<n;i++){
        const double *p=q+3*i;
        if(!(p[0]>=0&&p[0]<w&&p[1]>=0&&p[1]<h&&p[2]==q[2]))return 0;
    }
    memset(out,0,(size_t)n*sizeof(*out));
    int size=(int)round(q[2]),nx=w/size,ny=h/size,N=nx*ny;
    if(N<MIN_TILES*4)return 1;
    int rh[256]={0},gh[256]={0};
    for(int i=0;i<w*h;i++){rh[im[3*i]]++;gh[im[3*i+1]]++;}
    int red=bright(rh,w*h),green=bright(gh,w*h);
    Tile *tiles=malloc((size_t)N*sizeof(*tiles));
    if(!tiles)return 0;
    int used=0,background=0;
    for(int y=0;y<ny;y++)for(int x=0;x<nx;x++){
        Tile *t=tiles+y*nx+x;
        *t=tile_at(im,w,h,x*size,y*size,size,red,green);
        used+=t->tissue;
        /* Avoid treating a tissue-only crop as a dimly scanned slide. */
        background+=t->green>=green-5 && t->spread<6;
    }
    if(used<MIN_TILES*4){free(tiles);return 1;}
    double *values=malloc((size_t)used*sizeof(*values));
    if(!values){free(tiles);return 0;}
    for(int j=0;j<FEATURES;j++){
        int k=0;
        for(int i=0;i<N;i++)if(tiles[i].tissue)values[k++]=tiles[i].color[j];
        qsort(values,used,sizeof(*values),compare);
        for(int i=0;i<N;i++)if(tiles[i].tissue)
            tiles[i].color[j]=rank_of(values,used,tiles[i].color[j]);
    }
    free(values);
    /* G=235 is the existing glass threshold. Downweight absolute color
       continuously over a 20-level loss of brightness, only with flat glass. */
    double dim=clamp01((235.-green)/20.)*clamp01(50.*background/N);
    for(int i=0;i<n;i++,q+=3){
        double cx=q[0]/size,cy=q[1]/size;
        double g=0,gg=0,within=0,sum[FEATURES]={0};
        int count=0;
        for(int y=(int)cy-9;y<=(int)cy+9;y++)for(int x=(int)cx-9;x<=(int)cx+9;x++){
            double dx=x+.5-cx,dy=y+.5-cy;
            if(x<0||x>=nx||y<0||y>=ny||dx*dx+dy*dy>8.5*8.5)continue;
            const Tile *t=tiles+y*nx+x;
            if(!t->tissue)continue;
            g+=t->green;gg+=t->green*t->green;within+=t->spread;count++;
            for(int j=0;j<FEATURES;j++)sum[j]+=t->color[j];
        }
        if(count<MIN_TILES)continue;
        /* Broad brightness transitions versus fine within-tile texture. */
        double edge=sd(g,gg,count)/fmax(1.,within/count);
        out[i]=(Context){sum[RG]/count,sum[BR]/count,sum[SPREAD_RG]/count,sum[SPREAD_BR]/count,edge,dim,count};
    }
    free(tiles);return 1;
}
