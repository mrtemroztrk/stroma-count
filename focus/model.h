#ifndef SC_FOCUS_H
#define SC_FOCUS_H
#include "../dots/context.h"
#include "../dots/output.h"
enum { STEPS=40 };
typedef struct { double offset, rule[STEPS][4]; } Card;
typedef struct { Card tissue, review; } Model;
int sc_focus(const Byte *,int,int,const double *,int,const Model *,Mark *,double *);
#endif
