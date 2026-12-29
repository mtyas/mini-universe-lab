/* SPDX-License-Identifier: MIT
 * Terrarium: a looper that is alive. It hears where a phrase begins and ends, cuts it into its notes and plays it back in time as a row of
 * genes, one per note. On every pass genes may change: another note, an octave, backwards, a stutter, a rest; and some heal again.
 * Only playing is recorded, so silence costs no memory: the last ten seconds that were actually played.
 * A life (how many passes a phrase survives, last tenth: for ever)  B mix  C mutation (far left: an exact loop)  D colour  E intervals */
#include "over.h"
#include "space.h"
enum { T_GARDEN, T_CANON, T_FLOCK, T_TIDES, T_HIVE, T_FOSSIL, T_ROOTS, T_WEATHER, T_SEANCE };
#define RN 212992                    /* notes at 22 kHz, one byte each; every 16 share a scale, so the noise stays 45 dB under whatever plays */
#define PRE 512                      /* what is recorded is 23 ms old: the attack is never missed */
#define NG 16
#define NV 10
#define NL 3
typedef struct { uint32_t at; int len, t, slot; } Slice;                        /* where in memory, how long (22 kHz); when in the phrase, until the next (44.1 kHz) */
typedef struct { int8_t src, semi; uint8_t rev, rep, rest, half; } Gene;
typedef struct { Slice s[NG]; Gene g[NG]; int n, period, beat, on, pass; float amp; struct { int t, next; } c[3]; } Line;
typedef struct { int i; float fr, r, dr, amp, p, dp, dq, end, lp, cut; int on; uint32_t at; } TVoice;
typedef struct {
    uint8_t copies; int8_t semi[3]; float lag[3], drift;                        /* how many read the same genes, how far apart (notes), how quickly they part */
    uint8_t w[7];                                                              /* what mutation prefers: other note, interval, backwards, stutter, rest, half speed, swap */
    float att, rel, room, t60, duck, level;                                     /* soft start and end as parts of the note; room; how far it steps back while you play */
} Kind;
static const Kind kind_[9] = {
/* GARDEN  */ { 1, { 0, 0, 0 },    { 0, 0, 0 },   0,      { 3, 4, 2, 3, 2, 1, 3 }, .004f, .05f, .22f, 1.8f, .15f, .85f },
/* CANON   */ { 3, { 0, 12, -12 }, { 0, 2, 4 },   0,      { 2, 3, 0, 1, 2, 0, 4 }, .004f, .08f, .25f, 1.8f, .10f, .56f },
/* FLOCK   */ { 3, { 0, 0, 0 },    { 0, 0, 0 },   .012f,  { 1, 2, 0, 1, 2, 0, 3 }, .006f, .08f, .20f, 1.6f, .10f, .50f },
/* TIDES   */ { 2, { -12, 0, 0 },  { 0, 1, 0 },   .004f,  { 2, 4, 5, 0, 1, 4, 2 }, .45f,  .45f, .55f, 4.5f, .05f, .62f },
/* HIVE    */ { 2, { 12, 0, 0 },   { 0, .5f, 0 }, 0,      { 3, 3, 2, 9, 2, 0, 2 }, .002f, .20f, .18f, 1.2f, .20f, .8f },
/* FOSSIL  */ { 1, { 0, 0, 0 },    { 0, 0, 0 },   0,      { 1, 1, 1, 1, 4, 1, 1 }, .006f, .06f, .30f, 2.4f, .15f, .85f },
/* ROOTS   */ { 1, { 0, 0, 0 },    { 0, 0, 0 },   0,      { 6, 4, 1, 2, 1, 1, 0 }, .006f, .15f, .30f, 2.0f, .10f, .85f },
/* WEATHER */ { 1, { 0, 0, 0 },    { 0, 0, 0 },   0,      { 1, 1, 1, 1, 1, 1, 1 }, .30f,  .30f, .40f, 3.0f, 0,    .95f },
/* SEANCE  */ { 2, { -12, 0, 0 },  { 0, .5f, 0 }, .003f,  { 2, 3, 6, 0, 2, 3, 2 }, .25f,  .30f, .60f, 5.0f, 1,    .62f } };
static const int8_t iv_[4][8] = { { 0, 0, 0, 0, 0, 0, 0, 0 }, { 12, -12, 0, 12, -12, 24, 0, 12 }, { 12, 7, -12, -5, 0, 19, 7, 12 }, { 12, 7, 5, -5, -7, 2, 19, -12 } }; /* same pitch, octaves, and fifths, and the rest of a five-note scale */
typedef struct { int t; uint32_t at; int len, slot; float semi, amp; } Later;
struct Laters { Later q[24]; }; FITS(Laters);
#define LQ STATE(Laters, SL_DRIVE).q
struct Terra {
    int8_t *b; uint8_t *sc; float *lv; Os os; Delay pre; Space room; Line l[NL]; TVoice v[NV]; Slice rec[NG + 1];
    float pk, pk2, hf, hs, blk[16], err, half, fast, slow, ref, duck, lp1_, lp2_, c1, hp, hpc, wow, age, tilt; int g, nb, w, rn, still, cool, sub, playing, since, grain, last; uint32_t W, start, now;
    int odd;
};
_Static_assert(sizeof(struct Terra) <= 2 * MU_SLOT, "state too big");           /* two slots: spring and wow, which this firmware does not have */
#define T STATE(Terra, SL_SPRING)
SI float rnd(void) { return 0.5f + 0.5f * noise(); }
SI int pick(int n) { int i = (int)(rnd() * (float)n); return i >= n ? n - 1 : i; }
SI int where(uint32_t at) { int i = T.w - (int)(T.W - at); return i < 0 ? i + RN : i >= RN ? i - RN : i; }
SI int kept(uint32_t at) { return (int)(T.W - at) < RN - 9000; }                /* not about to be written over */
static void start(int g) {
    float *p = (float *)(void *)&T; for (unsigned i = 0; i < sizeof T / 4; i++) p[i] = 0;
    T.b = (int8_t *)(void *)mu_alloc(RN / 4); T.sc = (uint8_t *)(void *)mu_alloc(RN / 64); T.lv = mu_alloc(256); for (int i = 0; i < 256; i++) T.lv[i] = exp2_((float)(i - 255) * 0.08333333f); /* half a decibel apart */ dl_init(&T.pre, PRE); sp_init(&T.room); hb_design(T.os.c1, H1); T.g = g; T.ref = 0.02f; T.since = 100000;
}
/* ---------- recording ---------- */
static void store(float x) {
    T.blk[T.nb++] = x; if (T.nb < 16) return;
    T.nb = 0; float m = 1e-6f; for (int i = 0; i < 16; i++) if (absf(T.blk[i]) > m) m = absf(T.blk[i]);
    int c = 0; for (int i = 128; i; i >>= 1) if (T.lv[c + i - 1] < m) c += i; float s = T.lv[c] / 126, q = 1 / s; for (int i = 0; i < 16; i++) { float y = T.blk[i] * q + T.err; int v = (int)(y + 128.5f) - 128; v = v > 127 ? 127 : v < -127 ? -127 : v; T.err = 0.6f * (y - (float)v); T.b[T.w + i] = (int8_t)v; }
    T.sc[T.w >> 4] = (uint8_t)c; T.w += 16; if (T.w >= RN) T.w = 0; T.W += 16;
}
static void born(void) { /* a phrase is over: it becomes a living line */
    int n = T.rn; if (!n) return; T.rn = 0; int tail = (int)(T.now - T.start);
    if (T.W + PRE - T.rec[0].at < 2500) return;
    int d[NG]; for (int i = 1; i < n; i++) { int v = T.rec[i].t - T.rec[i - 1].t, k = i - 1; while (k > 0 && d[k - 1] > v) { d[k] = d[k - 1]; k--; } d[k] = v; }
    int beat = n > 1 ? d[(n - 1) / 2] : tail < 44100 ? 44100 : tail;             /* the last note lasts as long as most of them do, so that the loop stays in time */
    if (beat < 5000) beat = 5000;
    int b = 0; float worst = 1e9f; for (int i = 0; i < NL; i++) { float s = T.l[i].on ? T.l[i].amp - 0.002f * (float)T.l[i].pass : -1; if (s < worst) { worst = s; b = i; } }
    for (int i = 0; i < NL; i++) T.l[i].amp *= 0.72f;
    Line *l = &T.l[b]; l->n = n; l->beat = beat; l->period = T.rec[n - 1].t + beat; l->on = 1; l->pass = 0; l->amp = 1; T.last = b;
    for (int i = 0; i < n; i++) {
        l->s[i] = T.rec[i]; uint32_t e = i + 1 < n ? T.rec[i + 1].at : T.W; l->s[i].len = (int)(e - T.rec[i].at) + (i + 1 < n ? 260 : 0); l->s[i].slot = i + 1 < n ? T.rec[i + 1].t - T.rec[i].t : beat; l->g[i] = (Gene){ (int8_t)i, 0, 0, 1, 0, 0 };
    }
    if (T.g == T_HIVE && T.age > 0.02f) { for (int i = 0; i < n; i++) if (rnd() < 0.3f + 0.6f * T.age) l->g[i].rep = (uint8_t)(2 + pick(3)); } /* a swarm is restless from the start */
    for (int k = 0; k < 3; k++) { /* the first pass follows the phrase in time, as if it had been looping all along */
        int t = tail - l->period - (int)(kind_[T.g].lag[k] * (float)beat) - 400; while (t >= l->period) t -= l->period; l->c[k].t = t; l->c[k].next = 0; while (l->c[k].next < n && l->s[l->c[k].next].t < t) l->c[k].next++;
    }
}
static void onset(void) {
    if (T.playing && (T.rn >= NG || (T.rn && T.now - T.start > 5 * 44100))) born();
    if (!T.rn) { T.start = T.now; }
    if (T.rn < NG) T.rec[T.rn++] = (Slice){ T.W + (uint32_t)T.nb + PRE - 200, 0, (int)(T.now - T.start), 0 };
}
/* ---------- playing ---------- */
static void sing(uint32_t at, int len, float semi, int rev, float amp, float cut, int room) { /* room = samples until something else should follow */
    if (!kept(at) || len < 200) return;
    TVoice *v = 0; float q = 1e9f; for (int i = 0; i < NV; i++) { if (!T.v[i].on) { v = &T.v[i]; break; } float s = T.v[i].amp * (1.2f - T.v[i].p); if (s < q) { q = s; v = &T.v[i]; } }
    if (v->on) return;                                                          /* full: let the others finish rather than cut one off */
    const Kind *k = &kind_[T.g]; float r = 0.5f * exp2_(semi * 0.08333333f), n = (float)len / r; if (n > (float)room) n = (float)room; if (n < 600) n = 600;
    if (!rev && (float)(int)(T.W - at) < n * r + 40) { n = ((float)(int)(T.W - at) - 40) / r; if (n < 600) return; } /* still being recorded */
    v->i = where(at + (rev ? (uint32_t)(n * r) : 0)); v->at = at; v->fr = 0; v->r = rev ? -r : r; v->dr = 0; v->p = 0; v->dp = 1 / n; v->amp = amp; v->lp = 0; v->cut = cut; v->on = 1;
    float a = k->att < 0.02f ? k->att * FS / n : k->att, e = k->att < 0.02f ? (rev ? 0.02f : k->rel) : k->rel; if (a < 130 / n) a = 130 / n; if (e < 420 / n) e = 420 / n; if (a > 0.5f) a = 0.5f; if (e > 0.5f) e = 0.5f; v->dq = 1 / a; v->end = 1 / e;
}
static void mutate(Line *l, float m, int z) {
    const uint8_t *w = kind_[T.g].w; int sum = 0; for (int i = 0; i < 7; i++) sum += w[i];
    for (int i = 0; i < l->n; i++) {
        Gene *g = &l->g[i]; if (rnd() < 0.10f + 0.12f * (1 - m)) { *g = (Gene){ (int8_t)i, 0, 0, 1, 0, 0 }; continue; }
        if (rnd() > 0.55f * m * m + 0.12f * m) continue;
        int r = pick(sum), o = 0; while (r >= w[o]) r -= w[o++];
        if (o == 0) g->src = (int8_t)pick(l->n); else if (o == 1) g->semi = iv_[z][pick(8)]; else if (o == 2) g->rev ^= 1; else if (o == 3) g->rep = (uint8_t)(g->rep > 1 ? 1 : 2 + pick(m > 0.6f ? 3 : 2));
        else if (o == 4) g->rest = (uint8_t)(!g->rest && rnd() < 0.7f); else if (o == 5) g->half ^= 1; else { int j = pick(l->n); int8_t s = g->src; g->src = l->g[j].src; l->g[j].src = s; }
    }
    int silent = 1; for (int i = 0; i < l->n; i++) silent &= l->g[i].rest; if (silent) l->g[0].rest = 0;
}
static void express(Line *l, int i, int c, float amp) { /* one gene sounds */
    Gene *g = &l->g[i]; if (g->rest) return; const Kind *k = &kind_[T.g]; Slice *s = &l->s[g->src]; int slot = l->s[i].slot, rep = g->rep; float semi = (float)(g->semi + k->semi[c]) - (g->half ? 12 : 0), cut = 1;
    if (T.g == T_FOSSIL) { float a = clampf((float)l->pass * (0.05f + 0.10f * T.age), 0, 1); if (rnd() < 0.35f * a) return; cut = exp2_(-3.6f * a); amp *= 1 + 0.8f * a; semi += 0.25f * a * noise(); }
    if (T.g == T_TIDES || T.g == T_SEANCE) slot = (int)(1.9f * (float)slot); else slot = (int)(1.15f * (float)slot);
    if (c && T.g == T_FLOCK) semi += c == 1 ? 0.07f : -0.06f;
    if (rep > 1) slot = l->s[i].slot / rep;
    sing(s->at, s->len, semi, g->rev ^ (T.g == T_SEANCE || (T.g == T_TIDES && c)), amp * (k->semi[c] > 0 ? 0.7f : 1), cut, slot);
    if (rep > 1) for (int j = 1; j < rep; j++) if (T.sub < 24) /* the stutter's other strokes wait in line */
        LQ[T.sub++] = (Later){ j * slot, s->at, s->len, slot, semi + (T.g == T_HIVE && rnd() < T.age ? 12.0f * (float)(j & 1) : 0), amp * (1 - 0.13f * (float)j) };
}
static void ctl(const float *k) {
    const Kind *kd = &kind_[T.g]; float m = k[2], life = k[0] > 0.955f || mu_held > 0.5f ? 1 : 0.30f + 0.67f * sqrt_(clampf(k[0] * 1.05f, 0, 1)); int z = (int)(k[4] * 4); if (z > 3) z = 3;
    T.now += CTL; T.since += CTL; T.age = m;
    /* is anybody playing? set to this guitar's own level */
    if (T.fast > T.ref) T.ref += 0.02f * (T.fast - T.ref); else if (T.playing) T.ref *= 0.99998f; if (T.ref < 0.003f) T.ref = 0.003f;
    if (T.cool > 0) T.cool--;
    int strike = !T.cool && T.fast > 0.12f * T.ref && (T.fast > 1.6f * T.slow + 0.06f * T.ref || T.hf > 1.5f * T.hs + 0.003f * T.ref);
    if (strike) { T.cool = 260; T.since = 0; onset(); T.playing = 1; T.still = 0; }
    if (T.playing) { if (T.fast < 0.07f * T.ref) T.still++; else T.still = 0; if (T.still > 800 || (T.since > 5 * 44100)) { T.playing = 0; born(); } } /* 0.3 s of quiet, or one note held for long */
    T.duck += 0.004f * ((T.playing && T.fast > 0.12f * T.ref ? 1 - kd->duck : 1) - T.duck);
    /* the living */
    int any = 0; float beat = 0;
    for (int i = 0; i < NL; i++) {
        Line *l = &T.l[i]; if (!l->on) continue;
        if (l->amp < 0.03f || !kept(l->s[0].at)) { l->on = 0; continue; }
        any++; if (i == T.last) beat = (float)l->period;
        if (T.g == T_WEATHER) { l->c[0].t += CTL; if (l->c[0].t >= l->period) { l->c[0].t -= l->period; l->amp *= life; l->pass++; } continue; }
        for (int c = 0; c < kd->copies; c++) {
            int per = l->period + (int)(kd->drift * (float)(c * l->beat)); l->c[c].t += CTL;
            while (l->c[c].next < l->n && l->c[c].t >= l->s[l->c[c].next].t) {
                int j = l->c[c].next++; if (T.g == T_SEANCE && T.playing) continue;
                float a = l->amp * kd->level;
                if (T.g == T_ROOTS) { /* no loop at all: each note leads to its neighbour, or through the ground to another */
                    int to = rnd() < 0.15f + 0.75f * m ? pick(NL) : i; if (!T.l[to].on) to = i; Line *q = &T.l[to]; int e = rnd() < 0.2f + 0.7f * m ? pick(q->n) : j < q->n ? j : 0; Gene keep = q->g[e]; if (rnd() < 0.5f * m) q->g[e].semi = iv_[z][pick(8)];
                    int sl = q->s[e].slot; q->s[e].slot = l->s[j].slot; express(q, e, 0, a); q->s[e].slot = sl; q->g[e] = keep;
                } else express(l, j, c, a);
            }
            if (l->c[c].t >= per) { l->c[c].t -= per; l->c[c].next = 0; if (!c) { l->amp *= life; l->pass++; if (m > 0.02f && T.g != T_ROOTS) mutate(l, m, z); else if (m <= 0.02f) for (int j = 0; j < l->n; j++) l->g[j] = (Gene){ (int8_t)j, 0, 0, 1, 0, 0 }; } }
        }
    }
    for (int i = 0; i < T.sub; i++) if ((LQ[i].t -= CTL) <= 0) { Later q = LQ[i]; LQ[i--] = LQ[--T.sub]; sing(q.at, q.len, q.semi, 0, q.amp, 1, q.slot); }
    if (T.g == T_WEATHER && any && --T.grain <= 0) { /* rain on a still day, a storm when you play hard */
        float storm = clampf(T.fast / T.ref, 0, 1), d = 0.35f * m + 0.9f * storm * (0.4f + 0.6f * m); int i = pick(NL); if (!T.l[i].on) i = T.last; Line *l = &T.l[i];
        if (l->on) { Slice *s = &l->s[pick(l->n)]; int len = (int)(lerp(6500, 1500, d) * (0.6f + 0.8f * rnd())), off = s->len > len + 200 ? pick(s->len - len) : 0; if (len > s->len) len = s->len; sing(s->at + (uint32_t)off, len, (float)(rnd() < 0.25f + 0.6f * m ? iv_[z][pick(8)] : 0), rnd() < 0.5f * m, l->amp * kd->level * (0.5f + 0.5f * rnd()), 1, 60000); }
        T.grain = (int)(lerp(330, 34, clampf(d, 0, 1)) * (0.5f + rnd()));
    }
    mu_beat = beat;
    float hz = expmap(k[3], 700, 3.75f); T.c1 = pole(clampf(hz, 200, 9400)); T.hpc = pole(expmap(clampf(2 * k[3] - 1, 0, 1), 30, 3.2f)); sp_ctl(&T.room, kd->t60, expmap(k[3], 1800, 2.2f));
}
static float run(float x) {
    float a = absf(x); T.fast += (a > T.fast ? 0.03f : 0.0011f) * (a - T.fast); T.slow += 0.0009f * (T.fast - T.slow);
    float h = x - (T.pk += 0.45f * (x - T.pk)); h = absf(h - (T.pk2 += 0.45f * (h - T.pk2))); T.hf += (h > T.hf ? 0.08f : 0.0016f) * (h - T.hf); T.hs += 0.0010f * (T.hf - T.hs); /* the click of the pick, for notes that follow without a gap */
    if (T.odd ^= 1) T.half = x; else { float y = hb_down(T.os.o1, T.os.e1, T.os.c1, 12, T.half, x), o = dl_read(&T.pre, PRE); dl_push(&T.pre, y); if (T.playing || T.nb) store(o); }
    float y = 0;
    for (int i = 0; i < NV; i++) {
        TVoice *v = &T.v[i]; if (!v->on) continue;
        int p = v->i, q[4]; q[1] = p; q[0] = p ? p - 1 : RN - 1; q[2] = p + 1 < RN ? p + 1 : 0; q[3] = q[2] + 1 < RN ? q[2] + 1 : 0;
        float s[4]; for (int j = 0; j < 4; j++) s[j] = (float)T.b[q[j]] * T.lv[T.sc[q[j] >> 4]];
        float o = 0.0079365f * hermite(s[0], s[1], s[2], s[3], v->fr); if (v->cut < 1) o = v->lp += 0.65f * v->cut * (o - v->lp);
        float e = v->p * v->dq, f = (1 - v->p) * v->end; if (e > 1) e = 1; if (f < 1) e *= f * f * (3 - 2 * f); y += o * v->amp * e * e * (3 - 2 * e);
        v->fr += v->r; if (v->fr >= 1) { int n = (int)v->fr; v->fr -= (float)n; v->i += n; if (v->i >= RN) v->i -= RN; } else if (v->fr < 0) { int n = 1 + (int)-v->fr; v->fr += (float)n; if (v->fr >= 1) { v->fr -= 1; n--; } v->i -= n; if (v->i < 0) v->i += RN; }
        v->p += v->dp; if (v->p >= 1) v->on = 0;
    }
    y *= T.duck; if (T.g == T_FOSSIL && absf(y) > 1e-5f && noise() > 0.9998f - 0.0006f * T.age) y += 0.25f * T.ref * noise();
    float w = kind_[T.g].room; y = (1 - 0.4f * w) * y + 1.5f * w * sp_tick(&T.room, y);
    y = lp1(&T.lp1_, y, T.c1); y = lp1(&T.lp2_, y, T.c1); return y - lp1(&T.hp, y, T.hpc);
}
#define START(n) static void s##n(void) { start(n); }
START(0) START(1) START(2) START(3) START(4) START(5) START(6) START(7) START(8)
#define FX(n) { s##n, ctl, run, 0, 4, 0, 0 }
const Effect te_fx[9] = { FX(0), FX(1), FX(2), FX(3), FX(4), FX(5), FX(6), FX(7), FX(8) };
#ifndef MU_PEDAL
float te_info(int w) { /* for the tests: 0 lines alive, 1 notes in the newest, 2 its period, 10.. when each note begins */
    Line *l = &T.l[T.last]; int n = 0; for (int i = 0; i < NL; i++) n += T.l[i].on; return w == 0 ? (float)n : w == 1 ? (float)l->n : w == 2 ? (float)l->period : (float)l->s[(w - 10) & 15].t;
}
#endif
