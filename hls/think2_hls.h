#ifndef THINK2_HLS_H
#define THINK2_HLS_H
#include <ap_int.h>
#ifndef LANES
#define LANES 2              // battles started per clock
#endif
#ifndef TURNS
#define TURNS 8
#endif
#define CFGW 101             // 208 bytes tab_t + state_t, then 98 + 98 bytes: joint actions of side 0 and side 1 (first monster in the low half)
#define SUMW 4802            // two 16-bit sums per word, cells in the order i*nB+j
void think2_hls(const ap_uint<32> cfg[CFGW], ap_uint<7> nA, ap_uint<7> nB, ap_uint<14> steps, ap_uint<32> seed, ap_uint<32> sum[SUMW]);
#endif
