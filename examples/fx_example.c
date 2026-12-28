/* SPDX-License-Identifier: MIT
 * A complete small effect to start from: an echo that wobbles. docs/MAKE-YOUR-OWN.md shows how to put it in the pedal.
 * Knobs: A repeats, B mix (done by the engine), C time, D tone, E wobble. */
#include "mu_core.h"

/* Everything the effect remembers. No other static variables: the plugin may run several copies at once. */
struct Example { Delay echo; Lfo wobble; float time, goal, fb, tone, lp, depth; };
FITS(Example);
#define X STATE(Example, SL_WOW)            /* the slot of the effect this one replaces */

static void init(void) {                    /* runs when the effect is selected; the memory from mu_alloc is already silent */
    X = (struct Example){0};
    dl_init(&X.echo, 40000);                /* 0.9 s; one sample is 4 bytes, and 73728 samples are free in all */
}
static void ctl(const float *k) {           /* every 16 samples: slow things, knobs 0..1 already smoothed */
    X.goal = expmap(k[2], 2000, 4.2f);      /* 45 ms to 0.83 s */
    X.time = X.time ? X.time + 0.01f * (X.goal - X.time) : X.goal;
    X.fb = 0.9f * k[0]; X.tone = pole(expmap(k[3], 500, 4.5f)); X.depth = 200 * k[4];
    lfo_rand(&X.wobble, 1.5f);
}
static float tick(float x) {                /* every sample: return the effect only, the engine adds the dry sound */
    float y = dl_cub(&X.echo, X.time + 210 + X.depth * lfo_tick(&X.wobble));
    y = lp1(&X.lp, y, X.tone);
    dl_push(&X.echo, sat(x + X.fb * y));
    return y;
}
const Effect fx_example = { init, ctl, tick, 0, 0, 0, 0 };
