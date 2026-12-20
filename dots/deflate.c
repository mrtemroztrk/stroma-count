// RFC 1951. The destination size must be known before decoding.
#include "image.h"
typedef struct {const Byte *data;size_t n,pos;unsigned value,len;int bad;} Bits;
static unsigned take(Bits *b,unsigned k) {
    while(b->len<k){
        if(b->pos>=b->n){b->bad=1;return 0;}
        b->value|=(unsigned)b->data[b->pos++]<<b->len;b->len+=8;
    }
    unsigned x=b->value&((1u<<k)-1);
    b->value>>=k;b->len-=k;
    return x;
}
typedef struct {int count[16],symbol[288];} Tree;
static int tree(Tree *t,const Byte *lens,int n) {
    int at[16]={0},room=1;
    memset(t,0,sizeof(*t));
    for(int j=0;j<n;j++){if(lens[j]>15)return 0;if(lens[j])++t->count[lens[j]];}
    for(int j=1;j<=15;j++){
        room=2*room-t->count[j];if(room<0)return 0;
        at[j]=at[j-1]+t->count[j-1];
    }
    for(int j=0;j<n;j++)if(lens[j])t->symbol[at[lens[j]]++]=j;
    return 1;
}
static int symbol(Bits *b,const Tree *t) {
    int c=0,start=0;
    for(int k=1;k<=15;k++){
        c=2*c+(int)take(b,1);
        if(c<t->count[k])return t->symbol[start+c];
        c-=t->count[k];start+=t->count[k];
    }
    b->bad=1;return 0;
}
static int tables(Bits *b,Tree *lit,Tree *dist,int type) {
    Byte v[320]={0};
    if(type==1){
        for(int i=0;i<288;i++)v[i]=i<144?8:i<256?9:i<280?7:8;
        memset(v+288,5,32);
        return tree(lit,v,288)&&tree(dist,v+288,32);
    }
    static const int order[]={16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15};
    int nl=257+take(b,5),nd=1+take(b,5),nc=4+take(b,4);
    if(nl>286)return 0;
    Tree codes;
    Byte lens[19]={0};
    for(int j=0;j<nc;j++)lens[order[j]]=take(b,3);
    if(!tree(&codes,lens,19))return 0;
    for(int j=0;j<nl+nd;){
        int k=symbol(b,&codes);
        if(b->bad||(!j&&k==16))return 0;
        if(k<16){v[j++]=k;continue;}
        int repeat=k==16?3+take(b,2):k==17?3+take(b,3):11+take(b,7);
        if(repeat>nl+nd-j)return 0;
        memset(v+j,k==16?v[j-1]:0,repeat);j+=repeat;
    }
    return v[256]&&tree(lit,v,nl)&&tree(dist,v+nl,nd);
}
int sc_inflate(const Byte *src,size_t n,Byte *out,size_t size,int wrapped) {
    if(wrapped){
        if(n<6||(src[0]&15)!=8||src[0]>120||be16(src)%31||(src[1]&32))return 0;
        src+=2;n-=6;
    }
    Bits b={.data=src,.n=n};size_t pos=0;
    static const unsigned lengths[]={3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258};
    int last=0;
    while(!last){
        last=take(&b,1);int type=take(&b,2);
        if(b.bad||type==3)return 0;
        if(!type){
            b.value=b.len=0;
            unsigned k=take(&b,16),inv=take(&b,16);
            if(b.bad||k+inv!=65535||k>size-pos||k>n-b.pos)return 0;
            memcpy(out+pos,src+b.pos,k);pos+=k;b.pos+=k;
            continue;
        }
        Tree l,d;
        if(!tables(&b,&l,&d,type))return 0;
        for(;;){
            int v=symbol(&b,&l);
            if(b.bad||v>285)return 0;
            if(v==256)break;
            if(v<256){if(pos>=size)return 0;out[pos++]=v;continue;}
            int j=v-257;
            size_t len=lengths[j]+take(&b,j<8||j==28?0:j/4-1);
            int a=symbol(&b,&d);
            if(a>=30)return 0;
            int extra=a<4?0:a/2-1;
            size_t back=a<4?(unsigned)a+1:1+((2u+(a&1))<<extra)+take(&b,extra);
            if(b.bad||back>pos||len>size-pos)return 0;
            for(size_t i=0;i<len;++i,++pos)out[pos]=out[pos-back];
        }
    }
    if(pos!=size||b.bad)return 0;
    if(wrapped){
        uint32_t a=1,z=0;
        for(size_t i=0;i<size;++i){a=(a+out[i])%65521;z=(z+a)%65521;}
        if((z<<16|a)!=be32(src+n))return 0;
    }
    return 1;
}
