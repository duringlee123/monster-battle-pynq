#include "mon2.h"
// Many simulated battles at once, one byte per battle. The algorithm below is shared; only the small layer at the top differs:
// NEON on the board (16 battles), AVX2 on a PC (32 battles). Same rules as turn2 / policy.
#ifdef __ARM_NEON
#include <arm_neon.h>
#define LN 16
typedef uint8x16_t V; typedef uint8x8x2_t tbl; typedef struct { uint8x8x4_t a, b; } big; typedef struct { uint32x4_t w[4]; } rng;
#define D(x) vdupq_n_u8((uint8_t)(x))
#define AND vandq_u8
#define OR vorrq_u8
#define NOT vmvnq_u8
#define ANDN(m,a) vbicq_u8(a,m)
#define EQ vceqq_u8
#define LT vcltq_u8
#define SEL vbslq_u8
#define ADDS vqaddq_u8
#define SUBS vqsubq_u8
#define ADD vaddq_u8
#define MINU vminq_u8
#define SHR(v,n) vshrq_n_u8(v,n)
#define SHL(v,n) vshlq_n_u8(v,n)
#define LOAD vld1q_u8
#define STORE vst1q_u8
static inline tbl T16(const uint8_t *p){ tbl t; t.val[0]=vld1_u8(p); t.val[1]=vld1_u8(p+8); return t; }
static inline big T64(const uint8_t *p){ big t; for(int i=0;i<4;i++){ t.a.val[i]=vld1_u8(p+8*i); t.b.val[i]=vld1_u8(p+32+8*i); } return t; }
static inline V LOOK(tbl t, V i){ return vcombine_u8(vtbl2_u8(t,vget_low_u8(i)),vtbl2_u8(t,vget_high_u8(i))); }
static inline V look64(const big *t, V i){ const uint8x8_t k=vdup_n_u8(32), l=vget_low_u8(i), h=vget_high_u8(i); return vcombine_u8(vtbx4_u8(vtbl4_u8(t->a,l),t->b,vsub_u8(l,k)),vtbx4_u8(vtbl4_u8(t->a,h),t->b,vsub_u8(h,k))); }
static inline V MUL8(V a, V b){ return vcombine_u8(vshrn_n_u16(vmull_u8(vget_low_u8(a),vget_low_u8(b)),8),vshrn_n_u16(vmull_u8(vget_high_u8(a),vget_high_u8(b)),8)); }
static inline uint32x4_t xsv(uint32x4_t x){ x=veorq_u32(x,vshlq_n_u32(x,13)); x=veorq_u32(x,vshrq_n_u32(x,17)); return veorq_u32(x,vshlq_n_u32(x,5)); }
static inline uint32x4_t seedv(uint32x4_t x){ x=veorq_u32(x,vshrq_n_u32(x,16)); x=vaddq_u32(x,vshlq_n_u32(x,3)); x=veorq_u32(x,vshrq_n_u32(x,11)); x=vaddq_u32(x,vshlq_n_u32(x,15)); x=veorq_u32(x,vshrq_n_u32(x,7)); return vmaxq_u32(x,vdupq_n_u32(1)); }
static inline void seeds(rng *r, const uint32_t *sd){ for(int k=0;k<4;k++) r->w[k]=seedv(vld1q_u32(sd+4*k)); }
static inline void draw(rng *r, V b[4]){                                         // next random word of all battles, split into byte planes
    for(int k=0;k<4;k++) r->w[k]=xsv(r->w[k]);
    uint8x16x2_t e=vuzpq_u8(vreinterpretq_u8_u32(r->w[0]),vreinterpretq_u8_u32(r->w[1])), f=vuzpq_u8(vreinterpretq_u8_u32(r->w[2]),vreinterpretq_u8_u32(r->w[3])), g=vuzpq_u8(e.val[0],f.val[0]), h=vuzpq_u8(e.val[1],f.val[1]);
    b[0]=g.val[0]; b[1]=h.val[0]; b[2]=g.val[1]; b[3]=h.val[1];
}
#else
#include <immintrin.h>
#define LN 32
typedef __m256i V; typedef __m256i tbl; typedef struct { __m256i t[4]; } big; typedef struct { __m256i w[4]; } rng;
#define D(x) _mm256_set1_epi8((char)(x))
#define AND _mm256_and_si256
#define OR _mm256_or_si256
#define XOR _mm256_xor_si256
#define NOT(m) _mm256_xor_si256(m,D(255))
#define ANDN(m,a) _mm256_andnot_si256(m,a)
#define EQ _mm256_cmpeq_epi8
#define SEL(m,a,b) _mm256_blendv_epi8(b,a,m)
#define ADDS _mm256_adds_epu8
#define SUBS _mm256_subs_epu8
#define ADD _mm256_add_epi8
#define MINU _mm256_min_epu8
#define SHR(v,n) AND(_mm256_srli_epi16(v,n),D(255>>(n)))
#define SHL(v,n) AND(_mm256_slli_epi16(v,n),D(255<<(n)))
#define LOAD(p) _mm256_loadu_si256((const __m256i*)(p))
#define STORE(p,v) _mm256_storeu_si256((__m256i*)(p),v)
#define LOOK _mm256_shuffle_epi8
static inline V LT(V a,V b){ return NOT(EQ(_mm256_max_epu8(a,b),a)); }          // unsigned a<b
static inline tbl T16(const uint8_t *p){ return _mm256_broadcastsi128_si256(_mm_loadu_si128((const __m128i*)p)); }
static inline big T64(const uint8_t *p){ big b; for(int i=0;i<4;i++) b.t[i]=T16(p+16*i); return b; }
static inline V look64(const big *t, V i){ V l=AND(i,D(15)), h=SHR(i,4), r=_mm256_setzero_si256(); for(int q=0;q<4;q++) r=OR(r,AND(LOOK(t->t[q],l),EQ(h,D(q)))); return r; }
static inline V MUL8(V a, V b){ const V z=_mm256_setzero_si256(); return _mm256_packus_epi16(_mm256_srli_epi16(_mm256_mullo_epi16(_mm256_unpacklo_epi8(a,z),_mm256_unpacklo_epi8(b,z)),8),_mm256_srli_epi16(_mm256_mullo_epi16(_mm256_unpackhi_epi8(a,z),_mm256_unpackhi_epi8(b,z)),8)); }
static inline V xsv(V x){ x=XOR(x,_mm256_slli_epi32(x,13)); x=XOR(x,_mm256_srli_epi32(x,17)); return XOR(x,_mm256_slli_epi32(x,5)); }
static inline V seedv(V x){ x=XOR(x,_mm256_srli_epi32(x,16)); x=_mm256_add_epi32(x,_mm256_slli_epi32(x,3)); x=XOR(x,_mm256_srli_epi32(x,11)); x=_mm256_add_epi32(x,_mm256_slli_epi32(x,15)); x=XOR(x,_mm256_srli_epi32(x,7)); return _mm256_max_epu32(x,_mm256_set1_epi32(1)); }
static inline void seeds(rng *r, const uint32_t *sd){ for(int k=0;k<4;k++) r->w[k]=seedv(LOAD(sd+8*k)); }
static inline void draw(rng *r, V b[4]){                                         // next random word of all battles, split into byte planes
    const V g=_mm256_setr_epi8(0,4,8,12,1,5,9,13,2,6,10,14,3,7,11,15,0,4,8,12,1,5,9,13,2,6,10,14,3,7,11,15), o=_mm256_setr_epi32(0,4,1,5,2,6,3,7); V q[4];
    for(int k=0;k<4;k++){ r->w[k]=xsv(r->w[k]); q[k]=_mm256_permutevar8x32_epi32(LOOK(r->w[k],g),o); }
    V a=_mm256_unpacklo_epi64(q[0],q[1]), c=_mm256_unpackhi_epi64(q[0],q[1]), e=_mm256_unpacklo_epi64(q[2],q[3]), f=_mm256_unpackhi_epi64(q[2],q[3]);
    b[0]=_mm256_permute2x128_si256(a,e,0x20); b[1]=_mm256_permute2x128_si256(c,f,0x20); b[2]=_mm256_permute2x128_si256(a,e,0x31); b[3]=_mm256_permute2x128_si256(c,f,0x31);
}
#endif
#define Z D(0)
static inline V pick(V i, const V *a){ return SEL(EQ(i,D(0)),a[0],SEL(EQ(i,D(1)),a[1],SEL(EQ(i,D(2)),a[2],a[3]))); }
static inline V X4(V i){ return SHL(i,2); }
static const uint8_t B0[16]={2,2,1,1,2,2,0,0,1,0,0,0,1,0,0,0}, B1[16]={3,3,3,2,3,3,3,2,3,3,3,1,2,2,1,1};      // the two on the bench, by active pair
typedef struct { big dmg[2]; tbl acc[2], heal[2], spread[2], maxhp[2], rank[2]; } vt;
typedef struct { V m, k, sw, to, pr; } act_v;                                    // move 0..3, foe slot, switching?, bench 0/1, protecting?
static inline V bump(V d, V m3){ return ADDS(d,AND(m3,SHR(d,1))); }
static void kernel(const vt *T, const state_t *s0, const uint8_t first[4][LN], const uint32_t sd[LN], uint8_t score[LN]){
    V hp[2][4], ac[2][2], lp[2][2]; rng w; seeds(&w,sd);
    for(int q=0;q<2;q++){ for(int i=0;i<4;i++) hp[q][i]=D(s0->hp[q][i]); for(int k=0;k<2;k++){ ac[q][k]=D(s0->act[q][k]); lp[q][k]=D(s0->prot[q][k]?255:0); } }
    static const uint8_t tm[16]={0,0,1,1,2,2,3}, tk[16]={0,1,0,1,0,1}, tsw[16]={0,0,0,0,0,0,0,0,255,255}, tto[16]={0,0,0,0,0,0,0,0,0,1}, tpr[16]={0,0,0,0,0,0,0,255};
    const tbl tb0=T16(B0), tb1=T16(B1); const V one=D(1);
    for(int turn=0;turn<TURNS;turn++){
        V p[4], g[4], r[4], h[4], d[4]; draw(&w,p); if(CAND>2) draw(&w,g); else g[0]=g[1]=g[2]=g[3]=Z; draw(&w,r); draw(&w,h); draw(&w,d);
        act_v a[2][2]; V live[2][2]; const V was[2][2]={{ac[0][0],ac[0][1]},{ac[1][0],ac[1][1]}};      // both sides choose from the position before anyone switches
        for(int q=0;q<2;q++) for(int k=0;k<2;k++) live[q][k]=NOT(EQ(pick(ac[q][k],hp[q]),Z));
        for(int q=0;q<2;q++){
            V pair=ADD(X4(ac[q][0]),ac[q][1]), b0=LOOK(tb0,pair), b1=LOOK(tb1,pair);
            for(int k=0;k<2;k++){ act_v *z=&a[q][k]; int x=q*2+k;
                if(!turn){ V c=LOAD(first[x]); z->m=LOOK(T16(tm),c); z->k=LOOK(T16(tk),c); z->sw=LOOK(T16(tsw),c); z->to=LOOK(T16(tto),c); z->pr=AND(LOOK(T16(tpr),c),live[q][k]); }
                else {
                    V rare=AND(r[x],D(15)), al=NOT(EQ(pick(b0,hp[q]),Z)), bl=NOT(EQ(pick(b1,hp[q]),Z)), f0=was[!q][0], f1=was[!q][1], row=X4(X4(ac[q][k])); z->to=AND(SHR(r[x],4),one);
                    z->sw=AND(AND(EQ(rare,Z),live[q][k]),SEL(EQ(z->to,Z),al,bl)); if(k) z->sw=ANDN(AND(a[q][0].sw,EQ(z->to,a[q][0].to)),z->sw);
                    z->pr=ANDN(lp[q][k],AND(EQ(rare,one),live[q][k]));
                    const V l0=live[!q][0], l1=live[!q][1], e0=pick(f0,hp[!q]), e1=pick(f1,hp[!q]); V best=Z, bm=Z, bk=Z;
                    const V bits[4]={p[x],SHR(p[x],3),OR(SHR(p[x],6),SHL(AND(g[x],one),2)),SHR(g[x],1)};          // 3 bits per candidate
                    for(int c=0;c<CAND;c++){ V m=AND(bits[c],D(3)), kk=AND(SHR(bits[c],2),one), u0=OR(AND(EQ(kk,Z),l0),ANDN(l1,EQ(kk,one))), v=bump(look64(&T->dmg[q],ADD(ADD(row,X4(m)),SEL(u0,f0,f1))),EQ(m,D(3)));
                        if(KO) v=OR(v,ANDN(OR(EQ(v,Z),LT(v,SEL(u0,e0,e1))),D(255)));
                        V u=c?LT(best,v):D(255); best=SEL(u,v,best); bm=SEL(u,m,bm); bk=SEL(u,kk,bk); }
                    z->m=bm; z->k=bk;
                } }
            for(int k=0;k<2;k++) ac[q][k]=SEL(a[q][k].sw,SEL(EQ(a[q][k].to,Z),b0,b1),ac[q][k]);
        }
        V H[2][2], M[2][2], rk[4], pos[4], dm[4][2], sp[4], he[4], on[4], tg[4];
        for(int q=0;q<2;q++) for(int k=0;k<2;k++){ H[q][k]=pick(ac[q][k],hp[q]); M[q][k]=LOOK(T->maxhp[q],ac[q][k]); rk[q*2+k]=LOOK(T->rank[q],ac[q][k]); }
        for(int x=0;x<4;x++){ pos[x]=Z; for(int y=0;y<4;y++) if(y!=x) pos[x]=ADD(pos[x],AND(LT(rk[y],rk[x]),one)); }
        for(int x=0;x<4;x++){ int q=x>>1,k=x&1; act_v *z=&a[q][k]; V i=ac[q][k], row=X4(X4(i)), mm=X4(z->m), m3=EQ(z->m,D(3)), isp=LOOK(T->spread[q],i); on[x]=NOT(OR(z->sw,z->pr));
            if(!turn) on[x]=ANDN(EQ(LOAD(first[x]),D(7)),on[x]);
            V hit=LT(h[x],LOOK(T->acc[q],ADD(X4(i),z->m))), fac=ADD(D(224),SHL(AND(d[x],D(15)),1)), cr=LT(d[x],D(16)); sp[x]=AND(m3,isp); he[x]=AND(ANDN(isp,m3),LOOK(T->heal[q],i)); tg[x]=z->k;
            for(int f=0;f<2;f++){ V v=MUL8(look64(&T->dmg[q],ADD(ADD(row,mm),ac[!q][f])),fac);
                v=ADDS(v,AND(cr,SHR(v,1))); dm[x][f]=ANDN(a[!q][f].pr,AND(v,hit)); } }
        for(int o=0;o<4;o++) for(int x=0;x<4;x++){ int q=x>>1,k=x&1; V me=ANDN(EQ(H[q][k],Z),AND(EQ(pos[x],D(o)),on[x])), g0=NOT(EQ(H[!q][0],Z)), g1=NOT(EQ(H[!q][1],Z)), t0=EQ(tg[x],Z), isheal=ANDN(LOOK(T->spread[q],ac[q][k]),EQ(a[q][k].m,D(3)));
            V a0=ANDN(isheal,AND(me,OR(sp[x],OR(AND(t0,g0),ANDN(OR(t0,g1),g0))))), a1=ANDN(isheal,AND(me,OR(sp[x],OR(ANDN(t0,g1),ANDN(OR(NOT(t0),g0),g1)))));
            H[!q][0]=SUBS(H[!q][0],AND(a0,dm[x][0])); H[!q][1]=SUBS(H[!q][1],AND(a1,dm[x][1])); H[q][k]=MINU(M[q][k],ADDS(H[q][k],AND(me,he[x]))); }
        for(int q=0;q<2;q++){
            for(int i=0;i<4;i++) hp[q][i]=SEL(EQ(ac[q][0],D(i)),H[q][0],SEL(EQ(ac[q][1],D(i)),H[q][1],hp[q][i]));
            for(int k=0;k<2;k++){ V pair=ADD(X4(ac[q][0]),ac[q][1]), b0=LOOK(tb0,pair), b1=LOOK(tb1,pair), dead=EQ(pick(ac[q][k],hp[q]),Z), u0=ANDN(EQ(pick(b0,hp[q]),Z),dead), u1=ANDN(OR(u0,EQ(pick(b1,hp[q]),Z)),dead);
                ac[q][k]=SEL(u0,b0,SEL(u1,b1,ac[q][k])); lp[q][k]=ANDN(OR(u0,u1),a[q][k].pr); }
        }
    }
    uint8_t y[2][4][LN]; for(int q=0;q<2;q++) for(int i=0;i<4;i++) STORE(y[q][i],hp[q][i]);
    for(int n=0;n<LN;n++){ int u=0,v=0; for(int i=0;i<4;i++){ u+=y[0][i][n]; v+=y[1][i][n]; } score[n]=(uint8_t)(u>v?2:u==v); }
}
void think_v(const tab_t *t, const state_t *s, const joint_t *A, const joint_t *B, uint32_t runs, uint32_t seed, uint32_t *sum){
    vt T; for(int q=0;q<2;q++){ uint8_t b[16]; T.dmg[q]=T64(t->dmg[q]); T.acc[q]=T16(t->acc[q]);
        #define SMALL(f,src,e) for(int i=0;i<16;i++) b[i]=(uint8_t)(e); T.f[q]=T16(b);
        SMALL(heal,heal,t->heal[q][i&3]) SMALL(spread,spread,t->spread[q][i&3]?255:0) SMALL(maxhp,maxhp,t->maxhp[q][i&3]) SMALL(rank,rank,t->rank[q][i&3]) }
    uint8_t f[4][LN], sc[LN]; uint32_t sd[LN], *to[LN]; int n=0;                   // lanes are filled across cells, so few runs per cell waste nothing
    for(int i=0;i<A->n;i++) for(int j=0;j<B->n;j++){ uint32_t *p=&sum[i*NJ+j]; *p=0;
        for(uint32_t r=0;r<runs;r++){ f[0][n]=A->a[i][0]; f[1][n]=A->a[i][1]; f[2][n]=B->a[j][0]; f[3][n]=B->a[j][1]; sd[n]=seed+r*0x9E3779B9u; to[n]=p; if(++n==LN){ kernel(&T,s,f,sd,sc); for(int k=0;k<LN;k++) *to[k]+=sc[k]; n=0; } } }
    if(n){ for(int k=n;k<LN;k++){ for(int x=0;x<4;x++) f[x][k]=f[x][0]; sd[k]=sd[0]; } kernel(&T,s,f,sd,sc); for(int k=0;k<n;k++) *to[k]+=sc[k]; }
}
