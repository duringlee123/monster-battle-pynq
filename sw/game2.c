// The 2-against-2 game: referee and opponent. One source for the board (BOARD defined, talks over the serial port at 115200 baud)
// and for the PC (talks over stdin/stdout). The window only draws and asks. Every line ends in *XX (xor of the characters before the star).
//   V number                      -> V monster2 TURNS HW number        HW = 1: the hardware engine is there
//   N seed a0..a3 b0..b3          -> S ...                             (the first two of each team start)
//   P action0 action1 engine runs -> E ... then S ...                  one round
//   T                             -> T cells, then for the opponent's 5 likeliest plans: action0 action1 percent win-rate
//   H engine runs                 -> H action0 action1 win-rate micros
//   B runs                        -> B micros of the three engines, battles, different numbers
// engine: 0 = plain C, 1 = vector code (NEON on the board, AVX2 on a PC), 2 = hardware
#include <string.h>
#include "mon2.h"
#ifdef USE_PL
int think_pl(const tab_t *t, const state_t *s, const joint_t *A, const joint_t *B, uint32_t runs, uint32_t seed, uint32_t *sum, uint32_t *busy);
void pl_reset(void);
#define HW 1
#else
#define HW 0
#endif
static uint8_t x_sum;
#ifdef BOARD
#include "xil_cache.h"
#include "xil_io.h"
#define UART 0xE0000000u
#define GPIO 0x41200000u
static void raw(char c){ while(Xil_In32(UART+0x2C)&0x10); Xil_Out32(UART+0x30,(uint8_t)c); }
static void flush(void){}
static uint64_t ticks(void){ uint32_t h,l; do{ h=Xil_In32(0xF8F00204); l=Xil_In32(0xF8F00200); }while(Xil_In32(0xF8F00204)!=h); return (uint64_t)h<<32|l; }
static uint32_t us_since(uint64_t t){ return (uint32_t)((ticks()-t+162)/325); }                    // global timer = 325 MHz
static int readline(char *b, int max){ int n=0; for(;;){ if(Xil_In32(UART+0x2C)&2) continue; char c=(char)Xil_In32(UART+0x30); if(c=='\n'||c=='\r'){ if(n){ b[n]=0; return 1; } } else if(n<max-1) b[n++]=c; else n=0; } }
#if HW
static void marker(uint32_t v){ __asm__ volatile("dsb sy":::"memory"); Xil_Out32(GPIO+8,v); }           // which engine is busy, watched by the ILA
static void leds(uint32_t v){ Xil_Out32(GPIO,v); }
#else
static void marker(uint32_t v){ (void)v; }
static void leds(uint32_t v){ (void)v; }
#endif
static void setup(void){
    Xil_ICacheEnable(); Xil_DCacheEnable(); Xil_Out32(0xF8F00208,1);
#if HW
    Xil_Out32(GPIO+4,0); Xil_Out32(GPIO+12,0); marker(0); leds(1);
#endif
    // 115200 8N1 from the 100 MHz UART clock: 100e6 / (124 * 7) = 115207
    Xil_Out32(UART,0x28); Xil_Out32(UART+4,0x20); Xil_Out32(UART+0x18,124); Xil_Out32(UART+0x34,6); Xil_Out32(UART,0x03); Xil_Out32(UART,0x14);
}
#else
#include <stdio.h>
#include <time.h>
static void raw(char c){ putchar(c); }
static void flush(void){ fflush(stdout); }
static uint64_t ticks(void){ struct timespec t; clock_gettime(CLOCK_MONOTONIC,&t); return (uint64_t)t.tv_sec*1000000000u+(uint64_t)t.tv_nsec; }
static uint32_t us_since(uint64_t t){ return (uint32_t)((ticks()-t)/1000); }
static int readline(char *b, int max){ do{ if(!fgets(b,max,stdin)) return 0; b[strcspn(b,"\r\n")]=0; }while(!*b); return 1; }
static void marker(uint32_t v){ (void)v; }
static void leds(uint32_t v){ (void)v; }
static void setup(void){}
#endif
static void put(char c){ x_sum^=(uint8_t)c; raw(c); }
static void word(const char *s){ while(*s) put(*s++); }
static void num(uint32_t v){ char b[10]; int n=0; do{ b[n++]=(char)('0'+v%10); v/=10; }while(v); put(' '); while(n) put(b[--n]); }
static void eol(void){ static const char h[]="0123456789ABCDEF"; uint8_t s=x_sum; raw('*'); raw(h[s>>4]); raw(h[s&15]); raw('\r'); raw('\n'); x_sum=0; flush(); }
static void fail(const char *w){ word("X "); word(w); eol(); }

