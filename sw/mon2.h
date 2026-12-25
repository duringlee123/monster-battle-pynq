// Two-against-two monster battle: rules shared by every version. Only small unsigned integers.
#ifndef MON2_H
#define MON2_H
#include <stdint.h>
#ifndef TURNS
#define TURNS 8              // rounds every simulated battle looks ahead
#endif
#ifndef CAND
#define CAND 2               // simulated players take the best of this many random attacks (2 or 4)
#endif
#ifndef KO
#define KO 0                 // 1 = they see when an attack would finish its target
#endif
#ifndef SCALE
#define SCALE 75             // damage in percent of the 1-against-1 game
#endif
#define NSPEC 6
#define NJ 98                // most joint actions one side can have in a round
// Actions of one monster: 0..5 = move (a>>1) at foe slot (a&1), 6 = special (hits both foes, or heals itself),
// 7 = protect (not twice in a row; also "nothing" for an empty slot), 8 / 9 = switch to the first / second monster on the bench
typedef struct {
    uint8_t dmg[2][64];      // attacker*16 + move*4 + defender
    uint8_t acc[2][16];      // attacker*4 + move; hit if random byte < acc
    uint8_t heal[2][4], spread[2][4], maxhp[2][4], rank[2][4];   // rank: 0 = fastest of all eight
} tab_t;
typedef struct { uint8_t hp[2][4], act[2][2], prot[2][2]; } state_t;     // prot = protected itself in the last round
typedef struct { uint8_t n, who[8], did[8], target[8], hit[8], crit[8], dmg[8]; } event_t;       // for the window; who = side*2+slot
typedef struct { int n; uint8_t a[NJ][2]; } joint_t;
static inline uint32_t xs(uint32_t x){ x^=x<<13; x^=x>>17; x^=x<<5; return x; }
static inline uint32_t seed_of(uint32_t seed, uint32_t n){ uint32_t x=seed+n*0x9E3779B9u; x^=x>>16; x+=x<<3; x^=x>>11; x+=x<<15; x^=x>>7; return x?x:1u; }
void make_tables(tab_t *t, const uint8_t team[2][4], int round);       // every 10 rounds all damage grows by half and healing is halved, so that no battle drags on
void start_state(const tab_t *t, state_t *s);
int  legal(const state_t *s, int side, int slot, int a);
void joints(const state_t *s, int side, joint_t *j);
void turn2(const tab_t *t, state_t *s, const uint8_t a[2][2], uint32_t racc, uint32_t rdmg, event_t *ev);
int  over(const state_t *s);                                           // 1 = side 0 won, 2 = side 1 won
// sum[i*NJ+j] = points of side 0 (2 win, 1 even, 0 behind) over runs simulated battles that open with joint i against joint j
void think_c(const tab_t *t, const state_t *s, const joint_t *A, const joint_t *B, uint32_t runs, uint32_t seed, uint32_t *sum);
void think_v(const tab_t *t, const state_t *s, const joint_t *A, const joint_t *B, uint32_t runs, uint32_t seed, uint32_t *sum);
int  choose(const uint32_t *sum, int nA, int nB, int side, uint32_t rnd, float *mix);
#endif
