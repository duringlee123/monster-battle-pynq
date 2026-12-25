#include "mon2.h"
#include "xil_cache.h"
#include "xil_io.h"
// Board check without a serial port: random 2-against-2 positions, every version must give the same table of sums.
#ifdef USE_PL
int think_pl(const tab_t *t, const state_t *s, const joint_t *A, const joint_t *B, uint32_t runs, uint32_t seed, uint32_t *sum, uint32_t *busy);
#define MODES 3
#else
#define MODES 2
#endif
#define POS 6
#define RUNS 12
typedef struct { uint32_t magic, modes, pos, runs, bad[3], us[3], hash[3], battles, err, cells, plbusy; } res_t;
volatile res_t result __attribute__((aligned(32)));
static uint32_t ref[NJ*NJ], out[NJ*NJ];
static inline uint32_t now(void){ __asm__ volatile("dsb sy":::"memory"); return Xil_In32(0xF8F00200); }
int main(void){
    Xil_ICacheEnable(); Xil_DCacheEnable(); Xil_Out32(0xF8F00208,1);
    result.magic=0; result.modes=MODES; result.pos=POS; result.runs=RUNS; result.battles=result.err=result.cells=result.plbusy=0; uint32_t r=20261224u;
    for(int m=0;m<3;m++){ result.bad[m]=result.us[m]=0; result.hash[m]=2166136261u; }
    for(int k=0;k<POS;k++){
        uint8_t tm[2][4]; for(int q=0;q<2;q++) for(int i=0;i<4;i++){ r=xs(r); tm[q][i]=(uint8_t)((r>>9)%NSPEC); }
        tab_t t; state_t s; joint_t A,B; make_tables(&t,tm,(k%2)*10); start_state(&t,&s);
        for(int z=0;z<k;z++){ joints(&s,0,&A); joints(&s,1,&B); r=xs(r); int i=(int)((r>>8)%(uint32_t)A.n); r=xs(r); int j=(int)((r>>8)%(uint32_t)B.n); uint8_t a[2][2]={{A.a[i][0],A.a[i][1]},{B.a[j][0],B.a[j][1]}}; r=xs(r); uint32_t h=r; r=xs(r); state_t o=s; turn2(&t,&s,(const uint8_t(*)[2])a,h,r,0); if(over(&s)){ s=o; break; } }
        joints(&s,0,&A); joints(&s,1,&B); r=xs(r); result.cells+=(uint32_t)(A.n*B.n); result.battles+=(uint32_t)(A.n*B.n)*RUNS;
        for(int m=0;m<MODES;m++){
            uint32_t *o=m?out:ref, t0=now();
            if(m==0) think_c(&t,&s,&A,&B,RUNS,r,o); else if(m==1) think_v(&t,&s,&A,&B,RUNS,r,o);
#ifdef USE_PL
            else { uint32_t b=0; result.err|=(uint32_t)think_pl(&t,&s,&A,&B,RUNS,r,o,&b); result.plbusy+=b/325; }
#endif
            result.us[m]+=(now()-t0)/325;
            for(int i=0;i<A.n;i++) for(int j=0;j<B.n;j++){ uint32_t v=o[i*NJ+j]; if(m && v!=ref[i*NJ+j]) result.bad[m]++; result.hash[m]=(result.hash[m]^v)*16777619u; }
        }
    }
    result.magic=0xB19D600D; Xil_DCacheFlush(); for(;;) __asm__ volatile("wfe");
}
