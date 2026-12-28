/* SPDX-License-Identifier: MIT
 * Masquerade: the guitar wears other instruments. The ear finds the notes, chords included; the synthesizer plays them.
 * B is always the mix and E the instrument. A shapes the sound's length, C its movement, D its brightness. */
#include "ear.h"
#include "synth.h"
#include "waves.h"
enum { M_ORGAN, M_TAPE, M_PAD, M_KEYS, M_BELLS, M_LEAD, M_BASS, M_ARP, M_COSMOS };
#define P(...) { __VA_ARGS__ }
/*  w1, w2, copies, r1, r2, mix2, det,   att, dec, sus, rel,   cut, env, res,   fm, fmd,   vib, cents, air,   resonances Hz, dB,   ens, rev */
static const Patch patch[9][8] = {
{ /* organ */
  P(W_O_JAZZ, W_SINE, 1, .5f, 3, 0, 0,        .004f, 0, 1, .05f,  9000, 0, 0,    0, 0,      0, 0, 0,        {0}, {0}, 0, .10f),
  P(W_O_FULL, W_SINE, 1, .5f, 3, 0, 0,        .004f, 0, 1, .05f,  12000, 0, 0,   0, 0,      0, 0, 0,        {0}, {0}, 0, .14f),
  P(W_O_SOUL, W_SINE, 1, .5f, 3, 0, 0,        .004f, 0, 1, .05f,  9000, 0, 0,    0, 0,      0, 0, 0,        {0}, {0}, 0, .12f),
  P(W_O_COMBO, W_SQUARE, 1, .5f, 1, .10f, 0,  .003f, 0, 1, .04f,  7000, 0, .1f,  0, 0,      6.3f, 11, 0,    {0}, {0}, 0, .10f),
  P(W_O_FLUTE, W_SINE, 2, .5f, 2, .12f, 4,    .03f, 0, 1, .14f,   5000, 0, 0,    0, 0,      5.4f, 6, .006f, {0}, {0}, 0, .40f),
  P(W_O_PIPE, W_O_PIPE, 2, .5f, .25f, .45f, 3, .035f, 0, 1, .22f, 11000, 0, 0,   0, 0,      0, 0, .004f,    {0}, {0}, 0, .65f),
  P(W_REED, W_REED, 2, 1, .5f, .5f, 9,        .06f, 0, 1, .10f,   6000, 0, 0,    0, 0,      0, 0, .004f,    {480,1500,0}, {4,3,0}, 0, .22f),
  P(W_O_JAZZ, W_SINE, 1, .5f, 3, .9f, 0,      .002f, .35f, .75f, .05f, 9000, 0, 0, 0, 0,    0, 0, 0,        {0}, {0}, 0, .10f) },
{ /* tape keyboard */
  P(W_VIOLIN, W_VIOLIN, 2, 1, 2, .22f, 13,    .09f, 0, 1, .22f,   4200, 0, 0,    0, 0,      5.6f, 9, .006f,  {480,1000,2700}, {3,-3,5}, .35f, .32f),
  P(W_FLUTE, W_SINE, 1, 1, 2, .10f, 0,        .05f, 0, 1, .12f,   3800, .5f, 0,  0, 0,      5.1f, 14, .030f, {850,0,0}, {3,0,0}, .1f, .30f),
  P(W_GLOTTIS, W_GLOTTIS, 2, 1, 1.003f, .7f, 17, .12f, 0, 1, .30f, 5000, 0, 0,   0, 0,      5.3f, 12, .012f, {640,1090,2600}, {13,9,9}, .4f, .42f),
  P(W_CELLO, W_CELLO, 2, 1, .5f, .35f, 8,     .10f, 0, 1, .22f,   3000, 0, 0,    0, 0,      5.2f, 11, .006f, {240,560,1300}, {4,-2,4}, .2f, .30f),
  P(W_BRASS, W_BRASS, 2, 1, .5f, .3f, 7,      .055f, 0, 1, .14f,  2200, 1.6f, .05f, 0, .5f, 5.2f, 5, .003f,  {620,1500,0}, {3,4,0}, .1f, .26f),
  P(W_OBOE, W_OBOE, 1, 1, 1, 0, 0,            .045f, 0, 1, .10f,  5000, 0, 0,    0, 0,      5.5f, 10, .008f, {1100,2900,0}, {6,5,0}, 0, .30f),
  P(W_GLOTTIS, W_GLOTTIS, 2, 2, 1, .35f, 11,  .10f, 0, 1, .30f,   6500, 0, 0,    0, 0,      5.8f, 13, .014f, {390,2300,3100}, {10,8,8}, .3f, .5f),
  P(W_VIOLIN, W_FLUTE, 2, 1, 2, .55f, 15,     .10f, 0, 1, .25f,   3600, 0, 0,    0, 0,      5.0f, 10, .010f, {480,900,2600}, {3,3,4}, .3f, .38f) },
{ /* string machines and pads */
  P(W_SAW, W_SAW, 2, 1, 2, .5f, 5,            .16f, 0, 1, .5f,    3400, 0, 0,    0, 0,      0, 0, 0,         {300,0,0}, {-4,0,0}, 1, .35f),
  P(W_SAW, W_SAW, 2, 1, .5f, .5f, 14,         .30f, 0, 1, .8f,    1300, .8f, .12f, 0, 1.2f, .3f, 5, 0,       {0}, {0}, .5f, .45f),
  P(W_PULSE, W_SQUARE, 2, 1, .5f, .4f, 11,    .22f, 0, 1, .6f,    1700, .5f, .1f, 0, .8f,   .5f, 6, 0,       {0}, {0}, .8f, .35f),
  P(W_SAW, W_SAW, 2, 1, 1.5f, .28f, 16,       .5f, 0, 1, 1.1f,    420, 3.2f, .62f, 0, 2.2f, .2f, 4, 0,       {0}, {0}, .6f, .5f),
  P(W_BRASS, W_SAW, 2, 1, 1, .5f, 15,         .20f, 0, 1, .7f,    900, 2, .1f,   0, 1.1f,   5, 5, 0,         {0}, {0}, .3f, .5f),
  P(W_GLASS, W_SINE, 2, 1, 2.005f, .5f, 9,    .35f, 0, 1, 1.4f,   7000, 0, 0,    .10f, 3,   .4f, 6, 0,       {0}, {0}, .7f, .65f),
  P(W_GLOTTIS, W_SAW, 2, 1, .5f, .25f, 16,    .35f, 0, 1, .9f,    4500, 0, 0,    0, 0,      4.6f, 9, .03f,   {310,870,2250}, {10,8,7}, .7f, .6f),
  P(W_HOLLOW, W_SINE, 2, .5f, .25f, .7f, 9,   .6f, 0, 1, 1.6f,    700, .6f, .25f, 0, 3,     .15f, 7, .012f,  {0}, {0}, .6f, .7f) },
{ /* keys */
  P(W_TINE, W_SINE, 1, 1, 14, 0, 0,           .001f, 1.6f, 0, .12f, 6500, .3f, 0, .22f, .09f, 0, 0, 0,       {0}, {0}, 0, .16f),
  P(W_REEDEP, W_SINE, 1, 1, 7, 0, 0,          .001f, 1.1f, 0, .09f, 4200, .8f, 0, .10f, .05f, 0, 0, 0,       {750,0,0}, {4,0,0}, 0, .13f),
  P(W_SINE, W_SINE, 2, 1, 1.002f, 0, 5,       .001f, 1.7f, 0, .14f, 9000, 0, 0,  .62f, .8f, 0, 0, 0,          {0}, {0}, 0, .22f),
  P(W_CLAV, W_CLAV, 1, 1, 1, 0, 0,            .001f, .55f, 0, .035f, 3400, 1.4f, .3f, 0, .12f, 0, 0, 0,      {1200,0,0}, {4,0,0}, 0, .08f),
  P(W_HARPSI, W_HARPSI, 1, 1, 2, .55f, 0,     .001f, 1.0f, 0, .06f, 9000, .2f, 0, 0, .1f,   0, 0, 0,          {0}, {0}, 0, .22f),
  P(W_REEDEP, W_TRI, 2, 1, 2, .3f, 7,         .001f, 1.5f, 0, .16f, 2600, 1.5f, 0, 0, .22f, 0, 0, 0,         {180,2600,0}, {2,3,0}, 0, .28f),
  P(W_TINE, W_SINE, 1, 1, 3.5f, 0, 0,         .001f, .5f, 0, .07f, 8000, 0, 0,   .55f, .12f, 0, 0, 0,         {0}, {0}, 0, .2f),
  P(W_SINE, W_SINE, 2, .5f, 1.5f, 0, 6,       .001f, 1.9f, 0, .2f, 3500, .5f, 0, .30f, 1.2f, 0, 0, .002f,     {0}, {0}, 0, .35f) },
{ /* bells and bars */
  P(BARS + 0, 0, 0, 1, 1, 0, 0,  .001f, 1.7f, 0, .35f, 12000, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0, .30f),
  P(BARS + 1, 0, 0, 1, 1, 0, 0,  .001f, .42f, 0, .2f,  7000, 0, 0,  0, 0, 0, 0, 0, {0}, {0}, 0, .25f),
  P(BARS + 2, 0, 0, 1, 1, 0, 0,  .001f, .75f, 0, .25f, 9000, 0, 0,  0, 0, 0, 0, 0, {300,0,0}, {4,0,0}, 0, .28f),
  P(BARS + 3, 0, 0, 2, 1, 0, 0,  .001f, 1.1f, 0, .6f,  14000, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0, .38f),
  P(BARS + 4, 0, 0, 1, 1, 0, 0,  .002f, 3.2f, 0, 1.2f, 9000, 0, 0,  0, 0, 0, 0, 0, {0}, {0}, 0, .45f),
  P(BARS + 5, 0, 0, 1, 1, 0, 0,  .001f, 2.4f, 0, 1,    9000, 0, 0,  0, 0, 0, 0, 0, {0}, {0}, 0, .40f),
  P(BARS + 6, 0, 0, 2, 1, 0, 0,  .02f,  2.6f, 0, 1,    12000, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0, .55f),
  P(BARS + 7, 0, 0, 1, 1, 0, 0,  .001f, .8f, 0, .3f,   9000, 0, 0,  0, 0, 0, 0, 0, {0}, {0}, 0, .28f) },
{ /* lead, one note at a time */
  P(W_SAW, W_SAW, 2, 1, .5f, .4f, 7,          .004f, 0, 1, .07f,  1500, 1.6f, .35f, 0, .35f, 5.4f, 14, 0,    {0}, {0}, 0, .18f),
  P(W_SAW, W_SAW, 7, 1, .5f, .4f, 24,         .006f, 0, 1, .10f,  4500, .6f, .1f, 0, .4f,   5, 8, 0,          {0}, {0}, 0, .28f),
  P(W_SQUARE, W_SINE, 1, 1, .5f, .4f, 0,      .004f, 0, 1, .06f,  3200, .5f, .15f, 0, .3f,  5.8f, 16, 0,      {0}, {0}, 0, .22f),
  P(W_SAW, W_SAW, 1, 1, 1, 0, 0,              .002f, .5f, .35f, .05f, 380, 3.6f, .86f, 0, .16f, 0, 0, 0,      {0}, {0}, 0, .10f),
  P(W_SINE, W_SAW, 1, 1, 1, .1f, 0,           .07f, 0, 1, .16f,   3000, 0, 0,    0, 0,      6.2f, 32, .004f,  {900,0,0}, {4,0,0}, 0, .40f),
  P(W_GLOTTIS, W_SAW, 2, 1, 1, .5f, 6,        .02f, 0, 1, .08f,   900, 2.4f, .75f, 0, .5f,  5.5f, 18, 0,      {700,1150,2500}, {9,8,6}, 0, .20f),
  P(W_SINE, W_SINE, 1, 1, 2, 0, 0,            .004f, 0, 1, .07f,  9000, 0, 0,    .8f, .35f, 5.5f, 12, 0,      {0}, {0}, 0, .22f),
  P(W_BRASS, W_SQUARE, 2, 1, .5f, .3f, 6,     .025f, 0, 1, .08f,  1600, 2, .1f,  0, .3f,    5.3f, 12, .004f,  {0}, {0}, 0, .28f) },
{ /* bass, the lowest note, an octave down */
  P(W_SAW, W_SQUARE, 1, .5f, .5f, .6f, 0,     .003f, .8f, .55f, .06f, 420, 2.3f, .35f, 0, .22f, 0, 0, 0,     {0}, {0}, 0, .03f),
  P(W_SINE, W_TRI, 1, .5f, .5f, .5f, 0,       .006f, 0, 1, .08f,  500, 0, 0,     0, 0,      0, 0, 0,          {0}, {0}, 0, .02f),
  P(W_SAW, W_SAW, 3, .5f, .25f, .5f, 26,      .008f, 0, 1, .10f,  800, .6f, .2f, 0, .4f,    0, 0, 0,          {0}, {0}, 0, .05f),
  P(W_SAW, W_SAW, 1, .5f, 1, 0, 0,            .002f, .4f, .15f, .04f, 260, 3.8f, .88f, 0, .14f, 0, 0, 0,     {0}, {0}, 0, .04f),
  P(W_SINE, W_SINE, 1, .5f, .5f, 0, 0,        .002f, 1.2f, .3f, .07f, 5000, 0, 0, .75f, .18f, 0, 0, 0,        {0}, {0}, 0, .04f),
  P(W_CELLO, W_SINE, 1, .5f, .5f, .5f, 0,     .004f, 1.3f, 0, .07f, 900, 1.4f, 0, 0, .10f,  0, 0, .002f,      {110,700,0}, {3,3,0}, 0, .08f),
  P(W_CLAV, W_SINE, 1, .5f, .5f, .4f, 0,      .002f, 1, 0, .05f,  1500, 1.8f, .2f, 0, .1f,  0, 0, 0,          {0}, {0}, 0, .05f),
  P(W_SQUARE, W_SAW, 2, .5f, .25f, .6f, 9,    .003f, 0, 1, .07f,  1100, 1.6f, .3f, 0, .5f,  0, 0, 0,          {0}, {0}, 0, .05f) },
{ /* arpeggiator */
  P(W_SAW, W_SQUARE, 2, 1, .5f, .3f, 8,       .002f, .30f, 0, .05f, 1100, 2.4f, .4f, 0, .12f, 0, 0, 0,       {0}, {0}, 0, .30f),
  P(W_PULSE, W_SINE, 1, 1, .5f, .4f, 0,       .002f, .26f, 0, .05f, 1800, 1.8f, .3f, 0, .10f, 0, 0, 0,       {0}, {0}, 0, .28f),
  P(BARS + 1, 0, 0, 1, 1, 0, 0,               .001f, .40f, 0, .2f, 8000, 0, 0,   0, 0,      0, 0, 0,          {0}, {0}, 0, .35f),
  P(W_SINE, W_SINE, 1, 1, 2, 0, 0,            .001f, .50f, 0, .10f, 9000, 0, 0,  .6f, .12f, 0, 0, 0,          {0}, {0}, 0, .40f),
  P(W_SAW, W_SAW, 3, 1, .5f, .4f, 14,         .004f, .22f, 0, .05f, 2200, 1.4f, .15f, 0, .15f, 0, 0, 0,      {0}, {0}, 0, .35f),
  P(BARS + 3, 0, 0, 2, 1, 0, 0,               .001f, .8f, 0, .4f, 12000, 0, 0,   0, 0,      0, 0, 0,          {0}, {0}, 0, .50f),
  P(W_SAW, W_SAW, 1, .5f, 1, 0, 0,            .002f, .16f, 0, .03f, 330, 3.7f, .85f, 0, .11f, 0, 0, 0,       {0}, {0}, 0, .16f),
  P(W_TINE, W_SINE, 1, 1, 7, 0, 0,            .001f, .7f, 0, .12f, 7000, 0, 0,   .25f, .06f, 0, 0, 0,         {0}, {0}, 0, .45f) },
{ /* cosmos: the pad of each scene; the sparks are below */
  P(W_SAW, W_SINE, 2, 1, .5f, .5f, 15,        .9f, 0, 1, 2.2f,    1100, 1, .15f, 0, 3,      .15f, 7, 0,       {0}, {0}, .8f, .8f),
  P(W_VIOLIN, W_VIOLIN, 2, 1, 2, .3f, 15,     .7f, 0, 1, 1.8f,    3200, 0, 0,    0, 0,      5.2f, 8, .008f,   {480,1000,2700}, {3,-3,4}, .6f, .8f),
  P(W_GLOTTIS, W_GLOTTIS, 2, 1, 2, .25f, 18,  .8f, 0, 1, 2,       4800, 0, 0,    0, 0,      4.9f, 10, .03f,   {400,850,2600}, {11,8,7}, .7f, .9f),
  P(W_GLASS, W_SINE, 2, 1, .5f, .6f, 8,       1, 0, 1, 2.5f,      6000, 0, 0,    .12f, 4,   .3f, 7, 0,        {0}, {0}, .7f, 1),
  P(W_HOLLOW, W_SINE, 2, .5f, .25f, .6f, 9,   1.2f, 0, 1, 2.6f,   600, 1.2f, .4f, 0, 4,     .1f, 8, .02f,     {0}, {0}, .6f, .9f),
  P(W_SAW, W_SAW, 2, 1, 1.5f, .3f, 17,        1.4f, 0, 1, 2.4f,   350, 3.4f, .66f, 0, 4,    .1f, 6, 0,        {0}, {0}, .7f, .8f),
  P(W_O_FLUTE, W_SINE, 2, .5f, 3, .08f, 5,    .8f, 0, 1, 2,       4500, 0, 0,    0, 0,      .8f, 6, .012f,    {0}, {0}, .5f, 1),
  P(W_BRASS, W_SAW, 2, 1, .5f, .5f, 16,       1.1f, 0, 1, 2.2f,   700, 2.4f, .1f, 0, 3,     4.6f, 5, 0,       {0}, {0}, .5f, .9f) } };
