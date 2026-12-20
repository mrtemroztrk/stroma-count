#ifndef SC_CONTEXT_H
#define SC_CONTEXT_H
#include "classify.h"

/* Only image measurements enter this pass. Ranks are fractions in [0,1]. */
typedef struct {
    double rg, br, spread_rg, spread_br, edge, dim;
    int tiles;
} Context;
int sc_context(const Byte *rgb,int w,int h,const double *q,int n,Context *out);
#endif