static uint8_t team[2][4]; static tab_t T; static state_t S; static uint32_t R=1, turnno, sum[NJ*NJ]; static int ready, thoughts, cells;
static struct { uint8_t a, b, p, w; } top[5]; static uint32_t t_sim, t_all; static float mix[2][NJ];
static uint32_t roll(void){ return R=xs(R); }
static int ended(void){ int o=over(&S), a=0, b=0; if(o||turnno<60) return o; for(int i=0;i<4;i++){ a+=S.hp[0][i]; b+=S.hp[1][i]; } return a>b?1:2; }        // after 60 rounds the healthier side wins
static void show(void){ word("S"); num(turnno); num((uint32_t)ended()); for(int q=0;q<2;q++){ num(S.act[q][0]); num(S.act[q][1]); num(S.prot[q][0]); num(S.prot[q][1]); for(int i=0;i<4;i++){ num(S.hp[q][i]); num(T.maxhp[q][i]); } } eol(); }
static int simulate(int e, const joint_t *A, const joint_t *B, uint32_t runs, uint32_t seed){
    int err=0; marker(1u<<e); uint64_t t=ticks();
    if(e==0) think_c(&T,&S,A,B,runs,seed,sum); else if(e==1) think_v(&T,&S,A,B,runs,seed,sum);
#if HW
    else err=think_pl(&T,&S,A,B,runs,seed,sum,0);
#endif
    t_sim=us_since(t); marker(0); return err; }
