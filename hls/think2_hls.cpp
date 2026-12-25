#include "think2_hls.h"
// Two-against-two: the eight rounds of a simulated battle are laid out one after another in hardware, so every lane starts
// a new battle on every clock. Same rules as turn2 / policy in src/, step by step. All state is kept in wide words, never in arrays.
typedef ap_uint<8> u8; typedef ap_uint<2> u2; typedef ap_uint<1> u1; typedef ap_uint<4> u4; typedef ap_uint<6> u6; typedef ap_uint<32> u32;
struct st_t { ap_uint<64> hp; ap_uint<8> act; u4 prot; };                    // monster x = side*4+i, slot x = side*2+k
struct tb_t { ap_uint<64> maxhp; ap_uint<64> heal; ap_uint<24> rank; u8 spread; };
// Every lookup in every round of every lane has its own small LUT memory.
static u8 dmgT[LANES][TURNS][2][8][64], accT[LANES][TURNS][2][2][16];
static u32 xs(u32 x){
#pragma HLS INLINE
    x^=x<<13; x^=x>>17; x^=x<<5; return x; }
static u32 mix(u32 x){
#pragma HLS INLINE
    x^=x>>16; x+=x<<3; x^=x>>11; x+=x<<15; x^=x>>7; return x==0?u32(1):x; }
static u8 hp4(ap_uint<32> h, u2 i){                                          // health of monster i of one side
#pragma HLS INLINE
    return i==0?u8(h(7,0)):i==1?u8(h(15,8)):i==2?u8(h(23,16)):u8(h(31,24)); }
static ap_uint<3> rank8(ap_uint<24> r, ap_uint<3> i){                        // plain 8-way choice; a variable shift would cost ten times as much
#pragma HLS INLINE
    ap_uint<12> h= i[2]?r(23,12):r(11,0); ap_uint<6> q= i[1]?h(11,6):h(5,0); return i[0]?q(5,3):q(2,0); }
static u8 put8(u8 old, u2 y, u2 i, u8 a, u2 j, u8 b){                        // byte y of one side after monsters i and j got new health
#pragma HLS INLINE
    return i==y?a:j==y?b:old; }
static u2 bench0(u2 a, u2 b){                                                // the two monsters that are not active, smaller one first
#pragma HLS INLINE
    return (a!=0&&b!=0)?u2(0):(a!=1&&b!=1)?u2(1):u2(2); }
static u8 byte4(u32 w, int x){                                               // x is a constant after unrolling
#pragma HLS INLINE
    return x==0?u8(w(7,0)):x==1?u8(w(15,8)):x==2?u8(w(23,16)):u8(w(31,24)); }
static u2 bench1(u2 a, u2 b){
#pragma HLS INLINE
    return (a!=3&&b!=3)?u2(3):(a!=2&&b!=2)?u2(2):u2(1); }
static u8 strike(u8 v, u8 roll){
#pragma HLS INLINE
    ap_uint<16> x=v*u8(224+2*roll(3,0)); ap_uint<9> y=x(15,8); if(roll(7,4)==0) y+=y>>1; return y[8]?u8(255):u8(y); }
