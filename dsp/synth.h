/* SPDX-License-Identifier: MIT
 * A small synthesizer: wavetable and FM voices with their own filters, struck bars and bells, ensemble / rotary / tape, reverb. */
#ifndef MU_SYNTH_H
#define MU_SYNTH_H
#include "mu_core.h"
#define SY_V 8
enum { MV_ENS, MV_ROTOR, MV_TAPE, MV_TREM };        /* what the motion stage does */
#define BARS 200                                    /* w1 = BARS + n: struck bar number n instead of a wave */
typedef struct {
    uint8_t w1, w2, uni; float r1, r2, mix2, det;   /* waves, copies of the first; pitch ratios; share of the second; cents between copies */
    float att, dec, sus, rel;                       /* s; dec 0 = holds while the string rings */
    float cut, env, res;                            /* filter: Hz, octaves of sweep, resonance 0..1 */
    float fm, fmd;                                  /* depth of the second wave bending the first, s until it is gone */
    float vib, vibc, air;                           /* Hz, cents, breath */
    short f[3]; float g[3];                         /* body resonances: Hz and gain, shared by all notes */
    float ens, rev;
} Patch;
typedef struct { float f, tgt, vel, env, fe, dc, sm, s1, s2, g, k, a1, a2, a3, vph, age, pe[4], up, dn; int own; uint32_t ph[7], p2, inc[7], inc2; int id, gate, stage, lv, lv2, on; const Patch *p; } SVoice;
typedef struct {
    SVoice v[SY_V]; Biquad b[3]; Delay mod, in[3], l[8]; Lfo wl[2]; float ph1, ph2, tap[3], dtap[3], trem, dtrem, fa1, fa2, fa3, fk, fs1, fs2, dm, dmv, rot, horn, lo, lo2, gn[8], d[8], cd, norm, dc, noi, bright, attk, ring, vibk, envk, drive, motion, rev, tail, tilt;
    const Patch *p; int mv; float glide, dly;
} Synth;
Synth *sy_new(int reverb);
void sy_patch(Synth *s, const Patch *p, int motion);
SVoice *sy_on(Synth *s, int id, float f, float vel);          /* start or strike again */
void sy_off(Synth *s, int id);
SVoice *sy_get(Synth *s, int id);
void sy_ctl(Synth *s);                                        /* every CTL samples */
float sy_tick(Synth *s, float into_reverb);
#endif
