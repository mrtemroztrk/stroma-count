#include "model.h"

static double clamp(double v,double lo,double hi){return fmin(hi,fmax(lo,v));}
static double limit(double v){return clamp(v,-1.,1.);}
static int compare(const void *a,const void *b){
    double x=*(const double*)a,y=*(const double*)b;
    return (x>y)-(x<y);
}

enum { DEPTH=0, SPREAD, CONTRAST, STAIN, LUMEN, REFS };
/* A separate, fixed lattice prevents the requested dot spacing or annotation
   coordinates from affecting the reference tissue. No labels enter this step. */
static int reference(const Byte *rgb,int w,int h,double d,double *ref){
    const int cols[]={2,7,10,11,21};
    double pitch=2*d;
    while((w/pitch+1)*(h/pitch+1)>8192)pitch*=1.25;
    int n=0,cap=(int)(w/pitch+1)*(int)(h/pitch+1);
    double *q=malloc((size_t)cap*3*sizeof(double));
    double *x=malloc((size_t)cap*MEASURES*sizeof(double)),*cov=malloc((size_t)cap*sizeof(double));
    int status=-1;
    if(!x||!q||!cov)goto done;
    for(double y=d;y<h-d;y+=pitch)for(double a=d;a<w-d;a+=pitch){
        q[3*n]=a;q[3*n+1]=y;q[3*n+2]=d;n++;
    }
    if(!n){status=0;goto done;}
    if(!sc_measure_dots(rgb,w,h,q,n,x,cov))goto done;
    for(int j=0;j<REFS;j++){
        int m=0;
        for(int i=0;i<n;i++)if(cov[i]>0 && x[i*MEASURES+5]>.5)
            q[m++]=x[i*MEASURES+cols[j]];
        if(m<32){status=0;goto done;}
        qsort(q,m,sizeof(double),compare);
        ref[j]=(q[(m-1)/2]+q[m/2])*.5;
    }
    status=ref[SPREAD]>1 && ref[CONTRAST]>1;
done:
    free(q);free(x);free(cov);return status;
}

static double vote(const Card *card,const double *x,double *terms){
    double score=card->offset;
    for(int i=0;i<STEPS;i++){
        const double *r=card->rule[i];
        int j=(int)r[0];
        double delta=x[j]<=r[1]?r[2]:r[3];
        if(terms)terms[j]+=delta;
        score+=delta;
    }
    return score;
}

/* A positive margin favors tumor. Keep additive contributions so the viewer
   can name the largest term. A review flag never changes the predicted side. */
static Mark decide(const Model *model,const double *x,const Context *c,
                   const double *ref,int valid,double px,double py){
    double term[18]={0};
    vote(&model->tissue,x,term);
    term[12]=model->tissue.offset;
    term[13]=x[23];
    double relative=0;
    if(valid){
        double spread=limit((x[7]/ref[SPREAD]-1.18)/.25);
        double depth=limit((x[2]-ref[DEPTH]-.10)/.20);
        double contrast=limit((x[10]/ref[CONTRAST]-1.14)/.35);
        double lumen=limit(log((.07+x[21])/(.07+ref[LUMEN]))-.50);
        /* Strong stain variation makes absolute color less portable. */
        double w=.5*clamp((ref[STAIN]-5.)/8.,0.,1.);
        relative=2.*w;
        /* Bright spaces are weak evidence when common across the section. */
        double rare=clamp((.55-ref[LUMEN])*3.,0.,1.);
        for(int i=0;i<=13;i++)term[i]*=1.-.8*w;
        term[13]+=(1.-w)*rare*(.75*limit(x[23])+.5*lumen)+w*.8*lumen;
        term[14]=((1.-w)*rare*.7+w*.6)*contrast;
        term[15]=1.8*w*spread;
        term[16]=1.5*w*depth;
    }
    if(c->tiles>=32 && c->dim>0){
        relative+=(1.-relative)*c->dim;
        double support=(c->rg+c->spread_rg+c->spread_br)/3.;
        for(int i=0;i<=16;i++)term[i]*=1.-c->dim;
        term[17]=c->dim*(15.*(support-.55-.16*clamp(c->edge-.4,0,1))+.2);
    }
    double score=0;int why=0;
    for(int j=0;j<18;j++){
        score+=term[j];
        if(fabs(term[j])>fabs(term[why]))why=j;
    }
    int tumor=score>0;
    /* The review card uses absolute colors. Where we rely on relative stain,
       require its objection to be stronger before flagging a tumor candidate. */
    int review=fabs(score)<1.5 || (tumor && vote(&model->review,x,NULL)>relative*score);
    return (Mark){px,py,-score,0,tumor?ADENO:STROMA,-1,why,-1,review};
}
int sc_focus(const Byte *rgb,int w,int h,const double *q,int n,const Model *model,
             Mark *marks,double *coverage){
    if(!rgb||!q||!model||!marks||!coverage||!dimensions(w,h)||n<1||n>300000||
       !(q[2]>=6&&q[2]<=64))return 0;
    double ref[REFS]={0};
    int valid=reference(rgb,w,h,q[2],ref);
    if(valid<0)return 0;
    double *x=malloc((size_t)n*MEASURES*sizeof(double));
    Context *c=malloc((size_t)n*sizeof(*c));
    int ok=x&&c&&sc_context(rgb,w,h,q,n,c)&&sc_measure_dots(rgb,w,h,q,n,x,coverage);
    if(ok)for(int i=0;i<n;i++)
        marks[i]=decide(model,x+MEASURES*i,c+i,ref,valid,q[i*3],q[i*3+1]);
    free(x);free(c);return ok;
}
