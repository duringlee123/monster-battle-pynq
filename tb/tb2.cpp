#include <cstdio>
#include <cstring>
#include "think2_hls.h"
#include "../sw/rules2.c"   // compiled as C++ here: the HLS C front end is too old for these files
#include "../sw/think2.c"
#ifndef POSN
#define POSN 14
#endif
#ifndef MAXJ
#define MAXJ 98              // use only this many joint actions per side (the Verilog simulation is slow)
#endif
int main(){
    static uint32_t ref[NJ*NJ]; static ap_uint<32> cfg[CFGW], out[SUMW]; uint32_t r=4242; long bad=0, cells=0, tot=0; int used[10]={0};
    for(int k=0;k<POSN;k++){
        uint8_t tm[2][4]; for(int q=0;q<2;q++) for(int i=0;i<4;i++){ r=xs(r); tm[q][i]=(r>>9)%NSPEC; }
        tab_t t; state_t s; memset(&t,0,sizeof t); make_tables(&t,tm,(k%3)*10); start_state(&t,&s); joint_t A,B;
        for(int z=0;z<k%12;z++){ if(over(&s)) break; joints(&s,0,&A); joints(&s,1,&B); r=xs(r); int i=(r>>8)%A.n; r=xs(r); int j=(r>>8)%B.n; uint8_t a[2][2]={{A.a[i][0],A.a[i][1]},{B.a[j][0],B.a[j][1]}}; r=xs(r); uint32_t h=r; r=xs(r); state_t o=s; turn2(&t,&s,a,h,r,0); if(over(&s)){ s=o; break; } }
        joints(&s,0,&A); joints(&s,1,&B);
        for(int q=0;q<2;q++){ joint_t *J=q?&B:&A; if(J->n>MAXJ){ for(int i=0;i<MAXJ;i++){ int g=i*J->n/MAXJ; J->a[i][0]=J->a[g][0]; J->a[i][1]=J->a[g][1]; } J->n=MAXJ; } for(int i=0;i<J->n;i++){ used[J->a[i][0]]++; used[J->a[i][1]]++; } }
        uint8_t raw[4*CFGW]={0}; memcpy(raw,&t,192); memcpy(raw+192,&s,16); for(int i=0;i<A.n;i++) raw[208+i]=A.a[i][0]|A.a[i][1]<<4; for(int i=0;i<B.n;i++) raw[306+i]=B.a[i][0]|B.a[i][1]<<4;
        for(int i=0;i<CFGW;i++){ uint32_t w; memcpy(&w,raw+4*i,4); cfg[i]=w; }
        uint32_t runs=LANES*(1+k%3); r=xs(r); think_c(&t,&s,&A,&B,runs,r,ref); think2_hls(cfg,A.n,B.n,runs/LANES,r,out);
        for(int i=0;i<A.n;i++) for(int j=0;j<B.n;j++){ int c=i*B.n+j; uint32_t w=out[c>>1], v=c&1?w>>16:w&0xffff; tot+=ref[i*NJ+j]; bad+=v!=ref[i*NJ+j]; cells++; }
    }
    printf("sizes %d %d  positions %d  cells %ld  different numbers %ld  (sum %ld)\n",(int)sizeof(tab_t),(int)sizeof(state_t),POSN,cells,bad,tot); return bad!=0;
}
