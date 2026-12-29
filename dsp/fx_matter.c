/* SPDX-License-Identifier: MIT
 * Matter: the guitar makes real things vibrate. Nothing here is a recording or a synthesizer voice: strings are waves running along a
 * line, metal and glass are bundles of vibrations that each ring at their own pitch, pipes are columns of air, ice bends every sound
 * into a chirp. Several of them listen to which notes are played and tune themselves to them, so they are always in key.
 * A ring (how long it vibrates)  B mix  C force (how hard it is driven)  D colour  E which one of four */
#include "ear.h"
#include "space.h"
#include "matter_levels.h"
enum { M_SITAR, M_GRAND, M_BOWED, M_GLASS, M_GONG, M_PIPES, M_SKIN, M_ICE, M_WIND };
#define NS 48
#define NM 60
#define NA 100                       /* links in a chain of ice */
typedef struct { Delay d; float len, tgt, g, lp, in, last; } Str;
typedef struct { float a, b, cr, ci, f, w, o; } Mode;      /* the vibration, how it turns each sample, its pitch, how it is driven and heard */
typedef struct { int n; float amp, tgt, f, fg, t60, bend; } Body;
struct Matter {
    Ear *e; Space room; float ref, inv, env, fast, slow, dc, hp1, hp2, lp_, c1, tl, gl, gh, out, dout, buzz, wind, gust, bp1, bp2, bf, bq, nrg, nrg2, late, roomg, pre, dry; int g, z, n, turn, cool, strike, hit;
    float mem[6]; int old[6], clock; Body b[12]; int nb; Lfo l[3]; Delay in;
    struct { float ph, f, df, a, da; } drop[4]; int nd;
};
struct Mstr { Str s[NS]; }; struct Mmode { Mode m[NM]; }; struct Mice { float s[2][NA]; Delay d[2]; Biquad a, b, c, e, f; float fb[2], y, dy; int k; };
FITS(Matter); FITS(Mstr); FITS(Mmode); FITS(Mice);
#define M STATE(Matter, SL_SPRING)
#define ST STATE(Mstr, SL_DRIVE).s
#define MD STATE(Mmode, SL_DELAY).m
#define IC STATE(Mice, SL_MOD)
SI float rnd(void) { return 0.5f + 0.5f * noise(); }
SI float fade(float t60) { return 1 - 6.9078f / (FS * t60); }                  /* per sample; exp2_ is too coarse this close to one */
SI float semis(float s) { return exp2_(s * 0.08333333f); }
/* ---------- the things ---------- */
typedef struct { float lo, hi, t60, buzz, bright, det; } Strings;               /* the two octaves of each pair, seconds, curved bridge, damping of the highs, cents */
static const Strings str_[3][4] = {
    { { 1, 2, 5, 1.0f, .75f, 3 }, { .5f, 1, 11, 1.4f, .62f, 5 }, { 1, 1, 3, .25f, .45f, 9 }, { 1, 2, 5, 0, .9f, 6 } },                    /* sitar, tanpura, sarangi, twelve-string */
    { { 1, 1, 7, 0, .55f, 1 }, { 1, 1, 3.5f, .1f, .7f, 16 }, { 1, 1, 4, .12f, .95f, 4 }, { 1, 1, 18, 0, .3f, 3 } },                      /* grand, honky-tonk, dulcimer, cathedral */
    { { 1, 2, 9, 0, .5f, 4 }, { 1, 2, 5, .5f, .8f, 8 }, { 2, 4, 9, .15f, .95f, 3 }, { .5f, 1, 14, 0, .4f, 10 } } };                      /* breeze, storm, wires, cavern */
