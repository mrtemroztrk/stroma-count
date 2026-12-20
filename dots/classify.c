#include "classify.h"
// A colored H&E pixel. Same convention as the earlier two scorecards.
static int tissue(const Byte *p){
    return p[1]<235&&(p[0]-p[1]>=10||p[2]-p[1]>=10);
}
static double unit(double a){return fmin(1.,fmax(0.,a));}
static int cmp(const void *a,const void *b){
    double x=*(const double *)a,y=*(const double *)b;
    return (x>y)-(x<y);
}
static double median(double *a,int n){
    if(!n)return 0;
    qsort(a,n,sizeof(*a),cmp);
    return (a[(n-1)/2]+a[n/2])*.5;
}

// A bright center surrounded by darker pixels. Compare eight directions
// at three radii. Skip alternate pixels to keep the work bounded.
static void cavities(const Byte *im,int w,int h,double x,double y,double d,double *out){
    double count[2]={0},total[2]={0};
    int x0=(int)fmax(0,ceil(x-d)),x1=(int)fmin(w-1,floor(x+d));
    int y0=(int)fmax(0,ceil(y-d)),y1=(int)fmin(h-1,floor(y+d));
    int step[3];ptrdiff_t dir[3][4];
    for(int l=0;l<3;l++){
        int u=step[l]=(int)fmax(1,round(d*(.24+.29*l))),v=(int)round(.7071*u);
        ptrdiff_t a=3*(ptrdiff_t)w;
        dir[l][0]=a*u;dir[l][1]=3*u;dir[l][2]=a*v+3*v;dir[l][3]=a*v-3*v;
    }
    for(int j=y0;j<=y1;++j)for(int i=x0;i<=x1;++i){
        double rr=(j-y)*(j-y)+(i-x)*(i-x);if(rr>d*d)continue;
        int core=rr<=d*d*.25;
        count[1]++;count[0]+=core;
        const Byte *p=im+3*((size_t)j*w+i)+1;
        if(*p<160||((i+j)&1))continue;
        double peak=0;
        for(int l=0;l<3;l++){
            int u=step[l];if(i<u||j<u||i>=w-u||j>=h-u)continue;
            int sum=0;
            for(int k=0;k<4;k++){ptrdiff_t a=dir[l][k];sum+=p[a]+p[-a];}
            peak=fmax(peak,*p-.125*sum-35.);
        }
        total[1]+=peak;if(core)total[0]+=peak;
    }
    for(int i=0;i<2;i++)out[i]=total[i]/fmax(1.,count[i]);
}

// A fixed tissue grid makes slide normalization independent of the requested spots.
static int reference_grid(const Byte *im,int w,int h,double d,double *center,double *near){
    int nx=(int)ceil(w/(2*d)),ny=(int)ceil(h/(2*d));
    if((size_t)nx*ny>4000000)return 0;
    double *a=malloc((size_t)nx*ny*2*sizeof(double));if(!a)return 0;
    double *b=a+(size_t)nx*ny;
    int n=0;
    for(int j=0;j<ny;j++)for(int i=0;i<nx;i++){
        double x=(2*i+1)*d,y=(2*j+1)*d;
        if(x>=w-d||y>=h-d||!tissue(im+3*((size_t)(int)y*w+(int)x)))continue;
        double pair[2];cavities(im,w,h,x,y,d,pair);
        a[n]=pair[0];b[n]=pair[1];n++;
    }
    *center=median(a,n);*near=median(b,n);
    free(a);return n+1;
}

int sc_measure_dots(const Byte *im,int w,int h,const double *q,int n,double *out,double *coverage){
    if(!im||!q||!out||!coverage||n<1||n>300000||!dimensions(w,h))return 0;
    double d=q[2];
    if(!(d>=1&&d<=256))return 0;
    for(int k=0;k<n;k++)if(q[3*k+2]!=d)return 0;
    double *m=malloc((size_t)n*16*sizeof(double));if(!m)return 0;
    if(sc_morph(im,w,h,q,n,m,16,coverage)){free(m);return 0;}
    double c0=0,c1=0;
    int ref=reference_grid(im,w,h,d,&c0,&c1);
    if(!ref){free(m);return 0;}
    size_t rh[256]={0},bh[511]={0},nt=0;
    for(size_t i=0;i<(size_t)w*h;i++){
        const Byte *p=im+3*i;
        if(tissue(p)){rh[p[0]]++;bh[255+p[2]-p[0]]++;nt++;}
    }
    double red[256],blue[511],r=0,b=0;
    for(int i=0;i<511;i++){
        if(i<256){red[i]=(r+.5*rh[i])/(nt?nt:1);r+=rh[i];}
        blue[i]=(b+.5*bh[i])/(nt?nt:1);b+=bh[i];
    }
    int light=0,hue=0;
    while(light<255&&red[light]<.9)light++;
    while(hue<510&&blue[hue]<.5)hue++;
    for(int k=0;k<n;k++,out+=MEASURES,q+=3){
        memcpy(out,m+16*k,16*sizeof(double));
        double x=q[0],y=q[1],ng=0,sg=0,purple=0,vivid=0,rough=0,rough3=0,n0=0,n1=0,n3=0;
        int left=(int)fmax(1,ceil(x-3*d)),right=(int)fmin(w-2,floor(x+3*d));
        int top=(int)fmax(1,ceil(y-3*d)),bot=(int)fmin(h-2,floor(y+3*d));
        for(int j=top;j<=bot;j++)for(int i=left;i<=right;i++){
            double rr=(i-x)*(i-x)+(j-y)*(j-y);if(rr>9*d*d)continue;
            const Byte *p=im+3*((size_t)j*w+i);
            if(rr<=4*d*d){ng++;sg+=p[1];}
            if(!tissue(p))continue;
            int col=255+p[2]-p[0];n3++;
            vivid+=col>hue+5&&p[0]<light-30;
            purple+=red[p[0]]<.35&&blue[col]>.65;
            if(rr<=2.25*d*d){
                double delta=fabs((p[-3]+p[3]+p[-3*w]+p[3*w])*.25-p[0]);
                rough3+=delta;++n1;
                if(rr<=.25*d*d){rough+=delta;++n0;}
            }
        }
        out[16]=vivid/fmax(1,n3);out[17]=rough/fmax(1,n0);out[18]=rough3/fmax(1,n1);
        out[19]=purple/fmax(1,n3);cavities(im,w,h,x,y,d,out+20);out[22]=sg/fmax(1,ng);
        // Lower the stroma score only where cavities stand out on compact,
        // weakly aligned tissue. Suppress the correction on sparse crops.
        double contrast=log((out[21]+.01)/(c1+.01))+.5*log((out[20]+.01)/(c0+.01));
        out[23]=ref<17?0.:2.*unit((.5-c1)*2.5)*unit((out[5]-.60)/.25)*
                    unit((.56-out[9])/.05)*fmin(2.,fmax(-.6,contrast));
    }
    free(m);return 1;
}
