/* SPDX-License-Identifier: MIT
 * 96 pairs of resonators listen between 72 Hz and 3 kHz at a quarter of the sample rate. In each pair the second filter's phase lag
 * against the first gives the exact frequency of whatever is inside, long before a cycle count or an FFT could. Neighbours that agree
 * mark a partial. Then the partials are explained by as few notes as possible: take the strongest harmonic family, remove what one
 * string would account for, look again. */
#include "ear.h"
#define EFS (FS / 4)
#define PI2 6.2831853f
static const float fir[11] = { -0.00014f, -0.00148f, -0.00475f, -0.00849f, -0.00782f, 0.00459f, 0.03441f, 0.08059f, 0.13290f, 0.17478f, 0.19083f };
#ifndef E_THR
#define E_THR 0.3f
#define E_NB 1.6f
#define E_FL 0.6f
#define E_KEEP 0.12f
#define E_OWN 0.35f
#endif
Ear *ear_new(void) {
    Ear *e = (Ear *)(void *)mu_alloc((int)(sizeof(Ear) / 4)); float f = 72;
    e->k1 = e->k2 = 0;
    for (int k = 0; k < EAR_B; k++) {                       /* low filters run at half and quarter speed: nothing there changes faster */
        float hz = EFS; if (f < 330) { hz = EFS / 4; e->k1 = e->k2 = k + 1; } else if (f < 720) { hz = EFS / 2; e->k2 = k + 1; }
        float hb = 5 + f * 0.025f, b = PI2 * hb / hz, r = exp2_(-1.442695f * b);
        e->fc[k] = f; e->b[k] = hb; e->pr[k] = r * sin1(f / hz + 0.25f); e->pi[k] = r * sin1(f / hz); e->g[k] = 1 - r; f += hb;
    }
    e->strike = 10000; e->ref = 0.012f; e->gain = 20; return e;
}
typedef struct { float f, a, r; } Part;
static const float hw[8] = { 1, .85f, .7f, .55f, .45f, .35f, .3f, .25f };
static void decide(Ear *e) {
    Part p[40]; int np = 0; float top = 0, quiet = 1e-4f * e->loud * e->loud + 1e-9f;
    for (int k = 0; k < EAR_B; k++) {
        float br = e->br[k], bi = e->bi[k], p2 = br * br + bi * bi;
        if (p2 < quiet) { e->fi[k] = e->fc[k]; e->am[k] = 0; continue; }
        float re = e->ar[k] * br + e->ai[k] * bi, im = e->ai[k] * br - e->ar[k] * bi; if (re < 0.5f * p2) re = 0.5f * p2;
        float d = clampf(im / re, -3, 3); e->fi[k] += 0.75f * (e->fc[k] + d * e->b[k] - e->fi[k]);
        e->am[k] = 2 * sqrt_(p2) * (1 + d * d);          /* as loud as the partial itself, wherever it sits in the band */
    }
    for (int k = 0; k + 1 < EAR_B && np < 40; k++) {
        float a = e->fi[k] - e->fc[k], b = e->fi[k + 1] - e->fc[k + 1];
        if (a >= 0 && b < 0 && e->am[k] > 0 && e->am[k + 1] > 0 && absf(e->fi[k] - e->fi[k + 1]) < 0.9f * e->b[k]) {
            float t = a / (a - b); Part q = { e->fc[k] + t * (e->fc[k + 1] - e->fc[k]), lerp(e->am[k], e->am[k + 1], t), 0 }; q.r = q.a;
            p[np++] = q; if (q.a > top) top = q.a;
        }
    }
    /* loudness and pick attacks */
    e->strike++; e->loud = top; if (e->fast < 0.0035f) np = 0;
    if (e->fast > 1.7f * e->slow + 0.002f && e->strike > 17) e->strike = 0;
    /* which partial is which harmonic of which: they are sorted, so one pass per harmonic finds them all */
    signed char fam[40][10]; int nc = 0;
    while (nc < np && p[nc].f <= 1250) nc++;
    for (int h = 1; h < 10; h++) for (int i = 0, j = 0; i < nc; i++) {
        float f = (float)h * p[i].f; while (j + 1 < np && absf(p[j + 1].f - f) <= absf(p[j].f - f)) j++;
        fam[i][h] = (signed char)(absf(p[j].f - f) < 0.022f * f ? j : -1);
    }
    /* explain the partials */
    Part got[EAR_V]; int ng = 0; float first = 0, floor_ = 0.0012f;
    while (ng < EAR_V) {
        int bi = -1; float bs = 0;
        for (int i = 0; i < nc; i++) {
            float r = p[i].r; if (r < E_KEEP * p[i].a || r < 0.03f * top) continue;
            float s = r; for (int h = 2; h <= 8; h++) if (fam[i][h] >= 0) s += hw[h - 1] * p[fam[i][h]].r;
            if (r < E_OWN * s) s = r / E_OWN;                 /* a note without a fundamental of its own is a coincidence */
            if (s > bs) { bs = s; bi = i; }
        }
        if (bi < 0 || bs < floor_ || bs < E_THR * first) break;
        if (!ng) first = bs;
        float f = p[bi].f, a[10]; for (int h = 1; h < 10; h++) a[h] = fam[bi][h] >= 0 ? p[fam[bi][h]].r : 0;
        for (int h = 1; h <= 8; h++) if (fam[bi][h] >= 0) { /* one string has a smooth spectrum: what sticks out belongs to another */
            float m = h == 1 ? a[1] : E_NB * (a[h - 1] > a[h + 1] ? a[h - 1] : a[h + 1]) + E_FL * a[1]; p[fam[bi][h]].r = a[h] > m ? a[h] - m : 0;
        }
        got[ng++] = (Part){ f, a[1] + 0.5f * a[2], bs };
    }
    /* follow notes over time */
    int used = 0;
    for (int v = 0; v < EAR_V; v++) {
        Note *n = &e->n[v]; n->fresh = 0; n->age++; if (!n->on) { n->amp *= 0.94f; continue; }
        int bi = -1; float bd = 0.045f;
        for (int i = 0; i < ng; i++) if (!(used >> i & 1) && got[i].r > 0.009f) { /* a new note must stand well clear of hiss */ float d = absf(got[i].f / n->f - 1); if (d < bd) { bd = d; bi = i; } }
        if (bi >= 0) { used |= 1 << bi; n->f += (bd > 0.01f ? 0.58f : 0.22f) * (got[bi].f - n->f); n->amp += 0.5f * (got[bi].a - n->amp); n->sal = got[bi].r; n->miss = 0;
            if (e->strike == 6 && n->age > 20 && n->amp > 1.25f * e->up[v]) { n->fresh = 1; n->age = 0; }
            if (e->strike == 0 || e->strike > 20) e->up[v] = n->amp;
        } else if (++n->miss > 7 || top < 0.0012f) n->on = 0; else n->amp *= 0.92f;
    }
    for (int i = 0; i < ng; i++) if (!(used >> i & 1) && got[i].r > 0.009f) { /* a new note must stand well clear of hiss */
        int c = -1, z = 0; for (int j = 0; j < EAR_V; j++) { if (e->cand[j].k > 0 && absf(e->cand[j].f / got[i].f - 1) < 0.03f) c = j; if (e->cand[j].k <= 0) z = j; }
        if (c < 0) { c = z; e->cand[c].k = 0; } e->cand[c].f = got[i].f; e->cand[c].k += 3;
        if (e->cand[c].k >= (e->strike < 30 ? 5 : 14)) {
            int b = -1; for (int j = 0; j < EAR_V; j++) if (!e->n[j].on && (b < 0 || e->n[j].age > e->n[b].age)) b = j;
            if (b >= 0) { e->n[b] = (Note){ got[i].f, got[i].a, got[i].r, 1, 0, 0, 1 }; e->up[b] = got[i].a; }
            e->cand[c].k = 0;
        }
    }
    for (int j = 0; j < EAR_V; j++) if (e->cand[j].k > 0) e->cand[j].k--;
}
static float half(const float *h) { /* half-band filter, 11 taps */
    return 0.5f * h[5] + 0.29878f * (h[4] + h[6]) - 0.06232f * (h[2] + h[8]) + 0.01354f * (h[0] + h[10]);
}
static void bank(Ear *e, int from, int to, float s) {
    for (int k = from; k < to; k++) {
        float r = e->pr[k], i = e->pi[k], g = e->g[k], ar = e->ar[k], ai = e->ai[k], br = e->br[k], bi = e->bi[k];
        float nr = r * ar - i * ai + g * s, ni = r * ai + i * ar;
        e->br[k] = r * br - i * bi + g * nr; e->bi[k] = r * bi + i * br + g * ni; e->ar[k] = nr; e->ai[k] = ni;
    }
}
int ear_tick(Ear *e, float x) {
    float a = absf(x); /* set itself to how loud this guitar arrives: a pedal's input is far quieter than a recording */
    if (a > e->ref) e->ref += 0.002f * (a - e->ref);
    x *= e->gain; a *= e->gain; e->fast += (a > e->fast ? 0.02f : 0.0009f) * (a - e->fast); e->slow += 0.0006f * (a - e->slow);
    e->x[e->xp & 31] = x; e->xp++;
    if (++e->sub == 4) {
        e->sub = 0; float s = 0; for (int i = 0; i < 11; i++) s += fir[i] * (e->x[(e->xp - 1 - i) & 31] + (i < 10 ? e->x[(e->xp - 21 + i) & 31] : 0));
        bank(e, e->k2, EAR_B, s);
        for (int i = 15; i > 0; i--) e->h1[i] = e->h1[i - 1];
        e->h1[0] = s; e->tick++;
        if (e->tick & 1) {
            s = half(e->h1); bank(e, e->k1, e->k2, s);
            for (int i = 15; i > 0; i--) e->h2[i] = e->h2[i - 1];
            e->h2[0] = s; if (e->tick & 2) bank(e, 0, e->k1, half(e->h2));
        }
    }
    if (++e->hop == EAR_HOP) { e->hop = 0; e->ref *= 0.99986f; if (e->ref < 0.004f) e->ref = 0.004f; e->gain += 0.1f * (0.25f / e->ref - e->gain); decide(e); return 1; }
    return 0;
}