typedef struct { float r[5], w[5]; float att, t60, vib, beat, rough; } Solid;   /* pitches and loudnesses of the first five vibrations; seconds to wake up and to die */
static const Solid sol_[2][4] = {
    { { { 1, 3.93f, 9.6f, 2.01f, 5.5f }, { 1, .35f, .14f, .12f, .08f }, .16f, 5, 0, .4f, .10f }, { { 1, 2.0f, 3.0f, 4.0f, 5.0f }, { 1, .10f, .05f, .02f, .01f }, .10f, 1.2f, 1, 0, .04f },   /* vibraphone bars, singing saw */
      { { 1, 1.483f, 2.546f, 3.36f, 4.73f }, { .8f, .6f, .5f, .4f, .3f }, .30f, 7, .1f, 1, .35f }, { { 1, 2.756f, 5.404f, 8.933f, 1.51f }, { 1, .5f, .35f, .25f, .3f }, .20f, 6, .6f, 1.4f, .20f } },   /* cymbal edge, waterphone */
    { { { 1, 2.32f, 4.25f, 6.63f, 2.0f }, { 1, .16f, .08f, .04f, .06f }, .13f, 1.6f, .15f, .5f, .02f }, { { 1, 2.32f, 4.25f, 6.63f, 1.004f }, { .8f, .22f, .12f, .06f, .7f }, .24f, 4, 0, 2, .05f },  /* armonica, wine glasses */
      { { 1, 3.01f, 5.05f, 7.1f, 2.0f }, { 1, .14f, .07f, .03f, .02f }, .05f, .35f, .2f, 0, .55f }, { { 1, 2.71f, 5.2f, 8.4f, 11.6f }, { .8f, .6f, .4f, .3f, .2f }, .004f, 5, 0, 1, 0 } } };          /* blown bottles, crystal chimes */
