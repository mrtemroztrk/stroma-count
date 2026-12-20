#ifndef SC_OUTPUT_H
#define SC_OUTPUT_H
#include "classify.h"
#include "../focus/file.h"
typedef struct {double x,y,base,adjust;int label,truth,reason,alternative,detail;} Mark;
int sc_html(const PathChar *,const Image *,const Mark *,int,int);
#endif
