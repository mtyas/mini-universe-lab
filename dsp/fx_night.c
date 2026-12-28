/* SPDX-License-Identifier: MIT
 * Night Shift: a band that listens. It finds your tempo and your chord, then drums, bass and keys play along.
 * A energy (how busy, fills)  B mix  C tempo (far left: follow the guitar)  D band (drums .. + bass .. + keys)  E groove, four per style */
#include "ear.h"
#include "synth.h"
#include "waves.h"
enum { N_ROCK, N_FUNK, N_JAZZ, N_HOP, N_HOUSE, N_ELECTRO, N_LATIN, N_DUB, N_DREAM };
/* ---------- drums, all synthesized ---------- */
enum { D_KICK, D_SNARE, D_HAT, D_OPEN, D_CLAP, D_RIM, D_PERC, D_TOM, D_CRASH, D_N };
typedef struct { float hz, sweep, st, dec, tone, noise, nd, nhz, q, metal, click, drive; } Drum; /* pitch, octaves it falls from, s; s; levels; noise: s, Hz (minus = highpass) ... */
static const Drum kit[6][D_N] = {
  /* studio */ { { 52, 1.9f, .028f, .20f, 1, .10f, .02f, 2600, .7f, 0, .5f, .5f }, { 186, .5f, .02f, .11f, .5f, .75f, .15f, 2300, .45f, 0, .3f, .4f }, { 0, 0, 1, .1f, 0, .5f, .045f, -7600, .7f, .5f, 0, 0 }, { 0, 0, 1, .1f, 0, .5f, .30f, -7000, .7f, .5f, 0, 0 }, { 0, 0, 1, .1f, 0, .9f, .13f, 1300, .9f, 0, 0, .3f }, { 410, .2f, .01f, .035f, .7f, .3f, .02f, 2400, 1, 0, .6f, 0 }, { 0, 0, 1, .1f, 0, .5f, .05f, 5600, 1, 0, 0, 0 }, { 118, .6f, .05f, .26f, 1, .12f, .05f, 1500, .7f, 0, .3f, .2f }, { 0, 0, 1, .1f, 0, .5f, 1.3f, -5200, .6f, .6f, 0, 0 } },
  /* brushes */ { { 58, 1.0f, .03f, .17f, .7f, .06f, .02f, 900, .7f, 0, .15f, 0 }, { 200, .2f, .02f, .06f, .10f, .55f, .19f, 3100, .35f, 0, 0, 0 }, { 0, 0, 1, .1f, 0, .22f, .03f, -8200, .7f, .22f, 0, 0 }, { 0, 0, 1, .1f, 0, .20f, .75f, -5600, 1.3f, .55f, .25f, 0 }, { 0, 0, 1, .1f, 0, .5f, .2f, 3000, .5f, 0, 0, 0 }, { 480, .1f, .01f, .03f, .6f, .2f, .015f, 2200, 1, 0, .5f, 0 }, { 0, 0, 1, .1f, 0, .35f, .12f, 4200, .5f, 0, 0, 0 }, { 104, .3f, .04f, .3f, .8f, .1f, .06f, 1200, .7f, 0, .1f, 0 }, { 0, 0, 1, .1f, 0, .28f, 1.7f, -4600, .8f, .5f, 0, 0 } },
  /* 808 */ { { 46, 1.5f, .022f, .62f, 1, .02f, .01f, 2000, .7f, 0, .35f, .35f }, { 176, .25f, .02f, .12f, .65f, .55f, .13f, 3400, .4f, 0, .2f, .1f }, { 0, 0, 1, .1f, 0, .08f, .040f, -8000, .8f, .8f, 0, 0 }, { 0, 0, 1, .1f, 0, .08f, .34f, -7600, .8f, .8f, 0, 0 }, { 0, 0, 1, .1f, 0, 1, .15f, 1150, 1.2f, 0, 0, .1f }, { 1700, 0, .01f, .025f, .8f, 0, .01f, 2000, 1, 0, .3f, 0 }, { 560, 0, .01f, .16f, .55f, .05f, .05f, 2600, 1, .35f, 0, 0 }, { 82, .5f, .06f, .42f, 1, .04f, .03f, 900, .7f, 0, .1f, .1f }, { 0, 0, 1, .1f, 0, .25f, 1.4f, -6200, .7f, .7f, 0, 0 } },
  /* club */ { { 50, 2.6f, .026f, .27f, 1, .15f, .008f, 4200, .7f, 0, .7f, .9f }, { 192, .7f, .02f, .10f, .5f, .8f, .17f, 2700, .4f, 0, .3f, .5f }, { 0, 0, 1, .1f, 0, .4f, .038f, -8400, .8f, .6f, 0, .1f }, { 0, 0, 1, .1f, 0, .45f, .19f, -7800, .8f, .6f, 0, .1f }, { 0, 0, 1, .1f, 0, 1.1f, .20f, 1350, .8f, 0, 0, .5f }, { 820, .3f, .01f, .03f, .7f, .2f, .015f, 3000, 1, 0, .6f, .2f }, { 0, 0, 1, .1f, 0, .5f, .06f, 6400, .9f, 0, 0, 0 }, { 96, 1, .06f, .24f, 1, .1f, .03f, 1500, .7f, 0, .3f, .5f }, { 0, 0, 1, .1f, 0, .6f, 1.6f, -5000, .6f, .5f, 0, 0 } },
  /* dusty */ { { 56, 1.5f, .032f, .17f, 1, .10f, .03f, 1100, .7f, 0, .3f, 1.3f }, { 168, .4f, .025f, .09f, .5f, .8f, .12f, 1700, .55f, 0, .3f, 1.2f }, { 0, 0, 1, .1f, 0, .5f, .036f, -5200, .8f, .25f, 0, .4f }, { 0, 0, 1, .1f, 0, .5f, .20f, -4800, .8f, .25f, 0, .4f }, { 0, 0, 1, .1f, 0, .9f, .10f, 1100, .9f, 0, 0, .8f }, { 360, .2f, .012f, .03f, .7f, .3f, .02f, 1500, 1, 0, .4f, .5f }, { 0, 0, 1, .1f, 0, .4f, .05f, 3900, 1, 0, 0, .3f }, { 104, .7f, .05f, .2f, 1, .15f, .04f, 900, .7f, 0, .2f, .8f }, { 0, 0, 1, .1f, 0, .5f, .9f, -3800, .6f, .3f, 0, .3f } },
  /* street: congas, shaker, clave, timbale */ { { 60, 1.2f, .03f, .20f, 1, .05f, .02f, 1500, .7f, 0, .3f, .2f }, { 330, .15f, .02f, .15f, .7f, .35f, .10f, 3300, .6f, .1f, .4f, .1f }, { 0, 0, 1, .1f, 0, .6f, .042f, 6200, .9f, 0, 0, 0 }, { 0, 0, 1, .1f, 0, .55f, .10f, 5400, .8f, 0, 0, 0 }, { 0, 0, 1, .1f, 0, .8f, .10f, 1500, 1, 0, 0, 0 }, { 2350, 0, .01f, .045f, .9f, 0, .01f, 2500, 1, 0, .1f, 0 }, { 290, .22f, .012f, .11f, 1, .12f, .02f, 1900, .8f, 0, .5f, .1f }, { 188, .2f, .02f, .20f, 1, .06f, .02f, 1200, .8f, 0, .3f, .1f }, { 0, 0, 1, .1f, 0, .35f, 1.2f, -5600, .7f, .5f, 0, 0 } } };
