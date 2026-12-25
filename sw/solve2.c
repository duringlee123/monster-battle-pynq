#include "mon2.h"
// Both sides decide at the same moment, so the table of sums is solved as a game (fictitious play) and the action is drawn from the mix.
// Sums stay below 32768 (up to 4096 battles per cell), so 16 bits are enough. Compiled for speed on the board: 98 x 98 cells and 3000 steps take some milliseconds.
int choose(const uint32_t *sum, int nA, int nB, int side, uint32_t rnd, float *mix){
    enum { IT=3000 }; static int16_t v[NJ][NJ], w[NJ][NJ]; int32_t ra[NJ]={0}, rb[NJ]={0}; int n=side?nB:nA, m=side?nA:nB, cnt[NJ]={0}, a=0;
    for(int x=0;x<n;x++) for(int y=0;y<m;y++){ int16_t z=(int16_t)(side?-(int32_t)sum[y*NJ+x]:(int32_t)sum[x*NJ+y]); v[x][y]=z; w[y][x]=z; }      // w = v turned, so that both loops run along memory
    for(int it=0;it<IT;it++){
        if(it>=IT/4) cnt[a]++;
        const int16_t *p=v[a]; for(int k=0;k<m;k++) rb[k]+=p[k];
        int b=0; for(int k=1;k<m;k++) if(rb[k]<rb[b]) b=k;
        p=w[b]; for(int k=0;k<n;k++) ra[k]+=p[k];
        a=0; for(int k=1;k<n;k++) if(ra[k]>ra[a]) a=k; }
    if(mix) for(int k=0;k<n;k++) mix[k]=(float)cnt[k]/(IT-IT/4);
    int r=(int)((rnd>>8)%(IT-IT/4)); for(int k=0;k<n;k++){ if(r<cnt[k]) return k; r-=cnt[k]; } return a;
}