static const float skin_[4][8] = { { 1, 2.0f, 3.01f, 4.0f, 5.03f, 2.52f, 6.1f, 1.02f }, { 1, 1.59f, 2.14f, 2.65f, 3.16f, 2.3f, 3.6f, 1.01f }, { 1, 1.59f, 2.14f, 2.30f, 2.65f, 2.92f, 3.5f, 3.6f }, { 1, 1.51f, 1.99f, 2.44f, 2.89f, 3.3f, 4.1f, 1.03f } }; /* tabla, talking drum, frame drum, water drum */
/* ---------- tuning to the player: the last six different notes ---------- */
static void learn(void) {
    Ear *e = M.e; M.clock++;
    for (int v = 0; v < EAR_V; v++) if (e->n[v].on && e->n[v].age == 14) {
        float f = e->n[v].f; while (f > 233) f *= 0.5f; while (f < 116.5f) f *= 2; int b = 0, hit = 0;
        for (int i = 0; i < 6; i++) { float q = f / M.mem[i]; if (q > 1.9f) q *= 0.5f; if (q < 0.53f) q *= 2; if (q > 0.975f && q < 1.026f) { M.old[i] = M.clock; M.mem[i] = f; hit = 1; break; } if (M.old[i] < M.old[b]) b = i; }
        if (!hit) { M.mem[b] = f; M.old[b] = M.clock; }
    }
}
static void ice_init(void) {
    static const short n[4][2] = { { 1500, 2130 }, { 640, 911 }, { 330, 470 }, { 3300, 4703 } }; for (int i = 0; i < 2; i++) dl_init(&IC.d[i], n[M.z][i]);
    bq_lp(&IC.a, 4600, 0.54f); bq_lp(&IC.b, 4600, 1.3f); IC.c = IC.a; IC.e = IC.b; bq_lp(&IC.f, 4300, 0.6f);
}
static void start(int g) {
    for (int i = SL_SPRING * MU_SLOT / 4; i < (SL_MOD + 1) * MU_SLOT / 4; i++) ((uint32_t *)(void *)mu_inst)[i] = 0;
    static const float open[6] = { 164.8f, 220, 146.8f, 196, 123.5f, 185 }; static const float rg[9] = { .16f, .22f, .35f, .4f, .3f, .35f, .18f, .45f, .4f };
    M.g = g; M.z = mu_zone; M.ref = 0.02f; M.inv = 50; M.roomg = rg[g]; for (int i = 0; i < 6; i++) M.mem[i] = open[i]; dl_init(&M.in, 256); sp_init(&M.room);
    if (g != M_GRAND && g != M_GONG && g != M_ICE) M.e = ear_new();
    if (g == M_SITAR || g == M_WIND) { M.n = 12; for (int i = 0; i < 12; i++) dl_init(&ST[i].d, 900); }
    if (g == M_GRAND) { M.n = 28; for (int i = 0; i < 28; i++) dl_init(&ST[i].d, (int)(FS / (110 * semis((float)i - 0.3f))) + 8); }
    if (g == M_PIPES) { M.n = 6; for (int i = 0; i < 6; i++) dl_init(&ST[i].d, 900); }
    if (g == M_BOWED || g == M_GLASS) { M.nb = 12; M.n = 60; }
    if (g == M_SKIN) { M.nb = 2; M.n = 16; M.b[0].f = M.b[1].f = 130; }
    if (g == M_GONG) {
        M.n = 48; for (int i = 0; i < 48; i++) { /* a plate has ever more vibrations the higher you look; a bowl only a few, in pairs that beat */
            static const float bowl[8] = { 1, 2.72f, 5.15f, 8.15f, 11.7f, 15.6f, 20.2f, 25.1f }, bell[8] = { .5f, 1, 1.19f, 1.5f, 2, 2.51f, 2.66f, 3.01f }; float q = (float)i, f, w;
            if (M.z == 1) { f = 132 * bowl[i & 7] * (1 + 0.0021f * (float)(i >> 3) * (1 + 0.3f * (float)(i & 7))); w = 1 / (1 + 0.5f * (float)(i & 7)); }
            else if (M.z == 3) { f = 196 * bell[i & 7] * (i >= 24 ? 1.335f : 1) * exp2_((float)((i >> 3) % 3)) * (1 + 0.001f * noise()); w = 1 / (1 + 0.12f * q); }
            else { f = (M.z ? 46 : 68) * exp2_(1.47f * (sqrt_(1 + 0.62f * q) - 1)) * (1 + 0.03f * noise()); w = 1 / (1 + 0.05f * q); }
            if (f > 11000) f = 11000 * (0.6f + 0.4f * rnd()); MD[i].f = f; MD[i].w = w * (noise() > 0 ? 1 : -1); MD[i].o = 1;
        }
    }
    if (g == M_ICE) ice_init();
}
static void turnto(Mode *m, float f, float t60) { float r = fade(t60), w = clampf(f, 10, 16000) / FS; m->cr = r * sin1(w + 0.25f); m->ci = r * sin1(w); }
static void ctl(const float *k) {
    int g = M.g, z = M.z; const float DT = CTL / FS; float ring = expmap(k[0], 0.25f, 4.0f), force = k[2]; if (mu_held > 0.01f) ring *= 1 + 20 * mu_held;
    if (M.fast > M.ref) M.ref += 0.02f * (M.fast - M.ref); else if (M.fast > 0.02f * M.ref && M.fast > 0.0008f) M.ref -= M.ref * DT * (M.fast < 0.15f * M.ref ? 0.2f : 0.03f);
    if (M.ref < 0.004f) M.ref = 0.004f;
    M.inv += 0.2f * (1 / M.ref - M.inv); M.dout = (M.ref * matter_level_[g][z] * exp2_(0.5f - force) - M.out) / CTL;
    M.hit = 0; if (M.cool > 0) M.cool--; else if (M.fast > 1.6f * M.slow + 0.08f * M.ref) { M.hit = 1; M.cool = 200; }
    float lv = clampf(M.fast * M.inv, 0, 1.5f); M.env += (lv > M.env ? 0.06f : 0.004f) * (lv - M.env); for (int i = 0; i < 3; i++) lfo_rand(&M.l[i], 0.35f + 0.4f * (float)i);
    float t = 2 * k[3] - 1; M.gl = exp2_(-1.3f * t); M.gh = exp2_(t < 0 ? 2.8f * t : 1.6f * t); M.c1 = pole(1100); sp_ctl(&M.room, 1.2f + 2.4f * k[0], expmap(k[3], 2600, 1.8f));
    if (g == M_SITAR || g == M_GRAND || g == M_WIND) {
        const Strings *s = &str_[g == M_SITAR ? 0 : g == M_GRAND ? 1 : 2][z]; if (M.e) learn();
        M.buzz = s->buzz * (0.3f + 1.4f * force); M.pre = g == M_WIND ? 0.35f : 0.5f + force;
        int from = 0, to = M.n; if (g == M_GRAND) { from = M.turn * 7; to = from + 7; if (++M.turn > 3) M.turn = 0; }
        for (int i = from; i < to; i++) {
            Str *q = &ST[i]; float f; if (g == M_GRAND) f = 110 * semis((float)i + (i & 1 ? 0.01f : -0.01f) * s->det); else f = M.mem[i >> 1] * (i & 1 ? s->hi : s->lo) * (1 + (i & 1 ? 0.00058f : -0.00058f) * s->det);
            float c = clampf(s->bright * (0.55f + 0.6f * k[3]), 0.12f, 0.97f), L = FS / f - (1 - c) / c - 0.5f; q->tgt = clampf(L, 3, (float)q->d.n - 4); if (q->len == 0) q->len = q->tgt; if (g == M_GRAND) q->len = q->tgt; else q->len += 0.02f * (q->tgt - q->len);
            float t60 = s->t60 * ring * (f > 300 ? sqrt_(300 / f) : 1); q->g = exp2_(-9.96578f / (f * t60)); if (q->g > 0.99995f) q->g = 0.99995f; q->in = sqrt_(1 - q->g * q->g) * (g == M_GRAND ? (i & 1 ? -1.0f : 1.0f) : i & 2 ? -1.0f : 1.0f); q->last = c;
        }
        if (g == M_WIND) { static const float base[4] = { .10f, .35f, .16f, .14f }, fc[4] = { 700, 1100, 2600, 420 }; M.gust = (base[z] * (0.25f + 1.5f * force) * (0.65f + 0.6f * M.l[0].b * (1 - M.l[0].ph) + 0.6f * M.l[0].v) + (0.4f + 1.6f * force) * M.env); M.nrg += M.env > 0.12f ? 0.02f * (1 - M.nrg) : -M.nrg * DT / (1.5f * ring); M.gust *= M.nrg; if (M.gust < 0) M.gust = 0; /* the wind rises when you play and dies down after you */ M.wind += 0.03f * (M.gust - M.wind);
            float w = clampf(fc[z] * exp2_(1.4f * M.l[1].v + 0.9f * M.env), 100, 7000) / FS; M.bf = 2 * sin1(0.5f * w); M.bq = 0.45f; }
    }
    if (g == M_PIPES) { /* pipes standing in water: the level sways, the column of air gets longer and shorter; bubbles rise */
        learn(); static const float ln[4] = { 1, .5f, 1, 2 }, br[4] = { .35f, .12f, .25f, .5f }, sway[4] = { .002f, .03f, .006f, .05f }; M.pre = 0.25f + 0.5f * force; M.wind = br[z] * (0.3f + 1.6f * force) * clampf(M.env, 0, 1);
        for (int i = 0; i < 6; i++) { Str *q = &ST[i]; float f = M.mem[i] * ln[z] * (1 + sway[z] * (1 + 2 * force) * lerp(M.l[i % 3].v, 1.5f * M.env, z == 1 ? 0.5f : 0.1f)), c = clampf(0.25f + 0.5f * k[3], 0.1f, 0.9f), L = (z == 2 ? 0.5f : 1) * FS / f - (1 - c) / c - 0.5f; q->tgt = clampf(L, 4, 890); if (q->len == 0) q->len = q->tgt; q->len += 0.03f * (q->tgt - q->len);
            q->g = (z == 2 ? -1.0f : 1.0f) * clampf(exp2_(-9.96578f / (f * 0.45f * ring)), 0, 0.996f); q->in = sqrt_(1 - q->g * q->g); q->last = c; }
        float rate = (z == 3 ? 9 : z == 1 ? 4 : 1.5f) * force * M.env; if ((M.hit && rnd() < force + (z == 3 ? .5f : 0)) || rnd() < rate * DT) { M.nd = (M.nd + 1) & 3; float f = expmap(rnd(), 380, 2.3f); M.drop[M.nd].f = f / FS; M.drop[M.nd].df = f / FS * 9 / FS; M.drop[M.nd].a = 0.5f * (0.4f + 0.6f * rnd()) * clampf(M.env + 0.2f, 0, 1); M.drop[M.nd].da = exp2_(-9.96578f / (FS * 0.09f * (0.6f + rnd()))); M.drop[M.nd].ph = 0; }
    }
    if (g == M_BOWED || g == M_GLASS) {
        const Solid *s = &sol_[g == M_GLASS][z]; float vb = sin1(M.tl += 5.1f * DT); if (M.tl > 1) M.tl -= 1; M.late = s->rough * (0.3f + 1.4f * force);
        for (int v = 0; v < EAR_V; v++) { /* two bodies per ear slot: the old note rings on while the new one wakes */
            Note *n = &M.e->n[v]; Body *a = &M.b[v], *o = &M.b[v + 6];
            int on = n->on && (s->att > 0.01f || n->age >= 5 || a->n == 1);          /* a chime cannot take a wrong note back: wait 15 ms to be sure */
            if (on && a->n != 1 && s->att < 0.01f) for (int j = 0; j < EAR_V; j++) if (j != v && M.e->n[j].on && M.e->n[j].amp > n->amp && absf(M.e->n[j].f / n->f - 1) < 0.13f) on = 0; /* the splash of a pick beside a louder note */
            if (on && a->n != 1) { Body tmp = *o; *o = *a; *a = tmp; for (int i = 0; i < 5; i++) { Mode q = MD[v * 5 + i]; MD[v * 5 + i] = MD[(v + 6) * 5 + i]; MD[(v + 6) * 5 + i] = q; } a->n = 1; a->f = n->f; a->fg = n->f; a->t60 = 0; a->bend = 1; o->tgt = 0; o->n = 2; }
            else if (on && absf(n->f / a->fg - 1) > 0.04f) a->n = 0;          /* another note in this slot: swap at the next tick */
            if (on) { a->fg += 0.05f * (n->f - a->fg); a->tgt = clampf(n->amp * 2.2f, 0.12f, 1.2f) * (0.45f + 0.8f * M.env); if (!n->fresh) a->bend = 0; else if (a->bend == 0) { a->bend = 1; a->t60 = 0; } } else { a->n = 0; a->tgt = 0; }
        }
        int first = M.turn * 3; if (++M.turn > 3) M.turn = 0;
        for (int v = first; v < first + 3; v++) {
            Body *b = &M.b[v]; if (b->fg < 20) continue; float sum = 0, best = b->fg, fold = g == M_GLASS ? (best < 220 ? 2.0f : 1.0f) : 1; int sing = b->tgt > 0;
            for (int i = 0; i < 5; i++) {
                Mode *m = &MD[v * 5 + i]; float a = sqrt_(m->a * m->a + m->b * m->b), want = b->tgt * s->w[i] * (i ? 0.6f + 0.9f * force : 1), tt = s->t60 * ring / (1 + 0.35f * (float)i), f = b->fg * fold * s->r[i] * (1 + 0.004f * s->vib * vb * (0.4f + force) + 0.0009f * s->beat * M.l[i % 3].v);
                if (f > 15000) want = 0;
                float r = fade(tt); if (sing && s->att > 0.01f && a < want) r = exp2_(clampf(3 * (want - a) / (want + 0.01f), 0, 1) * 5 / (FS * s->att * (1 + 0.4f * (float)i))); /* rubbing feeds it until it is as loud as it should be */
                float w = f / FS; m->cr = r * sin1(w + 0.25f); m->ci = r * sin1(w); m->w = sing ? (s->att < 0.01f ? 0 : 0.0016f * s->w[i]) : 0; m->o = 1; sum += a;
                if (b->t60 == 0 && s->att < 0.01f && sing) { m->a += 0.8f * s->w[i] * (0.4f + 0.7f * clampf(M.env, 0, 1.2f)) * (i ? 0.6f + 0.9f * force : 1); }                                     /* a chime is struck, not rubbed */
            }
            if (sing) b->t60 = 1; b->amp = sum;
        }
    }
    if (g == M_GONG) { /* the harder it is hit, the more the energy climbs into the high vibrations, and the pitch sinks and recovers */
        M.pre = 0.3f + 1.5f * force; M.nrg2 += 0.02f * (clampf(M.nrg, 0, 4) - M.nrg2); M.late += (M.nrg2 > M.late ? 0.004f : 0.0012f) * (M.nrg2 - M.late); static const float tt[4] = { 7, 14, 3.5f, 9 }, sag[4] = { .012f, .001f, .05f, .001f };
        int from = M.turn * 12; if (++M.turn > 3) M.turn = 0; for (int i = from; i < from + 12; i++) { Mode *m = &MD[i]; turnto(m, m->f * (1 - sag[z] * M.nrg2 * (0.3f + force)), tt[z] * ring / (1 + m->f * (z == 2 ? 0.0012f : 0.0005f))); m->o = 0.12f * absf(m->w); }
    }
    if (g == M_SKIN) {
        static const float up[4] = { .10f, .45f, .04f, -.30f }, tt[4] = { .55f, .5f, .9f, .6f }; float low = 0; for (int v = 0; v < EAR_V; v++) if (M.e->n[v].on && (low == 0 || M.e->n[v].f < low)) low = M.e->n[v].f;
        if (M.hit) { M.turn ^= 1; Body *b = &M.b[M.turn]; b->amp = clampf(0.35f + 0.8f * M.fast * M.inv, 0.3f, 1.3f); b->bend = 1; b->f = M.b[!M.turn].f; b->n = 0; for (int i = 0; i < 8; i++) { Mode *m = &MD[M.turn * 8 + i]; m->a *= 0.3f; m->b = m->b * 0.3f + b->amp / (1 + 0.55f * (float)i * (1.25f - force) * 1.6f) * (i & 1 ? -1.0f : 1.0f); } M.late = 1; }
        for (int v = 0; v < 2; v++) { Body *b = &M.b[v]; if (v == M.turn && low > 0 && ++b->n < 700) { float f = low; while (f > 330) f *= 0.5f; b->f += 0.05f * (f - b->f); } b->bend *= z == 1 ? 0.9985f : 0.992f; float bn = 1 + up[z] * (0.3f + 1.2f * force) * (z == 1 ? clampf(M.env, 0, 1) : b->bend); for (int i = 0; i < 8; i++) { turnto(&MD[v * 8 + i], b->f * skin_[z][i] * bn, tt[z] * ring / (1 + 0.45f * (float)i)); MD[v * 8 + i].o = 0.5f; MD[v * 8 + i].w = 0.004f; } }
        M.late *= 0.90f;
    }
    if (g == M_ICE) { static const float t6[4] = { 1.4f, 2.2f, 2.0f, 2.6f }; for (int i = 0; i < 2; i++) IC.fb[i] = clampf(exp2_(-9.96578f * ((float)IC.d[i].n + 500) / (0.25f * FS * t6[z] * ring)), 0, 0.93f); M.pre = 0.4f + 1.2f * force; M.bf = -(0.52f + 0.32f * force); }
}
static float strings(float x) {
    float y = 0; x *= M.pre; if (M.g == M_WIND) { float n = noise() * M.wind; M.bp1 += M.bf * M.bp2; float h = n - M.bp1 - M.bq * M.bp2; M.bp2 += M.bf * h; x += 1.6f * M.bp2; }
    if (M.buzz <= 0) { for (int i = 0; i < M.n; i++) { Str *s = &ST[i]; float w; s->lp += s->last * (dl_lin(&s->d, s->len) - s->lp); w = s->lp * s->g; dl_push(&s->d, w + s->in * x); y += i & 1 ? w : -w; } return y; }
    for (int i = 0; i < M.n; i++) {
        Str *s = &ST[i]; float L = s->len; { float u = s->lp; u = u > 0 ? u : 0; L -= M.buzz * 0.055f * L * u / (0.35f + u); } /* the string wraps around the curved bridge as it swings: shorter one way, never the other */
        float v = dl_lin(&s->d, L < 2 ? 2 : L); s->lp += s->last * (v - s->lp); float w = s->lp * s->g; dl_push(&s->d, clampf(w + s->in * x, -6, 6)); y += i & 1 ? w : -w;
    }
    return y;
}
static float modes(float x) {
    float y = 0; for (int i = 0; i < M.n; i++) { Mode *m = &MD[i]; float a = m->a * m->cr - m->b * m->ci + m->w * x; m->b = m->a * m->ci + m->b * m->cr; m->a = a; y += a * m->o; } return y;
}
static float run(float x) {
    float a = absf(x), y = 0; M.fast += (a > M.fast ? 0.03f : 0.0011f) * (a - M.fast); M.slow += 0.0009f * (M.fast - M.slow);
    if (M.e) ear_tick(M.e, x);
    M.hp1 += 0.009f * (x - M.hp1); x = clampf((x - M.hp1) * M.inv, -3, 3);
    switch (M.g) {
    case M_SITAR: { /* the guitar's own strings run over the same curved bridge */
        dl_push(&M.in, x); float u = x > 0 ? x : 0, d = dl_lin(&M.in, 3 + 34 * M.buzz * u / (0.5f + u)); d -= lp1(&M.hp2, d, 0.045f); y = strings(x + 0.5f * d) + 0.55f * d * (M.buzz > 0.01f); break; }
    case M_GRAND: case M_WIND: y = strings(x); break;
    case M_BOWED: case M_GLASS: { float n = noise(); M.bp1 += 0.28f * (n - M.bp1); M.bp2 += 0.05f * (M.bp1 - M.bp2); n = M.bp1 - M.bp2; y = modes(x + 1.5f * n * M.env); y += M.late * n * clampf(M.env, 0, 1) * (0.08f + 0.9f * absf(y)); break; }
    case M_GONG: {
        x *= M.pre; y = 0; float up = 0; int half = M.z == 0 || M.z == 2 ? 14 : 99, i = 0; float h = M.dry; /* what climbed: the product of everything already ringing */
        for (; i < 48; i++) { Mode *m = &MD[i]; float in = (i < half ? x : 0.35f * x + h) * m->w * 0.05f, b = m->a * m->cr - m->b * m->ci + in; m->b = m->a * m->ci + m->b * m->cr; m->a = b; float o = b * (i < half ? 1.0f : 1.6f); y += o; if (i < half) up += b; }
        if (M.z == 0 || M.z == 2) M.dry = clampf(1.8f * M.late * up * up * (up > 0 ? 1 : -1) + 0.8f * M.late * M.late * noise() * clampf(absf(up), 0, 1), -2, 2); M.nrg += 0.001f * (4 * up * up + (M.z & 1 ? y * y : 0) - M.nrg); break; }
    case M_PIPES: {
        float n = noise(); M.bp1 += 0.2f * (n - M.bp1); M.bp2 += 0.02f * (M.bp1 - M.bp2); y = strings(x * M.pre * 1.0f + M.wind * 1.5f * (M.bp1 - M.bp2)) + 0.25f * M.wind * (M.bp1 - M.bp2);
        for (int i = 0; i < 4; i++) if (M.drop[i].a > 0.001f) { M.drop[i].ph += M.drop[i].f; if (M.drop[i].ph > 1) M.drop[i].ph -= 1; M.drop[i].f += M.drop[i].df; M.drop[i].a *= M.drop[i].da; y += 1.4f * M.drop[i].a * sin1(M.drop[i].ph); }
        break; }
    case M_SKIN: y = modes(x); y += 0.5f * M.late * (M.bp1 += 0.3f * (noise() - M.bp1)); break;
    default: { /* ice: stiff things carry high sounds faster than low ones. Two long chains, at a quarter of the speed */
        float l = bq(&IC.b, bq(&IC.a, x * M.pre)); if (++IC.k == 4) { IC.k = 0; float o = 0; for (int i = 0; i < 2; i++) { float e = dl_read(&IC.d[i], IC.d[i].n), s = l + IC.fb[i] * e, *q = IC.s[i], c = M.bf; for (int j = 0; j < NA; j++) { float r = c * s + q[j]; q[j] = s - c * r; s = r; } dl_push(&IC.d[i], sat(s)); o += i ? -s : s; } IC.dy = 4 * o; } else IC.dy = 0;
        y = bq(&IC.f, bq(&IC.e, bq(&IC.c, IC.dy))); break; }
    }
    y -= M.dc += 0.002f * (y - M.dc); y = (1 - 0.35f * M.roomg) * y + 1.4f * M.roomg * sp_tick(&M.room, y);
    M.lp_ += M.c1 * (y - M.lp_); y = M.lp_ * M.gl + (y - M.lp_) * M.gh; M.out += M.dout; return clampf(y * M.out, -2, 2);
}
#define START(n) static void s##n(void) { start(n); }
START(0) START(1) START(2) START(3) START(4) START(5) START(6) START(7) START(8)
#define FX(n) { s##n, ctl, run, 0, 4, 0, 0 }
const Effect ma_fx[9] = { FX(0), FX(1), FX(2), FX(3), FX(4), FX(5), FX(6), FX(7), FX(8) };