/* ---------- grooves ----------
 * X loud, x normal, g ghost (only with enough energy), o open. Bass: R root, r soft, 5 fifth, 8 octave, 7 flat seventh, n below the root. Keys: X long, x short. */
enum { L_KICK, L_SNARE, L_HAT, L_PERC, L_BASS, L_KEYS, L_N };
typedef struct { const char *l[L_N]; } Groove;
static const Groove groove[9][4] = {
 { {{ "X.....x.X.......", "....X.......X..g", "x.x.x.x.x.x.x.x.", "................", "R.r.r.r.R.r.r.5.", "X.......X......." }}, {{ "X..x..x...x.....", "....X..g.g..X...", "xgxgxgxgxgxgxgxo", "................", "R..R..r...R...n.", "X.....x...X....." }},
   {{ "X.......X.X.....", "....X.......X...", "X...x...X...x...", "........x.......", "R.......R.r.5...", "X..............." }}, {{ "X.x.X.x.X.x.X.x.", "..X...X...X...X.", "x.x.x.x.x.x.x.x.", "................", "RrRrRrRr5r5r8r8r", "X...x...X...x..." }} },
 { {{ "X..X..x...x..X..", "....X..g.g..X..g", "xgxxxgxxxgxxxgox", "................", "R..R..8...r7.8.n", "..x...x...x..x.." }}, {{ "X.x...x...X..x..", "....X..x.g..X.g.", "x.x.x.xox.x.x.x.", "...x......x.....", "R.r...8.7.5.R..n", "....x..x....x..x" }},
   {{ "X......xX.x.....", "....X..g....X.gg", "xxxxxxxxxxxxxxox", "..x...x...x...x.", "R...8..R..5.7.8.", ".x..x..x..x..x.." }}, {{ "X..x....x.X..x..", "g..gX.g..g.gX..g", "x.xxx.xxx.xxx.xo", "................", "R.R..8.r.R.n5.7.", "x.....x.....x..." }} },
 { /* two bars of swung eighths */
   {{ "g...g...g...g...", "...g....g....g..", "..x...x...x...x.", "o.xoo.xoo.xoo.xo", "R.5.8.5.R.7.5.n.", "...x...X..x....." }}, {{ "x.....g...x.....", "..x...x...x..gx.", "..x...x...x...x.", "o.oxo.oxo.oxo.ox", "R...5...R...5...", "X.......X......." }},
   {{ "X..g..x..g..x...", "...x..g..x..g...", "..x...x...x...x.", "o.xoo.xoo.xoo.xo", "R.r.5.7.8.7.5.n.", "..x..x....x..x.." }}, {{ "x.......x.......", "....x.......x...", "....x.......x...", "o...o...o...o...", "R...........5...", "X..............." }} },
 { {{ "X..x......x..x..", "....X.......X...", "x.x.x.x.x.x.xgx.", "................", "R..r......R..8..", "X.......x......." }}, {{ "X......xx.x.....", "....X..g....X..g", "x.xxx.x.x.xxx.x.", "..........x.....", "R......rR...7...", "X.....X........." }},
   {{ "X.x.......x...x.", "....X.......X.g.", "x.x.x.xgx.x.x.xo", "......x.......x.", "R.8.......R.5.7.", "..X.......X....." }}, {{ "X.........X.....", "........X.......", "x...x...x.x.x...", "...............x", "R.........8.....", "X..............." }} },
 { {{ "X...X...X...X...", "....x.......x...", "..o...o...o...o.", "x.x.x.x.x.x.x.xx", "..R...R...R...8.", "..x..x..x..x..x." }}, {{ "X...X...X...X..x", "............x...", "x.oxx.oxx.oxx.ox", "...x..x...x..x..", "R.R8R.R8R.R87.R8", "X..X..X..X..X.X." }},
   {{ "X...X...X...X...", "....X.......X...", "gxoxgxoxgxoxgxox", ".x....x..x....x.", "RrrRrrRrrRrrR8rn", "X..............." }}, {{ "X..x..X...X.x...", "....X..x....X...", "x.o.x.o.x.o.x.o.", "..x...x..x....x.", "R..R..8..R..8.7.", "...x..x....x..x." }} },
 { {{ "X.....X...X.....", "....X.......X...", "x.x.x.x.x.xxx.x.", "x..x..x...x.x...", "R.....R...8.....", "X.......X......." }}, {{ "X..X..X...X..X..", "....X.......X..g", "xxxxxxxxxxxxxxxx", "....x..x....x..x", "R..R..8...R..5..", "x..x..x..x..x.x." }},
   {{ "X.........X.....", "........X.......", "x.xxx.xxx.xxxxxx", "................", "R.........R...n.", "X..............." }}, {{ "X.x...X.X.x...X.", "....X..X....X...", "x.x.x.x.x.x.x.xo", "x.x..x.x.x..x.x.", "R.R.8.R.R.R.8.7.", "..X...X...X...X." }} },
 { {{ "X.....x.X.....x.", "...x..x....x..x.", "xgxxxgxxxgxxxgxx", "..xx..xo..xx..xo", "R.....5.8.....5.", "x..x..x...x..x.." }}, {{ "x..x....x..x....", "x..x..x...x.x...", "x.x.x.x.x.x.x.x.", "x.xox.xox.xox.xo", "...R..5....R..8.", "x.xx.x.xx.xx.x.x" }},
   {{ "X...x..xX...x..x", "..x..x...x..x...", "xxxxxxxxxxxxxxxx", "x..xx.x.x..xx.xo", "R..5..8.R..5..7.", "..x...x...x...x." }}, {{ "x...x...x...x...", "...x..x.x..x..x.", "xgxgxgxgxgxgxgxg", "o.xx.xo.x.xo.xx.", "R..R..R...8.8...", ".x..x..x..x..x.." }} },
 { {{ "........X.......", "........X.......", "x.x.x.x.x.x.x.xo", "......x.......x.", "R..R..5..R..8...", "....X.......X..." }}, {{ "X.......X.......", "........X...g...", "x.xxx.xxx.xxx.xx", "...x......x.....", "R.R...5.R...7.5.", "..x...x...x...x." }},
   {{ "X...X...X...X...", "........X.......", "..x...x...x...x.", "..........x...x.", "R.....r.5.7.8...", "....X.......X.x." }}, {{ "........X.....x.", "........X.......", "x..xx..xx..xx..x", "x...............", "R.........5.n...", "....X..........." }} },
 { {{ "X...............", "................", "....x.......x...", "..x..x..x..x..x.", "R...............", "X..............." }}, {{ "X.....x.........", "............g...", "..x...x...x...x.", "x..x..x..x..x..x", "R.........5.....", "X.......X......." }},
   {{ "X.........x.....", "........x.......", "x...x...x...x...", "x.x..x.x..x.x..x", "R.......8.......", "X..............." }}, {{ "X...X...X...X...", "................", "..g...g...g...g.", ".x.x.x.x.x.x.x.x", "R.R.R.R.R.R.R.R.", "X..............." }} } };
