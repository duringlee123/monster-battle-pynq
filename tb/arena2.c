// Tournament on the PC: does more thinking win more? Players: -1 random, -2 always the strongest hits, n>0 = n battles per cell,
// n<-9 = a fixed budget of -n battles for the whole decision, spread over randomly drawn cells
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "mon2.h"
static uint32_t R=1; static uint32_t rn(void){ return R=xs(R); } static uint32_t S[NJ*NJ];
static int play(const tab_t *t,const state_t *s,int q,int kind){
    joint_t A,B; joints(s,0,&A); joints(s,1,&B); const joint_t *me=q?&B:&A; if(kind==-1) return (int)((rn()>>8)%me->n);
    if(kind==-2){ int best=0,bv=-1; for(int k=0;k<me->n;k++){ int v=0; for(int z=0;z<2;z++){ int a=me->a[k][z], i=s->act[q][z]; if(a<7) for(int f=0;f<2;f++){ int j=s->act[!q][f], m=a==6?3:a>>1; if((a==6||f==(a&1))&&s->hp[!q][j]){ int d=t->dmg[q][i*16+m*4+j]*t->acc[q][i*4+m]/256; v+=d>s->hp[!q][j]?s->hp[!q][j]:d; } } } if(v>bv){ bv=v; best=k; } } return best; }
    uint32_t sd=rn(); think_v(t,s,&A,&B,(uint32_t)kind,sd,S); return choose(S,A.n,B.n,q,rn(),0); }
int main(int c,char**v){ int KA=atoi(v[1]),KB=atoi(v[2]),N=atoi(v[3]); R=(uint32_t)atoi(v[4])*2654435761u|1; int w=0,l=0,d=0; long rounds=0; (void)c;
  for(int g=0;g<N;g++){ uint8_t tm[2][4]; for(int q=0;q<2;q++) for(int i=0;i<4;i++){ int k,ok; do{ k=(rn()>>8)%NSPEC; ok=1; for(int j=0;j<i;j++) ok&=tm[q][j]!=k; }while(!ok); tm[q][i]=(uint8_t)k; }
    if(!getenv("MIXED")){ memcpy(tm[1],tm[0],4); for(int i=3;i>0;i--){ int j=(int)((rn()>>8)%(uint32_t)(i+1)); uint8_t x=tm[1][i]; tm[1][i]=tm[1][j]; tm[1][j]=x; } }     // same four monsters, other order
    for(int f=0;f<2;f++){ uint8_t u[2][4]; memcpy(u[0],tm[f],4); memcpy(u[1],tm[!f],4); tab_t t; state_t s; make_tables(&t,u,0); start_state(&t,&s); int k=0;          // same teams twice, sides swapped
      while(!over(&s)&&k<80){ if(k%10==0) make_tables(&t,u,k); joint_t A,B; joints(&s,0,&A); joints(&s,1,&B); int i=play(&t,&s,0,f?KB:KA), j=play(&t,&s,1,f?KA:KB); uint8_t z[2][2]={{A.a[i][0],A.a[i][1]},{B.a[j][0],B.a[j][1]}}; uint32_t h=rn(),x=rn(); turn2(&t,&s,z,h,x,0); k++; }
      int o=over(&s); rounds+=k; if(!o) d++; else if((o==1)==(f==0)) w++; else l++; } }
  printf("%6d vs %6d: %4d-%4d-%d  %.1f%%  (%.1f rounds)\n",KA,KB,w,l,d,100*(w+.5*d)/(w+l+d),(double)rounds/(2*N)); }
