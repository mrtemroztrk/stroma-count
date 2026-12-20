#ifndef SC_MEASURE_H
#define SC_MEASURE_H
#include "image.h"
enum { STROMA=1, ADENO=2, MEASURES=24 };
int sc_morph(const Byte *,int,int,const double *,int,double *,int,double *);
int sc_measure_dots(const Byte *,int,int,const double *,int,double *,double *);
#endif