typedef struct { uint8_t kit, spb; float swing, bus, room, echo, lo; short perc; } Style; /* lo = darkness of the drum sound in Hz (0 = open) */
static const Style style[9] = { { 0, 4, 0, .5f, .22f, 0, 0, D_RIM }, { 0, 4, .10f, .6f, .10f, 0, 0, D_RIM }, { 1, 2, .32f, .2f, .28f, 0, 9000, D_OPEN }, { 4, 4, .16f, .9f, .10f, .12f, 5200, D_PERC }, { 3, 4, .03f, .7f, .10f, .10f, 0, D_PERC }, { 2, 4, 0, .5f, .12f, .10f, 0, D_RIM }, { 5, 4, .05f, .3f, .20f, 0, 0, D_PERC }, { 0, 4, .12f, .6f, .16f, .55f, 6500, D_RIM }, { 2, 4, 0, .2f, .80f, .50f, 5000, D_PERC } };
#define P(...) { __VA_ARGS__ }
static const Patch bass[9] = {
  P(W_CLAV, W_SINE, 1, 1, 1, .8f, 0, .003f, 1.4f, .2f, .06f, 900, 1.3f, .1f, 0, .1f, 0, 0, 0, {0}, {0}, 0, .01f), P(W_CLAV, W_SAW, 1, 1, 1, .5f, 0, .002f, .7f, .1f, .04f, 700, 2.6f, .4f, 0, .09f, 0, 0, 0, {0}, {0}, 0, .01f),
  P(W_CELLO, W_SINE, 1, 1, 1, .9f, 0, .006f, .9f, 0, .10f, 600, 1.2f, 0, 0, .06f, 0, 0, 0, {110,0,0}, {2,0,0}, 0, .04f), P(W_SINE, W_TRI, 1, 1, 1, .6f, 0, .006f, 2, .4f, .09f, 420, .5f, 0, 0, .1f, 0, 0, 0, {0}, {0}, 0, .01f),
  P(W_SAW, W_SQUARE, 1, 1, 1, .5f, 0, .002f, .3f, .15f, .04f, 330, 2.8f, .62f, 0, .12f, 0, 0, 0, {0}, {0}, 0, .02f), P(W_SINE, W_SAW, 1, 1, 1, .15f, 0, .003f, 2.4f, .3f, .08f, 600, 1, 0, 0, .1f, 0, 0, 0, {0}, {0}, 0, .01f),
  P(W_CELLO, W_SINE, 1, 1, 1, .8f, 0, .004f, .8f, 0, .06f, 900, 1, 0, 0, .06f, 0, 0, 0, {0}, {0}, 0, .02f), P(W_SINE, W_TRI, 1, 1, 1, .5f, 0, .008f, 0, 1, .10f, 330, .3f, 0, 0, .1f, 0, 0, 0, {0}, {0}, 0, .02f),
  P(W_HOLLOW, W_SINE, 2, 1, .5f, .6f, 7, .12f, 0, 1, .9f, 420, .8f, .2f, 0, 1, 0, 0, 0, {0}, {0}, 0, .20f) };