static const Patch spark[8] = {
  P(W_SINE, W_SINE, 1, 1, 3.5f, 0, 0, .002f, 1.2f, 0, .5f, 9000, 0, 0, .3f, .3f, 0, 0, 0, {0}, {0}, 0, .9f), P(BARS + 3, 0, 0, 1, 1, 0, 0, .001f, 1.4f, 0, .8f, 12000, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0, .9f),
  P(BARS + 6, 0, 0, 1, 1, 0, 0, .05f, 2.5f, 0, 1, 12000, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0, 1), P(BARS + 0, 0, 0, 1, 1, 0, 0, .001f, 1.8f, 0, .8f, 12000, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0, 1),
  P(BARS + 5, 0, 0, .5f, 1, 0, 0, .002f, 3, 0, 1, 6000, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0, 1), P(W_SAW, W_SAW, 2, 1, 1, 0, 8, .3f, 1.2f, 0, .6f, 1500, 1.5f, .3f, 0, .5f, 0, 0, 0, {0}, {0}, 0, .9f),
  P(W_FLUTE, W_SINE, 1, 1, 2, .1f, 0, .25f, 1.6f, 0, .6f, 5000, 0, 0, 0, 0, 5, 12, .05f, {0}, {0}, 0, 1), P(BARS + 4, 0, 0, 1, 1, 0, 0, .002f, 3, 0, 1, 9000, 0, 0, 0, 0, 0, 0, 0, {0}, {0}, 0, 1) };
