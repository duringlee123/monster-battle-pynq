// The fast version must give exactly the numbers of the plain one, in many random positions. Also measures speed.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "mon2.h"
static uint32_t R=1; static uint32_t rn(void){ return R=xs(R); } static double now(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return t.tv_sec+t.tv_nsec*1e-9; }
int main(int c,char**v){ int N=c>1?atoi(v[1]):60; R=c>2?atoi(v[2])*7919u+1:12345; static uint32_t a[NJ*NJ], b[NJ*NJ]; long cells=0,bad=0,maxj=0,plays=0; double ta=0,tb=0; int seen[10]={0}, ends=0;
  for(int k=0;k<N;k++){ uint8_t tm[2][4]; for(int s=0;s<2;s++) for(int i=0;i<4;i++) tm[s][i]=(rn()>>8)%NSPEC; tab_t t; state_t s; make_tables(&t,tm,(k%4)*10); start_state(&t,&s);
    for(int q=0;q<k%14;q++){ joint_t A,B; if(over(&s)) break; joints(&s,0,&A); joints(&s,1,&B); int i=(rn()>>8)%A.n, j=(rn()>>8)%B.n; uint8_t z[2][2]={{A.a[i][0],A.a[i][1]},{B.a[j][0],B.a[j][1]}}; for(int x=0;x<4;x++) seen[z[x>>1][x&1]]++; uint32_t h=rn(), d=rn(); turn2(&t,&s,z,h,d,0); }
    if(over(&s)){ ends++; continue; } joint_t A,B; joints(&s,0,&A); joints(&s,1,&B); int runs=1+k%5; uint32_t sd=rn(); if(A.n>maxj) maxj=A.n; memset(a,0,sizeof a); memset(b,0,sizeof b);
    double t0=now(); think_c(&t,&s,&A,&B,runs,sd,a); double t1=now(); think_v(&t,&s,&A,&B,runs,sd,b); ta+=t1-t0; tb+=now()-t1; for(int i=0;i<NJ*NJ;i++) bad+=a[i]!=b[i]; cells+=A.n*B.n; plays+=(long)A.n*B.n*runs; }
  printf("%d positions (%d finished), %ld cells, most joint actions %ld, different numbers %ld | plain %.2f, fast %.1f M battles/s | actions used",N,ends,cells,maxj,bad,plays/ta/1e6,plays/tb/1e6); for(int i=0;i<10;i++) printf(" %d",seen[i]); printf("\n"); return bad!=0; }
