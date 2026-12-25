#include "mon2.h"
enum { FIRE, WATER, GRASS, VOLT, ROCK, ICE };
static const uint8_t chart[6][6]={ {2,2,8,4,2,8},{8,2,2,4,8,4},{2,8,2,4,8,2},{4,8,2,2,2,4},{8,4,4,8,4,8},{2,2,8,4,4,2} };   // quarters
typedef struct { uint8_t power, acc, type; } move_t;
typedef struct { uint8_t type, hp, atk, def, spd, heal; move_t m[4]; } spec_t;     // m[3] = special; power 0 = heals itself
static const spec_t S[NSPEC]={
 {FIRE ,170,70,50,80, 0,{{44,243,FIRE},{78,166,FIRE},{40,235,ROCK},{30,235,FIRE}}},
 {WATER,215,55,72,40,28,{{44,243,WATER},{74,172,WATER},{42,235,ICE},{0,255,WATER}}},
 {GRASS,190,60,60,60,27,{{44,243,GRASS},{72,178,GRASS},{42,235,ROCK},{0,255,GRASS}}},
 {VOLT ,155,72,46,95, 0,{{44,243,VOLT},{80,160,VOLT},{40,235,ICE},{30,235,VOLT}}},
 {ROCK ,225,66,80,25, 0,{{44,243,ROCK},{76,166,ROCK},{42,230,VOLT},{30,225,ROCK}}},
 {ICE  ,175,68,52,70, 0,{{44,243,ICE},{76,168,ICE},{42,235,WATER},{30,235,ICE}}} };
void make_tables(tab_t *t, const uint8_t team[2][4], int round){
    int scale=SCALE; for(int k=10;k<=round&&k<=40;k+=10) scale+=scale/2;
    for(int s=0;s<2;s++) for(int i=0;i<4;i++){
        const spec_t *a=&S[team[s][i]]; int r=0; t->maxhp[s][i]=a->hp; t->heal[s][i]=(uint8_t)(a->heal>>(round/10>4?4:round/10)); t->spread[s][i]=a->m[3].power>0;
        for(int m=0;m<4;m++){ t->acc[s][i*4+m]=a->m[m].acc;
            for(int j=0;j<4;j++){ const spec_t *d=&S[team[!s][j]]; uint32_t v=(uint32_t)a->m[m].power*a->atk*chart[a->m[m].type][d->type]*(a->m[m].type==a->type?5:4)*(uint32_t)scale/(d->def*1600u); t->dmg[s][i*16+m*4+j]= v>250?250:(uint8_t)v; } }
        for(int q=0;q<2;q++) for(int j=0;j<4;j++){ int x=S[team[q][j]].spd; r+= x>a->spd || (x==a->spd && j*2+q<i*2+s); }
        t->rank[s][i]=(uint8_t)r;
    }
}
void start_state(const tab_t *t, state_t *s){ for(int k=0;k<2;k++){ for(int i=0;i<4;i++) s->hp[k][i]=t->maxhp[k][i]; for(int q=0;q<2;q++){ s->act[k][q]=(uint8_t)q; s->prot[k][q]=0; } } }
static void bench(const uint8_t a[2], int b[2]){ int n=0; for(int i=0;i<4;i++) if(i!=a[0]&&i!=a[1]) b[n++]=i; }
int legal(const state_t *s, int side, int k, int a){
    int f=!side, b[2]; if(!s->hp[side][s->act[side][k]]) return a==7;                 // an empty slot does nothing
    if(a<6) return s->hp[f][s->act[f][a&1]]>0;
    if(a==6) return 1;
    if(a==7) return !s->prot[side][k];
    bench(s->act[side],b); return s->hp[side][b[a-8]]>0;
}
void joints(const state_t *s, int side, joint_t *j){ j->n=0; for(int a=0;a<10;a++) if(legal(s,side,0,a)) for(int b=0;b<10;b++) if(legal(s,side,1,b) && !(a>7&&a==b)){ j->a[j->n][0]=(uint8_t)a; j->a[j->n++][1]=(uint8_t)b; } }
int over(const state_t *s){ int a=0,b=0; for(int i=0;i<4;i++){ a|=s->hp[0][i]; b|=s->hp[1][i]; } return !b?1:!a?2:0; }
static void refill(state_t *s, int q){ for(int k=0;k<2;k++) if(!s->hp[q][s->act[q][k]]){ int b[2]; bench(s->act[q],b); int n= s->hp[q][b[0]]?b[0]:s->hp[q][b[1]]?b[1]:-1; if(n>=0){ s->act[q][k]=(uint8_t)n; s->prot[q][k]=0; } } }
void turn2(const tab_t *t, state_t *s, const uint8_t a[2][2], uint32_t racc, uint32_t rdmg, event_t *ev){
    uint8_t pr[2][2]; if(ev) ev->n=0;
    for(int q=0;q<2;q++){ int b[2]; bench(s->act[q],b); for(int k=0;k<2;k++) pr[q][k]= a[q][k]==7 && s->hp[q][s->act[q][k]]; for(int k=0;k<2;k++) if(a[q][k]>7) s->act[q][k]=(uint8_t)b[a[q][k]-8]; }
    int ord[4]={0,1,2,3}; for(int i=1;i<4;i++) for(int j=i;j>0;j--){ int x=ord[j-1],y=ord[j]; if(t->rank[y>>1][s->act[y>>1][y&1]]<t->rank[x>>1][s->act[x>>1][x&1]]){ ord[j-1]=y; ord[j]=x; } }
    for(int o=0;o<4;o++){
        int x=ord[o], q=x>>1, f=!q, i=s->act[q][x&1], c=a[q][x&1]; if(!s->hp[q][i] || c>6) continue;
        if(c==6 && !t->spread[q][i]){ int h=s->hp[q][i]+t->heal[q][i]; s->hp[q][i]=(uint8_t)(h>t->maxhp[q][i]?t->maxhp[q][i]:h); if(ev){ int n=ev->n++; ev->who[n]=(uint8_t)x; ev->did[n]=6; ev->target[n]=(uint8_t)x; ev->hit[n]=1; ev->crit[n]=0; ev->dmg[n]=t->heal[q][i]; } continue; }
        int m=c==6?3:c>>1, first=c==6?0:c&1, last=c==6?1:c&1; if(c<6 && !s->hp[f][s->act[f][first]]) first=last=!first;                        // the target is gone: take the other one
        uint32_t roll=rdmg>>(8*x)&255; int hit=(racc>>(8*x)&255)<t->acc[q][i*4+m], crit=roll<16;
        for(int k=first;k<=last;k++){ int j=s->act[f][k]; if(!s->hp[f][j]) continue;
            uint32_t d=(t->dmg[q][i*16+m*4+j]*(224+2*(roll&15)))>>8; if(crit) d+=d>>1; if(d>255) d=255; int blocked=pr[f][k]; if(!hit||blocked) d=0;
            s->hp[f][j]=(uint8_t)(s->hp[f][j]>d?s->hp[f][j]-d:0);
            if(ev){ int n=ev->n++; ev->who[n]=(uint8_t)x; ev->did[n]=(uint8_t)c; ev->target[n]=(uint8_t)(f*2+k); ev->hit[n]=(uint8_t)(blocked?2:hit); ev->crit[n]=(uint8_t)(crit&&d); ev->dmg[n]=(uint8_t)d; } }
    }
    for(int q=0;q<2;q++){ for(int k=0;k<2;k++) s->prot[q][k]=pr[q][k]; refill(s,q); }
}
