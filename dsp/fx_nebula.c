/* Nebula: a cloud machine. The input is recorded all the time; up to ten overlapping fragments ("grains") replay it
 * transposed, backwards, scattered or gliding, and pour into a deep reverb that can be made to last for ever.
 * k[0] SUSTAIN (the last tenth: endless)  k[1] MIX  k[2] MOTION (still .. wild)  k[3] COLOUR (dark .. bright)  k[4] WORLD
 * Grains are never recorded again, so no interval ever stacks up on itself. */
#include "mu_core.h"
enum { N_STRINGS, N_ORGAN, N_STARS, N_REWIND, N_ABYSS, N_WORMHOLE, N_SHATTER, N_AURORA, N_COUNT };
#define NB_N 65536                  /* 1.49 s, 16 bit; a power of two so that positions wrap by themselves */
#define NB_G 10
#define NB_L 8
typedef struct { uint32_t pos; int32_t inc, dinc; float p, dp, a, sh; } Grain;
typedef struct {
    float size, voices, spray, detune, rev; /* s, overlap, s, cents, chance of a backwards grain */
    float swell, rise;              /* how much the pick attack is hidden; seconds until it is back */
    float drive, feed, grains, tank, level; /* dry signal into the reverb; loudness of grains and reverb */
    signed char iv[8];              /* semitones; more copies = more often */
} World;
static const World world[N_COUNT] = {
    /* STRINGS   a bowed section: slow attack, close detuning, a little octave above and below */
    { .34f, 7, .16f, 13, 0,     1, .55f,   1.2f, .20f, .55f, .60f, 1.75f, { 0, 0, 0, 0, 0, 12, 0, -12 } },
    /* ORGAN     drawbars: octaves and fifths, steady */
    { .28f, 8, .05f, 3, 0,      .75f, .12f, 1.6f, .15f, .75f, .40f, 1.15f, { -12, 0, 0, 7, 12, 12, 19, 24 } },
    /* STARS     sparse, short, high, pentatonic */
    { .11f, 2.2f, .75f, 4, .15f, .3f, .05f, 1.0f, .35f, .80f, .75f, .68f, { 12, 12, 19, 24, 7, 14, 24, 0 } },
    /* REWIND    everything returns backwards */
    { .48f, 4, .12f, 5, 1,      .5f, .10f,  1.0f, .10f, .85f, .45f, 1, { 0, 0, 0, 0, 12, 0, 0, 12 } },
    /* ABYSS     one and two octaves down through a hot stage */
    { .42f, 6, .10f, 8, .1f,    .6f, .25f,  5.0f, .10f, .70f, .60f, 1, { -12, -12, -12, -24, 0, -12, -24, -5 } },
    /* WORMHOLE  each grain slides up or down as it plays */
    { .50f, 5, .25f, 6, .25f,   .5f, .15f,  1.2f, .15f, .65f, .65f, .85f, { 0, 0, 0, 12, 0, -12, 0, 7 } },
    /* SHATTER   a moment is caught and repeated in time, jumping octaves */
    { .10f, 1, .30f, 0, .2f,    0, .05f,    1.8f, .05f, .95f, .30f, .88f, { 0, 0, 12, 0, -12, 0, 12, 7 } },
    /* AURORA    slow chord changes drift over whatever you hold */
    { .45f, 8, .20f, 9, .1f,    .9f, .40f,  1.1f, .15f, .60f, .60f, 1.45f, { 0 } },
};
/* Aurora's chords, all friendly to major and minor alike: octaves, fifths, fourths, ninths */
static const signed char sky[6][4] = { { 0, 7, 12, 19 }, { 0, 5, 12, 17 }, { -12, 0, 7, 14 }, { 0, 12, 19, 24 }, { -12, -5, 0, 7 }, { 0, 7, 14, 12 } };
struct Neb {
    int16_t *b; uint32_t w; Grain g[NB_G]; int next, turn, chord, rep, step, cool, duck; uint32_t base; float ivl, chordt;
    float hp, fast, slow, sg, quiet, size, voices, spray, detune, rev, sw, rise, dr, idr, gg, tg, fd, hold, lev, mot;
    Delay in[4], l[NB_L], ap[NB_L]; Lfo m[4], sweep; Biquad lp1, lp2; float d[NB_L], lo[NB_L], gn[NB_L], cd, lc, dep, norm, bass, slow2;
};
FITS(Neb);
#define N STATE(Neb, SL_NEBULA)
static const short nb_len[NB_L] = { 2473, 2767, 3217, 3557, 3907, 4139, 4409, 4691 }, nb_ap[NB_L] = { 337, 379, 421, 463, 509, 557, 601, 653 };
SI float rnd(void) { return 0.5f + 0.5f * noise(); }
SI float semis(float s) { return exp2_(s * 0.08333333f); }