static int think(int side, int e, uint32_t runs, const joint_t *A, const joint_t *B, uint32_t *win){        // -1 = the engine failed
    uint64_t t=ticks(); if(simulate(e,A,B,runs,roll())) return -1;
    int n[2]={A->n,B->n}, pick=choose(sum,A->n,B->n,side,roll(),mix[side]); choose(sum,A->n,B->n,!side,1,mix[!side]);
    static float val[NJ]; float tot=0; for(int k=0;k<NJ;k++) val[k]=0;
    for(int i=0;i<A->n;i++) for(int j=0;j<B->n;j++){ float o=mix[!side][side?i:j]; if(o>0){ float v=(float)sum[i*NJ+j]/(2.f*(float)runs); val[side?j:i]+=(side?1-v:v)*o; } }
    for(int k=0;k<n[side];k++) tot+=mix[side][k]*val[k];
    *win=(uint32_t)(100*tot+.5f); cells=A->n*B->n; static uint8_t used[NJ]; memset(used,0,sizeof used); thoughts=0;
    for(int z=0;z<5;z++){ int b=-1; for(int k=0;k<n[side];k++) if(!used[k]&&(b<0||mix[side][k]>mix[side][b])) b=k; if(b<0) break; used[b]=1; const uint8_t *a=(side?B:A)->a[b]; top[z].a=a[0]; top[z].b=a[1]; top[z].p=(uint8_t)(100*mix[side][b]+.5f); top[z].w=(uint8_t)(100*val[b]+.5f); thoughts++; }
    t_all=us_since(t); return pick;
}
static int args(const char *s, uint32_t *v, int max){ int n=0; while(*s && n<max){ while(*s==' ') s++; if(*s<'0'||*s>'9') break; uint32_t x=0; while(*s>='0'&&*s<='9') x=x*10+(uint32_t)(*s++-'0'); v[n++]=x; } return n; }
static int good(uint32_t e, uint32_t runs){ return e<2u+HW && runs>=1 && runs<=4096; }
static void line(const char *s){
    uint32_t v[10]={0}, w; int n=args(s+1,v,10); static joint_t A,B;
    if(*s=='V'){ word("V monster2"); num(TURNS); num(HW); num(v[0]); eol(); return; }
    if(*s=='N'){ int ok=n==9; uint8_t tm[2][4]; for(int i=0;i<8&&ok;i++){ ok=v[1+i]<NSPEC; tm[i/4][i%4]=(uint8_t)v[1+i]; } if(!ok){ fail("team"); return; }
        memcpy(team,tm,8); make_tables(&T,(const uint8_t(*)[4])team,0); start_state(&T,&S); R=v[0]?v[0]:1; turnno=0; ready=1; thoughts=0; leds(0xF);
#if HW
        pl_reset();
#endif
        show(); return; }
    if(!ready){ fail("no battle"); return; }
    if(*s=='S'){ show(); return; }
    if(*s=='T'){ if(!thoughts){ fail("no thought"); return; } word("T"); num((uint32_t)cells); for(int i=0;i<thoughts;i++){ num(top[i].a); num(top[i].b); num(top[i].p); num(top[i].w); } eol(); return; }
    if(*s!='P'&&*s!='H'&&*s!='B'){ fail("command"); return; }
    if(ended()){ fail("over"); return; }
    joints(&S,0,&A); joints(&S,1,&B);
    if(*s=='H'){ if(n!=2||!good(v[0],v[1])){ fail("args"); return; } int k=think(0,(int)v[0],v[1],&A,&B,&w); thoughts=0; if(k<0){ fail("engine"); return; } word("H"); num(A.a[k][0]); num(A.a[k][1]); num(w); num(t_sim); eol(); return; }
    if(*s=='B'){
        if(n!=1||!good(0,v[0])){ fail("args"); return; }
        uint32_t seed=roll(), h[3]={0,0,0}, us[3]={0,0,0}, bad=0; for(int e=0;e<2+HW;e++){ if(simulate(e,&A,&B,v[0],seed)){ fail("engine"); return; } us[e]=t_sim; uint32_t x=2166136261u; for(int i=0;i<A.n;i++) for(int j=0;j<B.n;j++) x=(x^sum[i*NJ+j])*16777619u; h[e]=x; bad+=h[e]!=h[0]; }        // the tables are compared by a checksum: three of them do not fit into the on-chip memory
        word("B"); for(int e=0;e<3;e++) num(us[e]); num((uint32_t)(A.n*B.n)*v[0]); num(bad); eol(); return; }
    if(n!=4||!good(v[2],v[3])){ fail("args"); return; }
    int ok=0; for(int i=0;i<A.n;i++) ok|=A.a[i][0]==v[0]&&A.a[i][1]==v[1];
    if(!ok){ fail("illegal"); return; }
    int k=think(1,(int)v[2],v[3],&A,&B,&w); if(k<0){ fail("engine"); return; }                          // decided from the position alone, the player's choice is not used
    uint8_t a[2][2]={{(uint8_t)v[0],(uint8_t)v[1]},{B.a[k][0],B.a[k][1]}}; event_t e; uint32_t h=roll(), d=roll(); turn2(&T,&S,(const uint8_t(*)[2])a,h,d,&e); turnno++; make_tables(&T,(const uint8_t(*)[4])team,(int)turnno);
    word("E"); num(a[1][0]); num(a[1][1]); num(w); num(t_sim); num((uint32_t)cells*v[3]); num(t_all-t_sim); num(e.n); for(int i=0;i<e.n;i++){ num(e.who[i]); num(e.did[i]); num(e.target[i]); num(e.hit[i]); num(e.crit[i]); num(e.dmg[i]); } eol();
    leds(w>=75?0xF:w>=50?0x7:w>=25?0x3:0x1); show();
}
int main(void){ static char b[120]; setup(); line("V"); while(readline(b,sizeof b)) line(b); return 0; }