#include "mask_levels.h"
struct Masks { Ear *e; Synth *s; int g, t, held, mono, step, dir, spk; float lv, chord[EAR_V], idle, clock, per, hold, out; int nch, swing, latch, since, pend; };
FITS(Masks);
#define M STATE(Masks, SL_PLATE)
SI float loud(const Note *n) { return clampf(sqrt_(n->amp * 9), 0.35f, 1.05f); }
SI float tuned(float f) { /* to the nearest semitone of A = 440 */
    float s = f * 0.0022727273f; int o = 0; while (s < 1) { s *= 2; o--; } while (s >= 2) { s *= 0.5f; o++; }
    float n = 0, b = 9; for (int i = 0; i <= 12; i++) { float q = exp2_((float)i * 0.083333333f), d = absf(q - s); if (d < b) { b = d; n = q; } }
    return 440 * n * exp2_((float)o);
}
static void start(int g) {
    M = (struct Masks){ 0 }; M.g = g; M.t = mu_zone; M.e = ear_new(); M.s = sy_new(1); M.mono = -1; M.per = 6000; M.out = 0.012f;
    sy_patch(M.s, &patch[g][mu_zone], g == M_ORGAN ? MV_ROTOR : g == M_TAPE ? MV_TAPE : g == M_PAD || g == M_COSMOS || g == M_BASS ? MV_ENS : g == M_ARP ? MV_ENS : MV_TREM);
}
static void ctl(const float *k) {
    Synth *s = M.s; int g = M.g; float a = k[0], c = k[2];
    s->bright = expmap(k[3], 0.22f, 4.37f); s->motion = c;
    switch (g) {
    case M_ORGAN: s->drive = a * a; break;
    case M_TAPE: case M_PAD: s->attk = expmap(a, 0.25f, 4); s->ring = expmap(a, 0.5f, 2.6f); break;
    case M_KEYS: case M_BELLS: s->ring = expmap(a, 0.25f, 4); break;
    case M_LEAD: s->glide = a < 0.04f ? 0.5f : 0.012f * exp2_(4 - 6.5f * a); s->vibk = 2 * c; s->envk = 0.6f + 0.8f * a; s->motion = 0; break;
    case M_BASS: s->ring = expmap(a, 0.3f, 3.4f); s->envk = 2 * c; break;
    case M_ARP: s->ring = expmap(a, 0.4f, 2.7f); s->motion = 0.3f; M.latch = a > 0.5f; M.per = FS * 60 / (expmap(c, 70, 2.1f) * 2); mu_beat = 2 * M.per; break;
    default: M.hold = a > 0.93f ? 1e9f : expmap(a, 0.5f, 5.4f); s->tail = 3 + 6 * a; s->attk = 0.5f + 0.6f * a; s->rev = 0.8f + 0.5f * a; M.idle = expmap(1 - c, 0.25f, 5); break;
    }
    if (mu_held > 0.5f && g == M_COSMOS) M.hold = 1e9f;
    sy_ctl(s);
}
/* ---------- from notes to voices ---------- */
static void poly(void) {
    for (int i = 0; i < EAR_V; i++) {
        Note *n = &M.e->n[i]; SVoice *v = sy_get(M.s, i);
        if (n->on && n->fresh) sy_on(M.s, i, n->f, loud(n));
        else if (n->on && v) { v->tgt = n->f; if (v->age < 0.07f && loud(n) > v->vel) v->vel = loud(n); }
        else if (!n->on && v && v->gate) sy_off(M.s, i);
    }
}
static void mono(int lowest) {
    Note *n = M.e->n; int b = -1, hit = 0;
    for (int i = 0; i < EAR_V; i++) if (n[i].on) {
        hit |= n[i].fresh; if (b < 0) { b = i; continue; }
        if (lowest ? n[i].f < n[b].f * 0.97f : n[i].sal * (i == M.mono ? 1.25f : 1) > n[b].sal * (b == M.mono ? 1.25f : 1)) b = i;
    }
    if (b < 0) { if (M.mono >= 0) { sy_off(M.s, 0); M.mono = -1; } return; }
    SVoice *v = sy_get(M.s, 0);
    if (M.mono < 0 || !v || (hit && n[b].fresh)) { float was = v ? v->f : 0; v = sy_on(M.s, 0, n[b].f, loud(&n[b])); if (was > 0) v->f = was; }
    else { v->tgt = n[b].f; if (v->age < 0.07f && loud(&n[b]) > v->vel) v->vel = loud(&n[b]); }
    M.mono = b;
}
static void gather(void) { /* the chord under the hand, low to high, tuned; kept until the next one */
    int any = 0; for (int i = 0; i < EAR_V; i++) any |= M.e->n[i].fresh;
    if (any && !M.pend) M.pend = 12;
    if (M.pend && --M.pend == 0) {
        M.nch = 0; for (int i = 0; i < EAR_V; i++) if (M.e->n[i].on) { float f = tuned(M.e->n[i].f); int j = M.nch++; while (j > 0 && M.chord[j - 1] > f) { M.chord[j] = M.chord[j - 1]; j--; } M.chord[j] = f; }
        M.since = 0; M.held = 1;
    }
    int on = 0; for (int i = 0; i < EAR_V; i++) on |= M.e->n[i].on;
    if (on) M.since = 0; else M.since++;
}
static const signed char pat[8][8] = { { 0, 1, 2, 3, 4, 5, 6, 7 }, { 0, 1, 2, 3, 4, 3, 2, 1 }, { 0, 2, 1, 3, 2, 4, 3, 5 }, { 4, 3, 2, 1, 0, 1, 2, 3 }, { 0, -1, -1, 0, -1, -1, 0, -1 }, { 7, 5, 6, 4, 5, 3, 4, 2 }, { 0, 0, 5, 0, 1, 0, 6, 3 }, { 0, 4, 2, 5, 1, 4, 3, 6 } };
static void arp(void) {
    if (M.nch < 1 || (!M.latch && M.since > 30)) { M.clock = 0; M.step = 0; return; }
    M.clock -= 1; if (M.clock > 0) return;
    M.clock += M.per; int st = M.step++ & 7, n = pat[M.t][st]; if (M.t == 4) { /* rhythm chords: three against eight */
        if (n >= 0) for (int i = 0; i < M.nch && i < 4; i++) sy_on(M.s, i, M.chord[i], 0.8f); else for (int i = 0; i < 4; i++) sy_off(M.s, i);
        return;
    }
    int o = 0; while (n >= M.nch) { n -= M.nch; o++; } if (o > 2) o = 2;
    float f = M.chord[n] * (o == 2 ? 4.0f : o ? 2.0f : 1.0f); while (f > 2600) f *= 0.5f;
    M.dir = (M.dir + 1) & 3; sy_off(M.s, 10 + M.dir); sy_off(M.s, 10 + ((M.dir + 3) & 3)); sy_on(M.s, 10 + M.dir, f, st == 0 ? 1 : st & 1 ? 0.6f : 0.8f);
}
static void cosmos(void) {
    if (M.held) { /* a new chord: the old one lets go slowly while this one rises */
        M.held = 0; for (int i = 0; i < 6; i++) sy_off(M.s, i);
        for (int i = 0; i < M.nch && i < 4; i++) sy_on(M.s, i, M.chord[i], 0.8f);
        if (M.nch) sy_on(M.s, 5, M.chord[0] * (M.chord[0] > 130 ? 0.5f : 1), 0.7f);
    }
    if ((float)M.since * EAR_HOP / FS > M.hold && M.nch) { for (int i = 0; i < 6; i++) sy_off(M.s, i); M.nch = 0; }
}
static float run(float x) {
    int g = M.g;
    if (ear_tick(M.e, x)) {
        if (g == M_LEAD || g == M_BASS) mono(g == M_BASS);
        else if (g == M_ARP) gather();
        else if (g == M_COSMOS) { gather(); cosmos(); }
        else poly();
        M.out += 0.02f * (M.e->ref * level_[g][M.t] - M.out);
    }
    if (g == M_ARP) arp();
    if (g == M_COSMOS && M.nch && --M.spk < 0) { /* sparks: chord notes far above, now and then */
        M.spk = (int)(FS * M.idle * (0.4f + 1.2f * absf(noise()))); int i = (int)((0.5f + 0.5f * noise()) * ((float)M.nch - 0.01f)); float f = M.chord[i] * (noise() > 0 ? 4.0f : 2.0f); while (f > 2400) f *= 0.5f;
        const Patch *q = M.s->p; M.s->p = &spark[M.t]; M.dir ^= 1; sy_off(M.s, 20 + M.dir); sy_on(M.s, 20 + M.dir, f, 0.25f + 0.25f * absf(noise())); M.s->p = q;
    }
    return clampf(sy_tick(M.s, 0) * M.out, -2, 2);
}
#define START(n) static void s##n(void) { start(n); }
START(0) START(1) START(2) START(3) START(4) START(5) START(6) START(7) START(8)
#define FX(n) { s##n, ctl, run, 0, 8, 0, 0 }
const Effect mk_fx[9] = { FX(0), FX(1), FX(2), FX(3), FX(4), FX(5), FX(6), FX(7), FX(8) };
