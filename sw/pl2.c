#include "mon2.h"
#include "xil_io.h"
#include "pl2_map.h"
// Drives the 2-against-2 HLS block over AXI-Lite: rules, position and both lists of joint actions go in, all sums come out.
#ifndef LANES
#define LANES 2
#endif
#define BASE 0x43C00000u
static uint32_t shadow[101]; static int valid;
void pl_reset(void){ valid=0; }
static inline uint32_t now(void){ __asm__ volatile("dsb sy":::"memory"); return Xil_In32(0xF8F00200); }
// runs must be a multiple of LANES. busy = timer ticks the block itself was working
int think_pl(const tab_t *t, const state_t *s, const joint_t *A, const joint_t *B, uint32_t runs, uint32_t seed, uint32_t *sum, uint32_t *busy){
    union { uint8_t b[404]; uint32_t w[101]; } c; const uint8_t *p=(const uint8_t*)t; int n=0;
    for(int i=0;i<192;i++) c.b[n++]=p[i];
    p=(const uint8_t*)s; for(int i=0;i<16;i++) c.b[n++]=p[i];
    for(int i=0;i<NJ;i++) c.b[n++]= i<A->n ? (uint8_t)(A->a[i][0]|A->a[i][1]<<4) : 0;
    for(int i=0;i<NJ;i++) c.b[n++]= i<B->n ? (uint8_t)(B->a[i][0]|B->a[i][1]<<4) : 0;
    for(int i=0;i<101;i++) if(!valid || c.w[i]!=shadow[i]){ Xil_Out32(BASE+PL_CFG+4u*(uint32_t)i,c.w[i]); shadow[i]=c.w[i]; }
    valid=1; Xil_Out32(BASE+PL_NA,(uint32_t)A->n); Xil_Out32(BASE+PL_NB,(uint32_t)B->n); Xil_Out32(BASE+PL_STEPS,runs/LANES); Xil_Out32(BASE+PL_SEED,seed);
    Xil_Out32(BASE+4,1); Xil_Out32(BASE+8,1); Xil_Out32(BASE+12,Xil_In32(BASE+12));     // let the done line rise so the ILA can see it
    uint32_t t0=now(); Xil_Out32(BASE,1); while(!(Xil_In32(BASE)&2)) if(now()-t0>3250000000u) return 1;      // 10 s: never hang the game
    if(busy) *busy=now()-t0;
    uint32_t cells=(uint32_t)(A->n*B->n), w=0; int i=0,j=0;
    for(uint32_t k=0;k<cells;k++){ if(!(k&1)) w=Xil_In32(BASE+PL_SUM+2*k); sum[i*NJ+j]= k&1 ? w>>16 : w&0xffff; if(++j==B->n){ j=0; i++; } }
    return 0;
}