static const Patch keys[9] = {
  P(W_O_JAZZ, W_SINE, 1, .5f, 3, .1f, 0, .01f, 0, 1, .12f, 5000, 0, 0, 0, 0, 5.8f, 5, 0, {0}, {0}, 0, .14f), P(W_CLAV, W_CLAV, 1, 1, 1, 0, 0, .001f, .4f, 0, .03f, 2600, 1.6f, .35f, 0, .1f, 0, 0, 0, {0}, {0}, 0, .08f),
  P(W_TINE, W_SINE, 1, 1, 14, 0, 0, .001f, 1.5f, 0, .14f, 5000, 0, 0, .16f, .08f, 0, 0, 0, {0}, {0}, 0, .22f), P(W_REEDEP, W_SINE, 2, 1, 7, 0, 7, .002f, 1.3f, 0, .16f, 2200, .6f, 0, .08f, .06f, 3.8f, 9, 0, {0}, {0}, 0, .22f),
  P(W_SAW, W_SAW, 2, 1, .5f, .4f, 16, .003f, .28f, 0, .07f, 1700, 1.8f, .3f, 0, .14f, 0, 0, 0, {0}, {0}, .4f, .28f), P(W_SAW, W_SAW, 2, 1, 1.004f, .6f, 9, .02f, 0, 1, .3f, 1500, .8f, .1f, 0, .4f, 0, 0, 0, {0}, {0}, .9f, .30f),
  P(BARS + 1, 0, 0, 1, 1, 0, 0, .001f, .45f, 0, .15f, 8000, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0, .22f), P(W_O_COMBO, W_SAW, 1, .5f, 1, .2f, 0, .003f, .16f, .1f, .05f, 2600, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0, .20f),
  P(W_GLASS, W_SAW, 2, 1, .5f, .2f, 11, .9f, 0, 1, 1.8f, 3000, 0, 0, .06f, 2, .2f, 6, 0, {0}, {0}, .8f, .80f) };
