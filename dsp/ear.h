/* SPDX-License-Identifier: MIT
 * The ear: which notes is the guitar playing? Works on chords. Shared by the firmwares that answer with other instruments. */
#ifndef MU_EAR_H
#define MU_EAR_H
#include "mu_core.h"
#define EAR_B 96                    /* filters */
#define EAR_V 6                     /* notes at once, one per string */
#define EAR_HOP 128                 /* samples between two decisions: 2.9 ms */
typedef struct { float f, amp, sal; int on, age, miss, fresh; } Note; /* Hz; loudness now; how sure; sounding; ticks since start; fresh = 1 on the tick it starts or is struck again */
typedef struct {
    float x[32], h1[16], h2[16]; int xp, sub, hop, tick, k1, k2;
    float pr[EAR_B], pi[EAR_B], g[EAR_B], b[EAR_B], fc[EAR_B], ar[EAR_B], ai[EAR_B], br[EAR_B], bi[EAR_B], am[EAR_B], fi[EAR_B], up[EAR_B];
    Note n[EAR_V]; float ref, gain, fast, slow, loud; int strike, quiet;   /* strike = ticks since the last pick attack */
    struct { float f; int k; } cand[EAR_V];
} Ear;
Ear *ear_new(void);
int ear_tick(Ear *e, float x);      /* every sample; 1 when the notes were just updated */
#endif
