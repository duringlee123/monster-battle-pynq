#include "mon2.h"
// Simulated players, two random bytes for the choice (p, g) and one for rare actions (r) per monster:
// take the best of CAND random attacks (one that finishes its target counts most), now and then switch or protect.
static int value(const tab_t *t, const state_t *s, int q, int i, int m, int k){
    const uint8_t *fa=s->act[!q]; if(!s->hp[!q][fa[k]]) k=!k;
    int v=t->dmg[q][i*16+m*4+fa[k]]; if(m==3) v+=v>>1; if(v>255) v=255;
    if(KO && v>=s->hp[!q][fa[k]] && v) v=255;
    return v;
}
static void policy(const tab_t *t, const state_t *s, int q, uint32_t p, uint32_t g, uint32_t r, uint8_t out[2]){
    int sw[2]={0,0};
    for(int k=0;k<2;k++){
        uint32_t x=p>>(8*(q*2+k))&255, y=r>>(8*(q*2+k))&255; int i=s->act[q][k]; out[k]=7; if(!s->hp[q][i]) continue;
        int a=8+(int)(y>>4&1); if((y&15)==0 && legal(s,q,k,a) && !(k && sw[0]==a)){ out[k]=(uint8_t)a; sw[k]=a; continue; }
        if((y&15)==1 && !s->prot[q][k]) continue;
        uint32_t c=x|(g>>(8*(q*2+k))&255)<<8; int m1=0,k1=0,best=-1;                       // 3 bits per candidate: move, target
        for(int z=0;z<CAND;z++){ int m=c>>(3*z)&3, f=c>>(3*z+2)&1, v=value(t,s,q,i,m,f); if(v>best){ best=v; m1=m; k1=f; } }
        out[k]=(uint8_t)(m1==3?6:m1*2+k1);
    }
}
void think_c(const tab_t *t, const state_t *s0, const joint_t *A, const joint_t *B, uint32_t runs, uint32_t seed, uint32_t *sum){
    for(int i=0;i<A->n;i++) for(int j=0;j<B->n;j++){ uint32_t v=0;
        for(uint32_t n=0;n<runs;n++){ state_t s=*s0; uint32_t x=seed_of(seed,n);
            for(int k=0;k<TURNS;k++){ uint32_t p=x=xs(x), g=CAND>2?(x=xs(x)):0, r=x=xs(x), h=x=xs(x), d=x=xs(x); uint8_t a[2][2]={{A->a[i][0],A->a[i][1]},{B->a[j][0],B->a[j][1]}}; if(k){ policy(t,&s,0,p,g,r,a[0]); policy(t,&s,1,p,g,r,a[1]); } turn2(t,&s,a,h,d,0); }
            int u=0,w=0; for(int q=0;q<4;q++){ u+=s.hp[0][q]; w+=s.hp[1][q]; } v+=u>w?2:u==w; }
        sum[i*NJ+j]=v; }
}