static const Patch bell = P(BARS + 3, 0, 0, 1, 1, 0, 0, .001f, .9f, 0, .5f, 12000, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0, .8f);
/* ---------- the beat ---------- */
#define OF 512                      /* 11.6 ms each: the last six seconds of attacks */
#define LG 262
struct Night {
    Ear *e; Synth *s; float *of, *ac; Delay echo; int g, t, sub, w, lag, strikes, quiet, run, step, bar, nch, pend, follow, hits, fill, agree, far;
    float fl, mean, prev, hx, hs, per, want, conf, phase, energy, band, chord[EAR_V], out, lp, lp2, duck, last;
    struct { float a, da, n, sw, dn, pe, dp, inc, s1, s2, g, k, a1, a2, a3; uint32_t ph; const Drum *d; float v; int cl; } d[D_N]; uint32_t m[6];
};
FITS(Night);
#define N STATE(Night, SL_PLATE)
SI float rnd01(void) { return 0.5f + 0.5f * noise(); }
static void hit(int i, float v) {
    const Drum *d = &kit[style[N.g].kit][i]; float h = d->nhz < 0 ? -d->nhz : d->nhz; const float T = CTL / FS;
    N.d[i].d = d; N.d[i].a = N.d[i].n = N.d[i].pe = 1; N.d[i].v = v * (0.93f + 0.14f * rnd01()); N.d[i].ph = 0; N.d[i].inc = d->hz / FS; N.d[i].sw = exp2_(d->sweep) - 1;
    N.d[i].da = exp2_(-1.4427f * T / d->dec); N.d[i].dn = exp2_(-1.4427f * T / (d->nd * (0.75f + 0.35f * v))); N.d[i].dp = exp2_(-1.4427f * T / d->st);
    float g = sin1(h * (0.5f / FS)) / sin1(h * (0.5f / FS) + 0.25f), k = 1 / d->q; N.d[i].g = g; N.d[i].k = k; N.d[i].a1 = 1 / (1 + g * (g + k)); N.d[i].a2 = g * N.d[i].a1; N.d[i].a3 = g * N.d[i].a2;
    N.d[i].cl = d->click > 0 ? 60 : 0; if (i == D_HAT) N.d[D_OPEN].n *= N.g == N_JAZZ ? 1 : 0.05f;
    if (i == D_KICK) N.duck = 1;
}
static void night_start(int g) {
    N = (struct Night){ 0 }; N.g = g; N.t = mu_zone; N.e = ear_new(); N.s = sy_new(1); N.of = mu_alloc(OF); N.ac = mu_alloc(LG); dl_init(&N.echo, 34000);
    sy_patch(N.s, &keys[g], MV_ENS); N.s->motion = 0.35f; N.lag = 14; N.per = N.want = 0.5f * FS; N.out = 0.012f; N.s->tail = g == N_DREAM ? 6 : 1.6f; for (int i = 0; i < 6; i++) N.m[i] = (uint32_t)i * 700000000u;
}
/* how far (in beats, -0.5..0.5) from the nearest beat */
SI float off(float ph) { ph -= (float)(int)ph; return ph > 0.5f ? ph - 1 : ph; }
/* where the beat is: lay a comb over the last six seconds of attacks and slide it to where it catches most */
#define EARLY 0.6f                  /* frames between a stroke and its mark in the list */
static void place(float per) {
    float best = 0, at = 0; for (float p = 0; p < per; p += 0.5f) {
        float s = 0, w = 1; for (float q = p; q < (float)(OF - 3); q += per) { int i = (int)q; float f = q - (float)i; s += w * lerp(N.of[(N.w - 1 - i) & (OF - 1)], N.of[(N.w - 2 - i) & (OF - 1)], f); w *= 0.88f; }
        if (s > best) { best = s; at = p; }
    }
    float now = (at + EARLY) / per;                         /* beats since the last beat */
    if (!N.run) { N.phase = now; return; }
    float d = off(N.phase - now + 8); if (absf(d) < 0.2f || ++N.far >= 3) { N.phase -= absf(d) < 0.2f ? 0.6f * d : d; N.far = 0; }
}
static void tempo(float flux) {     /* every 512 samples */
    N.mean += 0.02f * (flux - N.mean); N.of[N.w & (OF - 1)] = flux > N.mean ? flux - N.mean : 0; N.w++;
    for (int r = 0; r < 3; r++) {   /* a few lags at a time; all of them once a second */
        float s = 0; int l = N.lag; for (int i = 0; i < OF - LG; i++) s += N.of[(N.w - 1 - i) & (OF - 1)] * N.of[(N.w - 1 - i - l) & (OF - 1)];
        N.ac[l] = s; if (++N.lag >= LG) {
            N.lag = 14; float z = 1e-9f, best = 0; int b = 0; for (int i = 0; i < OF - LG; i++) { float q = N.of[(N.w - 1 - i) & (OF - 1)]; z += q * q; }
            for (int l2 = 29; l2 <= 86; l2++) { /* 60 to 178 beats a minute; a beat repeats at its multiples */
                float p = 0; for (int j = 1; j <= 3; j++) { int c = l2 * j; float m = N.ac[c]; if (c > 14 && N.ac[c - 1] > m) m = 0.8f * N.ac[c - 1] + 0.2f * m; if (c < LG - 1 && N.ac[c + 1] > m) m = 0.8f * N.ac[c + 1] + 0.2f * m; p += m * (j == 1 ? 1 : j == 2 ? 0.8f : 0.45f); }
                p += 0.35f * N.ac[l2 / 2]; float bpm = 5167.97f / (float)l2, o = (bpm - 104) / (bpm > 104 ? 62.0f : 40.0f); p /= 1 + 0.55f * o * o;
                if (N.conf > 0.3f && absf((float)l2 * 512 / N.want - 1) < 0.06f) p *= 1.25f;
                if (p > best) { best = p; b = l2; }
            }
            N.conf += 0.6f * (best / (2.6f * z) - N.conf);
            if (b && best > 0.35f * z) { /* sharpen on the second and third repeat */
                float per = (float)b; for (int j = 2; j <= 3; j++) { int c0 = (int)(per * (float)j + 0.5f), c = c0; for (int q = c0 - 2; q <= c0 + 2; q++) if (q > 14 && q < LG - 1 && N.ac[q] > N.ac[c]) c = q;
                    if (c > 14 && c < LG - 1) { float y0 = N.ac[c - 1], y1 = N.ac[c], y2 = N.ac[c + 1], den = y0 - 2 * y1 + y2; per = ((float)c + (den < 0 ? clampf(0.5f * (y0 - y2) / den, -0.5f, 0.5f) : 0)) / (float)j; } }
                N.agree = absf(per * 512 / N.last - 1) < 0.04f ? N.agree + 1 : 0; N.last = per * 512;
                if (N.follow) place(per);
                N.want = per * 512; if (absf(N.want / N.per - 1) > 0.08f) N.per = N.want;
            }
        }
    }
}
static void play(int st) {
    const Style *q = &style[N.g]; const Groove *r = &groove[N.g][N.t]; float en = N.energy; int i = st & 15; char c;
#define VEL(c) ((c) == 'X' ? 1.0f : (c) == 'x' || (c) == 'o' ? 0.68f : 0.30f)
#define ON(c) ((c) != '.' && ((c) != 'g' || en > 0.42f))
    int fill = N.fill && i >= 12;
    c = r->l[L_KICK][i]; if (ON(c) && !(fill && i > 12)) hit(D_KICK, VEL(c));
    c = r->l[L_SNARE][i]; if (ON(c)) hit(q->kit == 3 && c == 'x' ? D_CLAP : D_SNARE, VEL(c)); else if (en > 0.75f && !(i & 1) && N.g < N_JAZZ && rnd01() < 0.12f) hit(D_SNARE, 0.22f);
    c = r->l[L_HAT][i]; if (ON(c) && (en > 0.12f || !(i & 3))) hit(c == 'o' ? D_OPEN : D_HAT, VEL(c) * (i & 3 ? 0.75f : 1) * (0.55f + 0.5f * en));
    c = r->l[L_PERC][i]; if (ON(c) && (en > 0.25f || N.g == N_JAZZ || N.g == N_LATIN)) { if (N.g == N_DREAM) { if (N.nch) { N.s->p = &bell; float f = N.chord[(int)(rnd01() * ((float)N.nch - 0.01f))] * (rnd01() > 0.5f ? 4 : 2); while (f > 2300) f *= 0.5f; sy_on(N.s, 30 + (i & 1), f, 0.25f + 0.2f * en); N.s->p = &keys[N.g]; } } else hit(c == 'o' ? (N.g == N_LATIN ? D_TOM : D_OPEN) : q->perc == D_OPEN ? D_HAT : q->perc, VEL(c) * 0.8f); }
    if (fill && en > 0.3f) hit(i & 1 ? D_SNARE : i == 12 ? D_TOM : i == 14 ? D_TOM : D_SNARE, 0.55f + 0.1f * (float)(i - 12));
    if (!N.nch) return;
    if (N.band > 0.28f) { /* bass: the lowest note of your chord, brought down between E1 and E2 */
        c = r->l[L_BASS][i]; float f = N.chord[0]; while (f > 82) f *= 0.5f; while (f < 41) f *= 2;
        if (c == '.') { if (N.g != N_DREAM && N.g != N_DUB && (i & 1)) sy_off(N.s, 20); }
        else if (!(c == 'r' && en < 0.3f)) { f *= c == '5' ? 1.4983f : c == '8' ? 2 : c == '7' ? 1.7818f : c == 'n' ? 0.89090f : 1; N.s->p = &bass[N.g]; SVoice *v = sy_on(N.s, 20, f, c == 'R' ? 0.95f : 0.72f); v->f = f; N.s->p = &keys[N.g]; }
    }
    if (N.band > 0.58f) {
        c = r->l[L_KEYS][i]; int n = N.nch > 4 ? 4 : N.nch;
        if (c != '.') for (int j = 0; j < n; j++) { float f = N.chord[N.nch - n + j]; while (f > 560) f *= 0.5f; while (f < 185) f *= 2; sy_on(N.s, j, f, (c == 'X' ? 0.62f : 0.46f) * (0.6f + 0.5f * N.band)); }
        else if (r->l[L_KEYS][(i + 15) & 15] == 'x') for (int j = 0; j < 4; j++) sy_off(N.s, j);
    }
}
static void listen(void) {
    Ear *e = N.e; float f = N.hs * e->gain; N.hs = 0;             /* pick noise and brightness: sharper than loudness */
    if (f > N.prev) N.fl += (f - N.prev) / (0.4f + N.prev); N.prev += (f > N.prev ? 1 : 0.06f) * (f - N.prev);
    if (++N.sub >= 4) { N.sub = 0; tempo(clampf(N.fl, 0, 1.5f)); N.fl = 0; }
    int any = 0, on = 0; for (int i = 0; i < EAR_V; i++) { any |= e->n[i].fresh; on |= e->n[i].on; }
    if (any && !N.pend) N.pend = 12;
    if (N.pend && --N.pend == 0) { N.nch = 0; for (int i = 0; i < EAR_V; i++) if (e->n[i].on) { float q = e->n[i].f; int j = N.nch++; while (j > 0 && N.chord[j - 1] > q) { N.chord[j] = N.chord[j - 1]; j--; } N.chord[j] = q; } }
    N.quiet = on ? 0 : N.quiet + 1;
    if (e->strike == 0) {
        N.hits++;
        if (!N.run) { /* the first stroke is beat one; when following, wait until the tempo is clear */
            if (!N.follow || (N.hits >= 4 && N.agree >= 1 && absf(off(N.phase)) < 0.12f)) { N.run = 1; N.per = N.want; N.phase = N.follow ? 0.5f + off(N.phase + 0.5f) - 0.5f : 0.012f * FS / N.per; if (N.phase < 0) N.phase = 0; N.step = 0; N.bar = 0; play(0); }
        } else if (!N.follow) { /* strokes near a beat or an off-beat pull the band along */
            float d = off(N.phase - 0.012f * FS / N.per), h = off(2 * (N.phase - 0.012f * FS / N.per)) * 0.5f;
            if (absf(d) < 0.14f) N.phase -= 0.10f * d; else if (absf(h) < 0.07f) N.phase -= 0.08f * h;
        }
    }
    if ((float)N.quiet * EAR_HOP / FS > 2.2f || (N.run && e->strike * EAR_HOP / FS > 9)) { if (N.run) { N.run = 0; hit(D_KICK, 0.9f); hit(D_CRASH, 0.5f); for (int i = 0; i < 40; i++) sy_off(N.s, i); } N.hits = 0; N.conf = 0; N.agree = 0; N.nch = 0; if (N.follow) for (int i = 0; i < OF; i++) N.of[i] *= 0.9f; }
    N.out += 0.02f * (e->ref - N.out);
}
static void night_ctl(const float *k) {
    N.energy = k[0]; N.band = k[3]; N.follow = k[2] < 0.05f;
    if (!N.follow) N.per = N.want = 60 * FS / (55 + 130 * (k[2] - 0.05f) / 0.95f); else N.per += 0.0006f * (N.want - N.per);
    mu_beat = N.run ? N.per : 0; N.s->bright = expmap(k[0], 0.6f, 1.5f); sy_ctl(N.s);
    for (int i = 0; i < D_N; i++) if (N.d[i].d) { N.d[i].a *= N.d[i].da; N.d[i].n *= N.d[i].dn; N.d[i].pe *= N.d[i].dp; if (N.d[i].a < 0.0004f && N.d[i].n < 0.0004f) N.d[i].d = 0; }
    N.duck *= 0.996f;
}
static const float gain[9] = { 0.69f, 1.16f, 1.16f, 0.98f, 1.13f, 0.71f, 0.90f, 0.75f, 0.37f };   /* measured: about 3 dB over the guitar */
static float night_run(float x) {
    const Style *q = &style[N.g];
    N.hs += absf(x - N.hx); N.hx = x; if (ear_tick(N.e, x)) listen();
    if (N.follow && !N.run) N.phase += 1 / N.per;
    if (N.run) {
        N.phase += 1 / N.per; float spb = q->spb, pos = N.phase * spb; int next = N.step + 1;
        float at = (float)next + (next & 1 ? 2 * q->swing : 0);         /* every second step comes late: swing */
        if (pos >= at) { N.step = next; if ((next & 15) == 0) { N.bar++; } N.fill = N.energy > 0.3f && (N.bar & (N.energy > 0.7f ? 3 : 7)) == (N.energy > 0.7f ? 3 : 7) && N.g != N_DREAM && N.g != N_JAZZ;
            if ((next & 15) == 0 && (N.bar & 7) == 0 && N.energy > 0.5f && N.g != N_DREAM) hit(D_CRASH, 0.4f);
            if (next >= 1024) { N.step -= 1024; N.phase -= 1024.0f / spb; N.bar &= 1023; } play(N.step); }
    }
    float y = 0, metal = 0, nz = noise(); static const float mr[6] = { 205.3f, 304.4f, 369.6f, 522.7f, 540, 800 };
    if (N.d[D_HAT].d || N.d[D_OPEN].d || N.d[D_CRASH].d || N.d[D_PERC].d) for (int i = 0; i < 6; i++) { N.m[i] += (uint32_t)(mr[i] * 1.52f * (4294967296.0f / FS)); metal += N.m[i] >> 31 ? 0.3f : -0.3f; }
    for (int i = 0; i < D_N; i++) if (N.d[i].d) {
        const Drum *d = N.d[i].d; float o = 0, m = d->noise * nz + d->metal * metal, v3 = m - N.d[i].s2, v1 = N.d[i].a1 * N.d[i].s1 + N.d[i].a2 * v3, v2 = N.d[i].s2 + N.d[i].a2 * N.d[i].s1 + N.d[i].a3 * v3; N.d[i].s1 = 2 * v1 - N.d[i].s1; N.d[i].s2 = 2 * v2 - N.d[i].s2;
        float nn = d->nhz < 0 ? m - N.d[i].k * v1 - v2 : v1 * N.d[i].k * 1.6f; o = nn * N.d[i].n * (d->metal > 0 ? 0.55f : 1);
        if (d->tone > 0) { N.d[i].ph += (uint32_t)(N.d[i].inc * (1 + N.d[i].sw * N.d[i].pe) * 4294967040.0f); o += d->tone * N.d[i].a * sin1((float)(N.d[i].ph >> 8) * 5.9604645e-8f); }
        if (N.d[i].cl > 0) { o += d->click * nz * 0.0166f * (float)N.d[i].cl; N.d[i].cl--; }
        if (d->drive > 0) o = sat(o * (1 + 2 * d->drive)) * (1 / (1 + 0.8f * d->drive));
        y += o * N.d[i].v * (i == D_KICK ? 1.15f : i == D_SNARE || i == D_CLAP ? 0.8f : i == D_CRASH ? 0.4f : i == D_TOM || i == D_PERC ? 0.6f : 0.42f);
    }
    if (q->lo > 0) { N.lp += 0.45f * (q->lo * (1.0f / 8000)) * (y - N.lp); y = N.lp; }
    if (N.g == N_HOP) y += 0.004f * nz * (noise() > 0.9995f ? 60 : 1) * (N.run ? 1 : 0);         /* a little dust */
    y = sat(y * (0.8f + q->bus)) * (1 / (0.7f + 0.6f * q->bus));
    float ec = 0; if (q->echo > 0) { float dl = clampf(N.per * 0.75f, 200, 33900); ec = dl_read(&N.echo, (int)dl); }
    float s = sy_tick(N.s, q->room * 0.45f * y);
    if (q->echo > 0) { N.lp2 += 0.25f * (s * 1.4f + 0.10f * y + 0.62f * ec - N.lp2); dl_push(&N.echo, sat(N.lp2) * 1.0f); }
    s *= 1 - (N.g == N_HOUSE ? 0.6f : 0.15f) * N.duck;                                          /* the kick makes room for itself */
    return clampf((0.62f * y + 1.5f * s + q->echo * ec) * N.out * gain[N.g], -2, 2);
}
#define START(n) static void s##n(void) { night_start(n); }
START(0) START(1) START(2) START(3) START(4) START(5) START(6) START(7) START(8)
#define FX(n) { s##n, night_ctl, night_run, 0, 4, 0, 0 }
const Effect ns_fx[9] = { FX(0), FX(1), FX(2), FX(3), FX(4), FX(5), FX(6), FX(7), FX(8) };
#ifdef MU_ALL
float ns_info(int what) { return what == 0 ? 60 * FS / N.per : what == 1 ? (float)N.run : what == 2 ? N.phase : what == 3 ? N.conf : what == 4 ? (float)N.nch : N.nch ? N.chord[0] : 0; }
#endif
