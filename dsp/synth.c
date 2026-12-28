/* SPDX-License-Identifier: MIT */
#include "synth.h"
#include "waves.h"
SI float rnd01(void) { return 0.5f + 0.5f * noise(); }
/* struck bars and bells: partials, loudness, how fast each dies compared with the first */
static const float bar[8][3][4] = {
    { { 1, 3.98f, 10.6f, 2 }, { 1, .22f, .06f, .02f }, { 1, 2.6f, 6, 1.5f } },              /* vibraphone */
    { { 1, 3.92f, 9.2f, 16 }, { 1, .38f, .16f, .05f }, { 1, 3.5f, 8, 12 } },                /* marimba */
    { { 1, 5.42f, 11.3f, 2 }, { 1, .30f, .10f, .10f }, { 1, 5, 9, 2 } },                    /* kalimba */
    { { 1, 2.76f, 5.4f, 8.93f }, { 1, .55f, .32f, .16f }, { 1, 1.4f, 2.2f, 3.4f } },        /* music box */
    { { 1, 2.02f, 3.01f, 4.17f }, { .55f, 1, .5f, .35f }, { .8f, 1, 1.7f, 2.4f } },         /* tubular bell */
    { { 1, 1.52f, 2.71f, 4.09f }, { 1, .6f, .5f, .3f }, { 1, 1.2f, 1.9f, 3 } },             /* gamelan */
    { { 1, 2.32f, 4.25f, 6.63f }, { 1, .35f, .16f, .08f }, { 1, 1.3f, 1.8f, 2.6f } },       /* glass */
    { { 1, 2, 3.01f, 4.02f }, { 1, .62f, .28f, .14f }, { 1, .8f, 2, 3 } },                  /* steel drum */
};
static const short tk[8] = { 1549, 1787, 2053, 2311, 2609, 2917, 3259, 3571 }, dif[3] = { 211, 367, 557 };
Synth *sy_new(int reverb) {
    Synth *s = (Synth *)(void *)mu_alloc((int)((sizeof(Synth) + 3) / 4)); dl_init(&s->mod, 1400);
    if (reverb) { for (int i = 0; i < 3; i++) dl_init(&s->in[i], dif[i]); for (int i = 0; i < 8; i++) dl_init(&s->l[i], tk[i]); }
    s->bright = s->attk = s->ring = s->vibk = s->envk = 1; s->motion = 0.5f; s->rev = 1; s->tail = 2.2f; s->glide = 0.4f; s->dly = 300; return s;
}
void sy_patch(Synth *s, const Patch *p, int motion) {
    s->p = p; s->mv = motion;
    for (int i = 0; i < 3; i++) if (p->f[i]) bq_peak(&s->b[i], p->f[i], 2.6f, p->g[i]);
}
SVoice *sy_get(Synth *s, int id) { for (int i = 0; i < SY_V; i++) if (s->v[i].on && s->v[i].id == id) return &s->v[i]; return 0; }
SVoice *sy_on(Synth *s, int id, float f, float vel) {
    SVoice *v = sy_get(s, id);
    if (!v) { /* a free voice, else the quietest that is already let go, else the quietest */
        int room = s->p->uni > 1 && s->p->uni < 5 ? 6 : SY_V;   /* thick sounds cost more */
        float best = 1e9f; for (int i = 0; i < room; i++) { SVoice *w = &s->v[i]; float c = !w->on ? -1 : w->env * w->vel + (w->gate ? 2 : 0); if (c < best) { best = c; v = w; } }
        if (!v->on) { v->s1 = v->s2 = v->env = v->sm = 0; v->f = f; for (int i = 0; i < 7; i++) v->ph[i] = s->p->uni > 1 && s->p->uni < 5 ? (uint32_t)(int32_t)(noise() * 2.1e9f) : 0; /* chance only where copies are detuned: otherwise it would decide the level */ v->p2 = 0; }
        else v->f = f;
        v->vph = rnd01();
    }
    v->id = id; v->on = v->gate = 1; v->stage = 0; v->tgt = f; v->vel = vel; v->p = s->p; v->fe = 1; v->dc = 1; v->age = 0;
    for (int i = 0; i < 4; i++) v->pe[i] = 1;
    return v;
}
void sy_off(Synth *s, int id) { SVoice *v = sy_get(s, id); if (v) { v->gate = 0; v->id = -1; } }
SI int level(float f) { float t = f * 96; int l = 0; while (l < 4 && t > 17000) { t *= 0.5f; l++; } return l; }
SI uint32_t turns(float f) { return (uint32_t)(f * (4294967296.0f / FS)); }
void sy_ctl(Synth *s) {
    const float T = CTL / FS;
#if MU_SET || defined MU_ALL
    if (C_.lean) { C_.lean = 0; int q = -1; float b = 1e9f; for (int i = 0; i < SY_V; i++) { SVoice *v = &s->v[i]; float c = v->env * v->vel * (v->p && v->p->dec > 0 ? v->dc : 1) + (v->gate ? 1 : 0); if (v->on && c < b) { b = c; q = i; } } if (q >= 0) { if (s->v[q].gate) s->v[q].gate = 0; else s->v[q].env *= 0.5f; } }
#endif
    for (int i = 0; i < SY_V; i++) {
        SVoice *v = &s->v[i]; if (!v->on) continue;
        const Patch *p = v->p; v->age += T; v->f += s->glide * (v->tgt - v->f);
        v->vph += p->vib * (0.92f + 0.02f * (float)i) * T; if (v->vph >= 1) v->vph -= 1;
        float in = clampf(v->age * 2.2f - 0.25f, 0, 1), f = v->f * exp2_(sin1(v->vph) * p->vibc * s->vibk * in * 0.000833333f);
        int n = p->uni ? p->uni : 1; if (n > 7) n = 7;
        for (int u = 0; u < n; u++) v->inc[u] = turns(clampf(f * p->r1 * (1 + p->det * 0.00057779f * (n > 1 ? 2.0f * (float)u / (float)(n - 1) - 1 : 0)), 5, 15000));
        v->inc2 = turns(clampf(f * p->r2, 5, 18000)); v->lv = p->w1 < BARS ? level(f * p->r1) : 0; v->lv2 = level(f * p->r2);
        if (p->dec > 0) v->dc += (p->sus - v->dc) * clampf(T / (p->dec * s->ring * clampf(330 / v->f, 0.35f, 1.6f)), 0, 1);
        if (p->w1 >= BARS) { const float *q = bar[p->w1 - BARS][2]; for (int j = 0; j < 4; j++) v->pe[j] *= 1 - clampf(T * q[j] / (p->dec * s->ring * clampf(500 / v->f, 0.3f, 1.8f)), 0, 0.9f); }
        v->fe *= 1 - clampf(T / ((p->fmd > 0 ? p->fmd : 0.25f) * (0.4f + 0.6f * s->ring)), 0, 0.9f);
        v->own = p->env != 0 || p->res > 0 || p != s->p;    /* the others share one filter */
        if (v->own) { float hz = clampf(p->cut * s->bright * exp2_(p->env * s->envk * v->fe * (0.4f + 0.6f * v->vel) + 0.35f * (v->vel - 0.6f)) * clampf(sqrt_(v->f * 0.004f), 0.7f, 2.2f), 60, 16000);
        float g = sin1(hz * (0.5f / FS)) / sin1(hz * (0.5f / FS) + 0.25f), k = 2 - 1.85f * p->res; v->g = g; v->k = k; v->a1 = 1 / (1 + g * (g + k)); v->a2 = g * v->a1; v->a3 = g * v->a2; }
        v->up = 1 / (1 + p->att * s->attk * (FS * 0.62f)); v->dn = 1 / (1 + p->rel * s->ring * (FS * 0.3f));
        if (p->w1 >= BARS) { const float *q = bar[p->w1 - BARS][0]; for (int j = 0; j < 4; j++) { v->inc[j] = turns(clampf(f * p->r1 * q[j], 5, 20000)); if (f * p->r1 * q[j] > 16000) v->pe[j] = 0; } }
        if (!v->gate && v->env < 0.002f) v->on = 0;
        if (p->dec > 0 && p->sus <= 0 && (p->w1 >= BARS ? v->pe[0] + v->pe[1] : v->dc) < 0.0008f) v->on = 0;
    }
    { float hz = clampf(s->p->cut * s->bright, 60, 16000), g = sin1(hz * (0.5f / FS)) / sin1(hz * (0.5f / FS) + 0.25f); s->fa1 = 1 / (1 + g * (g + 1.6f)); s->fa2 = g * s->fa1; s->fa3 = g * s->fa2; }
    /* motion stage */
    lfo_rand(&s->wl[0], 0.9f); lfo_rand(&s->wl[1], 7.0f);
    float want = s->mv == MV_ROTOR ? (s->motion < 0.08f ? 0 : expmap(s->motion, 0.55f, 3.75f)) : s->mv == MV_TREM ? 6.4f : 0.6f; s->rot += (s->mv == MV_ROTOR ? 0.0009f : 1) * (want - s->rot);
    s->ph1 += s->rot * T; if (s->ph1 >= 1) s->ph1 -= 1; s->ph2 += (s->mv == MV_ENS ? 6.1f : s->rot * 0.85f) * T; if (s->ph2 >= 1) s->ph2 -= 1;
    for (int i = 0; i < 3; i++) { float at = 330 + (40 + 130 * s->motion) * sin1(s->ph1 + 0.3333333f * (float)i) + (3 + 9 * s->motion) * sin1(s->ph2 + 0.3333333f * (float)i); if (s->tap[i] == 0) s->tap[i] = at; s->dtap[i] = (at - s->tap[i]) / CTL; }
    s->dtrem = (sin1(s->ph2) - s->trem) / CTL;
    if (s->l[0].n) { float q = 0; for (int i = 0; i < 8; i++) { s->gn[i] = exp2_(-9.96578f * (float)tk[i] / (FS * s->tail)); q += s->gn[i] * s->gn[i] * 0.125f; } s->norm = sqrt_(1 - clampf(q, 0, 0.99f)) * 1.1f; s->cd = pole(clampf(5200 * sqrt_(s->bright), 1500, 12000)); }
}
SI float wave(const int16_t *t, int l, uint32_t ph) { /* wave t at size l */
    static const short at[5] = { 0, 1025, 1538, 1795, 1924 };
    const int16_t *q = t + at[l] + (ph >> (22 + l)); float f = (float)(int32_t)((ph << (10 - l)) >> 1) * 4.6566129e-10f, a = q[0]; return (a + f * ((float)q[1] - a)) * 3.0517578e-5f;
}
float sy_tick(Synth *s, float extra) {
    float y = 0, y0 = 0; s->noi = noise();
    for (int i = 0; i < SY_V; i++) {
        SVoice *v = &s->v[i]; if (!v->on) continue;
        const Patch *p = v->p; float o = 0;
        if (v->gate) { if (v->stage == 0) { v->env += (1.25f - v->env) * v->up; if (v->env >= 1) { v->env = 1; v->stage = 1; } } }
        else v->env -= v->env * v->dn;
        if (p->w1 >= BARS) {
            const float *b = bar[p->w1 - BARS][1];
            for (int j = 0; j < 4; j++) if (v->pe[j] > 0.0005f) { v->ph[j] += v->inc[j]; o += b[j] * v->pe[j] * wave(wv[W_SINE], 0, v->ph[j]); }
            o *= 1.3f;
        } else {
            float w2 = 0; v->p2 += v->inc2; if (p->mix2 > 0 || p->fm > 0) w2 = wave(wv[p->w2], v->lv2, v->p2);
            uint32_t pm = p->fm > 0 ? (uint32_t)(int32_t)(clampf(w2 * p->fm * (v->fe * (0.3f + 0.7f * v->vel) + 0.08f) * s->envk * 0.55f, -0.49f, 0.49f) * 4.2949673e9f) : 0;
            int n = p->uni ? p->uni : 1; const int16_t *t = wv[p->w1];
            for (int u = 0; u < n; u++) { v->ph[u] += v->inc[u]; o += wave(t, v->lv, v->ph[u] + pm); }
            if (n > 1) o *= n > 3 ? 0.42f : n > 2 ? 0.6f : 0.72f;
            o += p->mix2 * w2; if (p->dec > 0) o *= v->dc;
        }
        o += p->air * s->noi * (0.4f + 0.6f * v->fe);
        v->sm += 0.004f * (v->vel - v->sm); if (!v->own) { y0 += o * v->env * v->sm; continue; }
        float v3 = o - v->s2, v1 = v->a1 * v->s1 + v->a2 * v3, v2 = v->s2 + v->a2 * v->s1 + v->a3 * v3; v->s1 = 2 * v1 - v->s1; v->s2 = 2 * v2 - v->s2;
        y += v2 * v->env * v->sm;
    }
    { float v3 = y0 - s->fs2, v1 = s->fa1 * s->fs1 + s->fa2 * v3, v2 = s->fs2 + s->fa2 * s->fs1 + s->fa3 * v3; s->fs1 = 2 * v1 - s->fs1; s->fs2 = 2 * v2 - s->fs2; y += v2; }
    const Patch *p = s->p; for (int i = 0; i < 3; i++) if (p->f[i]) y = bq(&s->b[i], y);
    if (s->drive > 0) y = lerp(y, sat(y * (1 + 7 * s->drive)) * (1 / (1 + 2.2f * s->drive)), clampf(4 * s->drive, 0, 1));
    float m = s->motion;
    if (s->mv == MV_ROTOR) { /* horn above 800 Hz and drum below, turning against each other */
        s->lo += 0.108f * (y - s->lo); s->lo2 += 0.108f * (s->lo - s->lo2); float hi = y - s->lo2, a = sin1(s->ph1), q = sin1(s->ph1 + 0.25f);
        s->dm += 0.002f * (28 + 14 * a - s->dm); dl_push(&s->mod, hi); s->horn += 0.01f * (1 + 0.42f * q - s->horn);
        y = s->lo2 * (1 - 0.14f * sin1(s->ph2)) + s->horn * 0.85f * dl_cub(&s->mod, s->dm + 2) + 0.18f * dl_read(&s->mod, 211);
    } else if (s->mv == MV_TAPE) {
        float w = lfo_tick(&s->wl[0]), f = lfo_tick(&s->wl[1]); dl_push(&s->mod, y);
        y = dl_cub(&s->mod, 420 + (m * m * 330 + 14) * w + (1.5f + 9 * m) * f); y = lerp(y, 0.5f * y + 0.35f * (dl_lin(&s->mod, 700 + 90 * w) + dl_lin(&s->mod, 540 - 80 * w)), p->ens);
        y = sat(1.3f * y) * 0.8f;
    } else if (s->mv == MV_TREM) { s->trem += s->dtrem; y *= 1 - 0.75f * m * m * (0.5f + 0.5f * s->trem); }
    if (s->mv == MV_ENS && p->ens > 0) {
        dl_push(&s->mod, y); float e = 0;
        for (int i = 0; i < 3; i++) { s->tap[i] += s->dtap[i]; e += dl_lin(&s->mod, s->tap[i]); }
        y = lerp(y, 0.62f * e, 0.75f * p->ens);
    }
    if (s->l[0].n) {
        float in = p->rev * s->rev * y + extra, v[8], w = 0; for (int i = 0; i < 3; i++) in = ap_tick(&s->in[i], in, 0.65f);
        for (int i = 0; i < 8; i++) { v[i] = lp1(&s->d[i], dl_read(&s->l[i], tk[i]), s->cd) * s->gn[i]; w += i & 2 ? -v[i] : v[i]; }
        for (int q = 1; q < 8; q <<= 1) for (int i = 0; i < 8; i++) if (!(i & q)) { float a = v[i], b = v[i | q]; v[i] = a + b; v[i | q] = a - b; }
        for (int i = 0; i < 8; i++) dl_push(&s->l[i], 0.35355339f * v[i] + (i & 1 ? -in : in));
        y += w * s->norm;
    }
    s->dc += 0.0015f * (y - s->dc); return y - s->dc;
}