static void neb_init(void) {
    static const short in[4] = { 241, 397, 613, 887 };
    uint32_t *p = (uint32_t *)(void *)&N; for (unsigned i = 0; i < sizeof N / 4; i++) p[i] = 0;
    N.b = (int16_t *)(void *)mu_alloc(NB_N / 2);
    for (int i = 0; i < 4; i++) { dl_init(&N.in[i], in[i]); N.m[i].ph = 0.25f * (float)i; }
    for (int i = 0; i < NB_L; i++) { dl_init(&N.l[i], nb_len[i] + 40); dl_init(&N.ap[i], nb_ap[i]); }
    N.next = 400; N.cool = 0; N.size = world[mu_zone].size * FS; N.voices = world[mu_zone].voices;
}
static void neb_ctl(const float *k) {
    const World *t = &world[mu_zone]; float m = k[2], g2 = 0;
    N.mot = m;
    N.size = t->size * FS * (mu_zone == N_STARS ? 1.3f - 0.7f * m : mu_zone == N_WORMHOLE ? 1.25f - 0.6f * m : 1.15f - 0.3f * m);
    N.voices = mu_zone == N_STARS ? 1.2f + 3.0f * m : t->voices;
    N.spray = t->spray * FS * (0.25f + 1.1f * m); N.detune = t->detune * (0.35f + 1.3f * m + (m > 0.8f ? 8 * (m - 0.8f) : 0));
    N.rev = t->rev * (mu_zone == N_REWIND ? 1 : 2 * m); N.sw = t->swell; N.rise = CTL / (t->rise * FS);
    N.dr = t->drive; N.idr = 1 / (0.35f + 0.65f * t->drive);
    N.gg = t->grains * t->level; N.tg = lerp(t->tank, 0.62f, clampf((k[0] - 0.88f) * 12.5f, 0, 1)) * t->level; N.fd = t->feed;
    if (mu_zone == N_AURORA) { N.chordt += CTL / FS; if (N.chordt > 7.0f - 5.0f * m) { N.chordt = 0; N.chord += 1 + (int)(rnd() * 4.99f); if (N.chord > 5) N.chord -= 6; } }
    /* attack hider: a new note pulls the level down at once, then it swells back in */
    if (N.cool > 0) N.cool--;
    if (N.fast > 2.0f * N.slow + 0.004f && !N.cool) { N.cool = 330; N.duck = 14; }
    if (N.duck > 0) { N.duck--; N.sg *= 0.72f; } else if (N.fast > 0.0015f) N.sg += N.rise * (1.25f - N.sg); else N.sg *= 0.999f;
    N.sg = clampf(N.sg, 0, 1);
    /* reverb. Towards endless the loop stops losing anything; a level guard lets old layers sink under new ones */
    float z = clampf((k[0] - 0.88f) * 12.5f, 0, 1); if (mu_held > z) z = mu_held;
    float t60 = expmap(clampf(k[0] * 1.12f, 0, 1), 1.0f, 4.0f); N.hold = z;
    float top = 0.30f - 0.14f * clampf(40 * N.slow, 0, 1); /* left alone, the sound holds; while you play, room is made */
    float guard = N.lev > top ? clampf(1 - 0.25f * (N.lev - top), 0.9f, 1) : 1;
    for (int i = 0; i < NB_L; i++) { float n = nb_len[i] + nb_ap[i], g = exp2_(-9.96578f * n / (FS * t60)); g2 += g * g * 0.125f; N.gn[i] = lerp(g, 0.99995f, z) * guard; }
    N.norm = lerp(sqrt_(1.0f - g2), 0.30f, z);
    N.cd = lerp(pole(expmap(k[3], 2200, 2.4f)), 1, z); N.lc = 0.05f * (1 - z);
    N.dep = (6 + 12 * m) * (1 - z);
    for (int i = 0; i < 4; i++) lfo_rand(&N.m[i], (0.5f + 0.9f * m) * (1.0f + 0.17f * (float)i));
    /* colour: a slow filter over everything; motion makes it breathe, and so does your playing */
    lfo_rand(&N.sweep, 0.12f + 0.5f * m);
    float hz = clampf(expmap(k[3], 420, 5.1f) * exp2_(1.3f * m * N.sweep.v + 1.2f * clampf(4 * N.fast, 0, 1) * (1 - k[3])), 200, 15000);
    bq_lp(&N.lp1, hz, 0.54f); bq_lp(&N.lp2, hz, mu_zone == N_ABYSS ? 1.7f : 1.15f);
    N.bass = k[3] > 0.6f ? pole(20 + 600 * (k[3] - 0.6f)) : pole(20);
}
static void neb_spawn(void) {
    const World *t = &world[mu_zone]; Grain *g = &N.g[N.turn]; if (++N.turn >= NB_G) N.turn = 0; /* no % in this file: it compiles to a 64-bit multiply, which this chip gets wrong next to 16-bit loads */
    float L = N.size, r, r1, back = 8 + N.spray * rnd() * rnd(), amp = 1.42f / sqrt_(N.voices), every = L / N.voices; int s;
    if (mu_zone == N_SHATTER) { /* catch a moment, repeat it on a grid, then catch the next */
        static const int grid[5] = { 7350, 11025, 5512, 3675, 2756 };
        if (N.rep <= 0) { N.rep = 2 + (int)(rnd() * (1 + 5 * N.mot)); N.step = grid[(int)(rnd() * (2 + 2.99f * N.mot))]; N.base = N.w - (uint32_t)N.step; }
        N.rep--; every = (float)N.step; L = 0.96f * every; amp = 1;
        s = rnd() < 0.15f + 0.85f * N.mot ? t->iv[(int)(rnd() * 7.99f)] : 0;
        r = r1 = semis((float)s); if (rnd() < N.rev) { r = r1 = -r; }
        /* from the caught moment onwards; faster grains just reach further, never past what has been recorded */
        back = (float)(int32_t)(N.w - N.base); if (r > 1 && back < (r - 1) * L + 8) back = (r - 1) * L + 8; if (r < 0) back = clampf(back - L, 8, 60000);
        g->sh = 9;
    } else {
        s = mu_zone == N_AURORA ? sky[N.chord][(int)(rnd() * 3.99f)] : t->iv[(int)(rnd() * 7.99f)];
        r = semis((float)s + 0.01f * N.detune * noise()); r1 = r;
        if (mu_zone == N_WORMHOLE) r1 = r * semis((noise() > -0.2f ? 1.0f : -1.0f) * (0.6f + 13 * N.mot * N.mot));
        float top = r > r1 ? r : r1; if (top > 1) back += (top - 1) * L;
        if (rnd() < N.rev) { r = -r; r1 = -r1; back = 8 + 0.3f * N.spray * rnd(); }
        amp *= s >= 19 ? 0.55f : s >= 12 ? 0.75f : s <= -24 ? 1.15f : 1; every *= 0.7f + 0.6f * rnd();
        g->sh = mu_zone == N_STARS ? 1.8f : 1;
    }
    float low = r < r1 ? r : r1, end = back + (low < 1 ? (1 - low) * L : 0); if (end > 65000) { back -= end - 65000; if (back < 8) { back = 8; L *= 0.5f; } }
    g->pos = (N.w - (uint32_t)(int)back) << 16; g->inc = (int32_t)(r * 65536.0f); g->dinc = (int32_t)((r1 - r) * 65536.0f / L); g->p = 0; g->dp = 1 / L; g->a = amp;
    N.next = (int)every; if (N.next < 200) N.next = 200;
}
static float neb_tick(float x) {
    float a = absf(x), y = 0, v[NB_L], w = 0;
    N.hp += 0.0085f * (x - N.hp); x -= N.hp;
    N.fast += (a > N.fast ? 0.03f : 0.0012f) * (a - N.fast); N.slow += (a > N.slow ? 0.0012f : 0.0006f) * (a - N.slow);
    N.quiet += 0.004f * (N.sg - N.quiet); x *= 1 - N.sw * (1 - N.quiet);
    if (N.dr != 1) x = sat(N.dr * x) * N.idr;
    N.b[N.w & (NB_N - 1)] = (int16_t)(clampf(x, -1.99f, 1.99f) * 16383.0f); N.w++;
    if (--N.next <= 0) neb_spawn();
    for (int i = 0; i < NB_G; i++) {
        Grain *g = &N.g[i]; if (g->a == 0) continue;
        uint32_t q = g->pos >> 16; float f = (float)(g->pos & 0xFFFFu) * 1.5258789e-5f;
        float s = hermite(N.b[(q - 1) & (NB_N - 1)], N.b[q], N.b[(q + 1) & (NB_N - 1)], N.b[(q + 2) & (NB_N - 1)], f);
        float e = 4 * g->p * (1 - g->p) * g->sh; if (e > 1) e = 1;
        y += s * g->a * e * e * (3 - 2 * e);
        g->pos += (uint32_t)g->inc; g->inc += g->dinc; g->p += g->dp; if (g->p >= 1) g->a = 0;
    }
    y *= 6.1039e-5f;
    float in = y + N.fd * x; for (int i = 0; i < 4; i++) in = ap_tick(&N.in[i], in, 0.68f);
    in *= 1 - 0.55f * N.hold;
    for (int i = 0; i < NB_L; i++) {
        /* odd lines and, when endless, all lines are read at whole samples: nothing is lost */
        v[i] = i & 1 || N.dep == 0 ? dl_read(&N.l[i], nb_len[i] + (i & 1 ? 0 : 20)) : dl_lin(&N.l[i], (float)(nb_len[i] + 20) + N.dep * lfo_tick(&N.m[i >> 1]));
        v[i] = lp1(&N.d[i], v[i], N.cd); v[i] -= N.lc * lp1(&N.lo[i], v[i], 0.013f);
        v[i] = ap_tick(&N.ap[i], v[i] * N.gn[i], 0.5f); w += (i & 2) ? -v[i] : v[i];
    }
    for (int s = 1; s < NB_L; s <<= 1) for (int i = 0; i < NB_L; i++) if (!(i & s)) { float p = v[i], b = v[i | s]; v[i] = p + b; v[i | s] = p - b; }
    for (int i = 0; i < NB_L; i++) dl_push(&N.l[i], 0.35355339f * v[i] + ((i & 1) ? -in : in));
    w *= N.norm; a = absf(w); N.lev += (a > N.lev ? 0.001f : 0.0002f) * (a - N.lev);
    y = bq(&N.lp2, bq(&N.lp1, N.gg * y + N.tg * w));
    return y - lp1(&N.slow2, y, N.bass);
}
const Effect fx_nebula = { neb_init, neb_ctl, neb_tick, 0, N_COUNT, 0, 0 };