static st_t round_hw(int l, int z, const tb_t &t, st_t s, bool opening, ap_uint<16> code, u32 p, u32 r, u32 h, u32 d){
#pragma HLS INLINE
    ap_uint<32> hp[2]={s.hp(31,0),s.hp(63,32)}; u2 ac[4], b0[2], b1[2], m[4]; bool live[4], sw[4], pr[4], on[4]; u1 to[4], tg[4];
#pragma HLS ARRAY_PARTITION variable=hp complete
#pragma HLS ARRAY_PARTITION variable=ac complete
#pragma HLS ARRAY_PARTITION variable=b0 complete
#pragma HLS ARRAY_PARTITION variable=b1 complete
#pragma HLS ARRAY_PARTITION variable=m complete
#pragma HLS ARRAY_PARTITION variable=live complete
#pragma HLS ARRAY_PARTITION variable=sw complete
#pragma HLS ARRAY_PARTITION variable=pr complete
#pragma HLS ARRAY_PARTITION variable=on complete
#pragma HLS ARRAY_PARTITION variable=to complete
#pragma HLS ARRAY_PARTITION variable=tg complete
    for(int x=0;x<4;x++){
#pragma HLS UNROLL
        ac[x]=s.act(2*x+1,2*x); live[x]=hp4(hp[x>>1],ac[x])!=0; }
    for(int q=0;q<2;q++){
#pragma HLS UNROLL
        b0[q]=bench0(ac[2*q],ac[2*q+1]); b1[q]=bench1(ac[2*q],ac[2*q+1]); }
    // 1. what everybody does
    for(int x=0;x<4;x++){
#pragma HLS UNROLL
        int q=x>>1, k=x&1, f=2*(1-q);
        if(opening){ u4 c=code(4*x+3,4*x); m[x]= c==6?u2(3):u2(c(2,1)); tg[x]= c<6?u1(c[0]):u1(0); sw[x]=c>7; to[x]=c[0]; pr[x]= c==7&&live[x]; on[x]= c<7; }
        else {
            u8 a=byte4(p,x), e=byte4(r,x); u4 rare=e(3,0); to[x]=e[4]; bool ok=hp4(hp[q],to[x]?b1[q]:b0[q])!=0;
            bool w= rare==0 && live[x] && ok; if(k==1 && sw[2*q] && to[2*q]==to[x]) w=false; sw[x]=w; pr[x]= rare==1 && live[x] && !s.prot[x];
            u2 m1=a(1,0), m2=a(4,3); u1 k1=a[2], k2=a[5]; bool l0=live[f], l1=live[f+1], one1=(k1==0&&!l0)||(k1==1&&l1), one2=(k2==0&&!l0)||(k2==1&&l1);
            u6 row=(ac[x],u4(0)); u8 v1=dmgT[l][z][q][k*2][row|u6((m1,one1?ac[f+1]:ac[f]))], v2=dmgT[l][z][q][k*2+1][row|u6((m2,one2?ac[f+1]:ac[f]))];
            ap_uint<9> w1=v1, w2=v2; if(m1==3) w1+=v1>>1; if(m2==3) w2+=v2>>1; if(w1[8]) w1=255; if(w2[8]) w2=255;
            bool u=w2>w1; m[x]=u?m2:m1; tg[x]=u?k2:k1; on[x]= !sw[x] && !pr[x]; } }
    // 2. switches happen first
    for(int x=0;x<4;x++){
#pragma HLS UNROLL
        if(sw[x]) ac[x]= to[x]?b1[x>>1]:b0[x>>1]; }
    // 3. what every attack would do to either opponent, and in which order they come
    u8 H[4], M[4], d0[4], d1[4], he[4]; bool sp[4], hl[4]; ap_uint<3> rk[4]; u2 pos[4];
#pragma HLS ARRAY_PARTITION variable=H complete
#pragma HLS ARRAY_PARTITION variable=M complete
#pragma HLS ARRAY_PARTITION variable=d0 complete
#pragma HLS ARRAY_PARTITION variable=d1 complete
#pragma HLS ARRAY_PARTITION variable=he complete
#pragma HLS ARRAY_PARTITION variable=sp complete
#pragma HLS ARRAY_PARTITION variable=hl complete
#pragma HLS ARRAY_PARTITION variable=rk complete
#pragma HLS ARRAY_PARTITION variable=pos complete
    for(int x=0;x<4;x++){
#pragma HLS UNROLL
        int q=x>>1, k=x&1, f=2*(1-q); u2 i=ac[x]; ap_uint<3> mo=(u1(q),i); H[x]=hp4(hp[q],i); M[x]=hp4(q?t.maxhp(63,32):t.maxhp(31,0),i); he[x]=hp4(q?t.heal(63,32):t.heal(31,0),i);
        rk[x]=rank8(t.rank,mo); bool isp=t.spread[mo]; sp[x]= m[x]==3 && isp; hl[x]= m[x]==3 && !isp;
        u8 roll=byte4(d,x), ha=byte4(h,x); bool hit= ha<accT[l][z][q][k][u4((i,m[x]))]; u6 row=(i,m[x],u2(0));
        u8 a=strike(dmgT[l][z][q][4+k*2][row|u6(ac[f])],roll), b=strike(dmgT[l][z][q][5+k*2][row|u6(ac[f+1])],roll); d0[x]= hit&&!pr[f]?a:u8(0); d1[x]= hit&&!pr[f+1]?b:u8(0); }
    for(int x=0;x<4;x++){
#pragma HLS UNROLL
        u2 c=0; for(int y=0;y<4;y++){
#pragma HLS UNROLL
            if(y!=x && rk[y]<rk[x]) c++; }
        pos[x]=c; }
    // 4. the four act one after another
    for(int o=0;o<4;o++){
#pragma HLS UNROLL
        u2 w= pos[0]==o?u2(0):pos[1]==o?u2(1):pos[2]==o?u2(2):u2(3); bool q=w[1]; u8 me=H[w], F0=q?H[0]:H[2], F1=q?H[1]:H[3], a=d0[w], b=d1[w]; bool go= on[w] && me!=0, g0=F0!=0, g1=F1!=0, two=sp[w], cure=hl[w]; u1 g=tg[w];
        bool t0= go&&!cure&&(two||(g==0?g0:(!g1&&g0))), t1= go&&!cure&&(two||(g==1?g1:(!g0&&g1)));
        u8 n0= !t0?F0:F0>a?u8(F0-a):u8(0), n1= !t1?F1:F1>b?u8(F1-b):u8(0); ap_uint<9> y=me+he[w]; u8 best= y>M[w]?M[w]:u8(y);
        for(int x=0;x<4;x++){
#pragma HLS UNROLL
            if((x>>1)!=int(q)) H[x]=(x&1)?n1:n0; else if(x==int(w) && go && cure) H[x]=best; } }
    // 5. write back, then the bench fills empty places
    ap_uint<32> ng[2]; u4 na[2]; u2 np[2];
#pragma HLS ARRAY_PARTITION variable=ng complete
#pragma HLS ARRAY_PARTITION variable=na complete
#pragma HLS ARRAY_PARTITION variable=np complete
    for(int q=0;q<2;q++){
#pragma HLS UNROLL
        u2 i=ac[2*q], j=ac[2*q+1]; u8 A=H[2*q], B=H[2*q+1]; const ap_uint<32> old=hp[q];
        const u8 y0=put8(old(7,0),0,i,A,j,B), y1=put8(old(15,8),1,i,A,j,B), y2=put8(old(23,16),2,i,A,j,B), y3=put8(old(31,24),3,i,A,j,B); const ap_uint<32> g=(y3,y2,y1,y0);     // joined byte by byte: writing into a range became shifters and masks
        u2 a0=bench0(i,j), a1=bench1(i,j); bool dead=H[2*q]==0, u0=dead&&hp4(g,a0)!=0, u1_=dead&&!u0&&hp4(g,a1)!=0; if(u0) i=a0; else if(u1_) i=a1;
        u2 c0=bench0(i,j), c1=bench1(i,j); bool dea2=H[2*q+1]==0, v0=dea2&&hp4(g,c0)!=0, v1=dea2&&!v0&&hp4(g,c1)!=0; if(v0) j=c0; else if(v1) j=c1;
        ng[q]=g; na[q]=(j,i); np[q]=(u1(pr[2*q+1]&&!v0&&!v1),u1(pr[2*q]&&!u0&&!u1_)); }
    st_t n; n.hp=(ng[1],ng[0]); n.act=(na[1],na[0]); n.prot=(np[1],np[0]); return n;
}
static u2 battle(int l, const tb_t &t, st_t s, ap_uint<16> code, u32 x){
#pragma HLS INLINE
    x=mix(x);
    for(int k=0;k<TURNS;k++){
#pragma HLS UNROLL
        u32 p=xs(x), r=xs(p), h=xs(r), d=xs(h); x=d; s=round_hw(l,k,t,s,k==0,code,p,r,h,d); }
    ap_uint<10> a=ap_uint<10>(s.hp(7,0))+s.hp(15,8)+s.hp(23,16)+s.hp(31,24), b=ap_uint<10>(s.hp(39,32))+s.hp(47,40)+s.hp(55,48)+s.hp(63,56);
    return a>b?2:a==b?1:0;
}
void think2_hls(const ap_uint<32> cfg[CFGW], ap_uint<7> nA, ap_uint<7> nB, ap_uint<14> steps, ap_uint<32> seed, ap_uint<32> sum[SUMW]){
#pragma HLS INTERFACE s_axilite port=cfg bundle=CTRL
#pragma HLS INTERFACE s_axilite port=nA bundle=CTRL
#pragma HLS INTERFACE s_axilite port=nB bundle=CTRL
#pragma HLS INTERFACE s_axilite port=steps bundle=CTRL
#pragma HLS INTERFACE s_axilite port=seed bundle=CTRL
#pragma HLS INTERFACE s_axilite port=sum bundle=CTRL
#pragma HLS INTERFACE s_axilite port=return bundle=CTRL
#pragma HLS ARRAY_PARTITION variable=dmgT complete dim=1
#pragma HLS ARRAY_PARTITION variable=dmgT complete dim=2
#pragma HLS ARRAY_PARTITION variable=dmgT complete dim=3
#pragma HLS ARRAY_PARTITION variable=dmgT complete dim=4
#pragma HLS RESOURCE variable=dmgT core=RAM_S2P_LUTRAM
#pragma HLS ARRAY_PARTITION variable=accT complete dim=1
#pragma HLS ARRAY_PARTITION variable=accT complete dim=2
#pragma HLS ARRAY_PARTITION variable=accT complete dim=3
#pragma HLS ARRAY_PARTITION variable=accT complete dim=4
#pragma HLS RESOURCE variable=accT core=RAM_S2P_LUTRAM
    static u8 la[128], lb[128];
#pragma HLS RESOURCE variable=la core=RAM_S2P_LUTRAM
#pragma HLS RESOURCE variable=lb core=RAM_S2P_LUTRAM
    tb_t t; st_t s;
    load: for(int i=0;i<4*CFGW;i++){
#pragma HLS PIPELINE II=2
        u32 w=cfg[i>>2]; u8 v=w>>(8*(i&3)); ap_uint<9> c=i;
        for(int l=0;l<LANES;l++){
#pragma HLS UNROLL
            for(int k=0;k<TURNS;k++){
#pragma HLS UNROLL
                for(int q=0;q<2;q++){
#pragma HLS UNROLL
                    for(int y=0;y<8;y++){
#pragma HLS UNROLL
                        if(c<128 && int(c[6])==q) dmgT[l][k][q][y][c(5,0)]=v; }
                    for(int y=0;y<2;y++){
#pragma HLS UNROLL
                        if(c>=128 && c<160 && int(c[4])==q) accT[l][k][q][y][c(3,0)]=v; } } } }
        ap_uint<3> e=c(2,0);
        if(c>=160 && c<168) t.heal(8*e+7,8*e)=v;
        if(c>=168 && c<176) t.spread[e]=v[0];
        if(c>=176 && c<184) t.maxhp(8*e+7,8*e)=v;
        if(c>=184 && c<192) t.rank(3*e+2,3*e)=v(2,0);
        if(c>=192 && c<200) s.hp(8*e+7,8*e)=v;
        if(c>=200 && c<204) s.act(2*e(1,0)+1,2*e(1,0))=v(1,0);
        if(c>=204 && c<208) s.prot[e(1,0)]=v[0];
        if(c>=208 && c<306) la[c-208]=v;
        if(c>=306 && c<404) lb[c-306]=v; }
    ap_uint<28> total=ap_uint<14>(nA*nB)*steps; ap_uint<7> a=0, b=0; ap_uint<14> n=0, at=0; u32 x=seed; ap_uint<16> acc=0, low=0; bool odd=false;
    run: for(ap_uint<28> i=0;i<total;i++){
#pragma HLS PIPELINE II=1
#pragma HLS LOOP_TRIPCOUNT min=9604 max=9604
        ap_uint<16> code=(lb[b],la[a]); ap_uint<6> got=0;
        lanes: for(int l=0;l<LANES;l++){
#pragma HLS UNROLL
            got+=battle(l,t,s,code,x+u32(l*0x9E3779B9u)); }
        bool last= n==steps-1, eb= b==nB-1, end= last&&eb&&a==nA-1; ap_uint<16> now=(n==0?ap_uint<16>(0):acc)+got; acc=now;
        if(last){ if(odd||end) sum[at]= odd?u32((now,low)):u32(now); if(odd) at++; low=now; odd=!odd; n=0; x=seed; if(eb){ b=0; a++; } else b++; }
        else { n++; x+=u32(LANES*0x9E3779B9u); }
    }
}
