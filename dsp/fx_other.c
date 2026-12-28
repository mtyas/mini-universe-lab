/* Wow & flutter, Drive, Delay, Modulation */
#include "mu_core.h"
#include "mu_engine.h"

/* ================= 4x oversampler for the nonlinear stages ================= */
#define H1 47
#define H2 15
#define H3 11
typedef struct { float c1[12], c2[4], c3[3], u1[24], u2[8], u3[6], e1[24], o1[24], e2[8], o2[8], e3[6], o3[6], z[2]; } Os;
static void hb_design(float *c, int n) { /* Blackman-windowed halfband, odd taps only */
    int m = (n - 1) / 2; float s = 0;
    for (int i = 0; i < (m + 1) / 2; i++) {
        int k = 2 * i + 1; float w = 0.42f + 0.5f * sin1((float)k / (2.0f * (float)(m + 1)) + 0.25f) + 0.08f * sin1((float)k / (float)(m + 1) + 0.25f);
        c[i] = (k & 2 ? -1.0f : 1.0f) * w / (3.14159265f * (float)k); s += 2 * c[i];
    }
    for (int i = 0; i < (m + 1) / 2; i++) c[i] *= 0.5f / s;
}
static void os_init(Os *o) { float *p = (float *)o; for (unsigned i = 0; i < sizeof *o / 4; i++) p[i] = 0; hb_design(o->c1, H1); hb_design(o->c2, H2); hb_design(o->c3, H3); }
/* n = coefficient count; history h has 2n entries, newest first */
SI void hist(float *h, int n, float x) { for (int i = n - 1; i > 0; i--) h[i] = h[i - 1]; h[0] = x; }
SI float hb_sum(const float *h, const float *c, int n) { float y = 0; for (int i = 0; i < n; i++) y += c[i] * (h[n - 1 - i] + h[n + i]); return y; }
SI void hb_up(float *h, const float *c, int n, float x, float *y) { hist(h, 2 * n, x); y[0] = 2 * hb_sum(h, c, n); y[1] = h[n - 1]; }
SI float hb_down(float *odd, float *even, const float *c, int n, float a, float b) { hist(odd, 2 * n, a); float y = hb_sum(odd, c, n) + 0.5f * even[n - 1]; hist(even, 2 * n, b); return y; }
SI float os_run(Os *o, float x, float (*shape)(float)) {
    float a[2], b[2], q[2], r[2];
    hb_up(o->u1, o->c1, 12, x, a);
    for (int i = 0; i < 2; i++) {
        hb_up(o->u2, o->c2, 4, a[i], b);
        for (int j = 0; j < 2; j++) { float s = shape(b[j]); q[j] = o->z[0]; o->z[0] = o->z[1]; o->z[1] = s; }
        r[i] = hb_down(o->o2, o->e2, o->c2, 4, q[0], q[1]);
    }
    return hb_down(o->o1, o->e1, o->c1, 12, r[0], r[1]);
}
/* 8x, for the shapes that make the most overtones: 28 samples late instead of 27 */
SI float os_run8(Os *o, float x, float (*shape)(float)) {
    float a[2], b[2], c[2], p[2], q[2], r[2];
    hb_up(o->u1, o->c1, 12, x, a);
    for (int i = 0; i < 2; i++) {
        hb_up(o->u2, o->c2, 4, a[i], b);
        for (int j = 0; j < 2; j++) {
            hb_up(o->u3, o->c3, 3, b[j], c);
            for (int l = 0; l < 2; l++) { float s = shape(c[l]); p[l] = o->z[0]; o->z[0] = o->z[1]; o->z[1] = s; }
            q[j] = hb_down(o->o3, o->e3, o->c3, 3, p[0], p[1]);
        }
        r[i] = hb_down(o->o2, o->e2, o->c2, 4, q[0], q[1]);
    }
    return hb_down(o->o1, o->e1, o->c1, 12, r[0], r[1]);
}
SI float softdiode(float x) { return x / sqrt_(1.0f + x * x); }
/* loudness trims: dB at knob 0, half and full */
static float trim3(const float *t, float k) { float d = k < 0.5f ? lerp(t[0], t[1], 2 * k) : lerp(t[1], t[2], 2 * k - 1); return exp2_(d / 6.0206f); }

/* ================= Wow & flutter =================
 * k[0] WOW  k[1] TAPE DRIVE  k[2] FLUTTER  k[3] TONE (worn .. new)  k[4] RANDOM (steady wobble .. unpredictable + dropouts)
 * Always 100 % effect. */
struct Wow { Delay d; Os os; Lfo wr, ws, fr, fs, dr; float dw, df, rnd, lp[2], hp, c, drop, dropt, bump, g, lvl, pre, de, dc; };
FITS(Wow);
#define W STATE(Wow, SL_WOW)
static void wow_init(void) { dl_init(&W.d, 4000); os_init(&W.os); W.lp[0] = W.lp[1] = W.hp = W.bump = W.pre = W.de = W.dc = 0; W.drop = W.dropt = 1; }
static void wow_ctl(const float *k) {
    static const float t[3] = { -1.1f, -0.2f, 6.7f };
    W.rnd = k[4]; W.dw = 1000 * k[0] * k[0]; W.df = 26 * k[2] * k[2];
    W.g = expmap(k[1], 0.7f, 4.6f); W.lvl = trim3(t, k[1]) / W.g;
    lfo_rand(&W.wr, 0.6f + 1.4f * k[4]); lfo_sine(&W.ws, 0.55f, 0);          /* 33 rpm */
    lfo_rand(&W.fr, 14); lfo_sine(&W.fs, 8.3f + 1.5f * W.wr.v, 0);
    lfo_rand(&W.dr, 3.0f);
    /* dropouts: only when the random contour dips far down */
    float th = 1.0f - 0.75f * k[4] * k[4];
    W.dropt = W.dr.v > th ? 1 - 0.85f * clampf((W.dr.v - th) * 4, 0, 1) : 1;
    W.c = pole(expmap(k[3], 1400, 3.4f));
}
/* tape: gentle knee, a touch of bias asymmetry */
static float tape_shape(float x) { return sat(x + 0.08f) - 0.0798f; }
static float wow_tick(float x) {
    /* record head: treble goes on hotter, so it saturates first; playback undoes the boost */
    float hi = x - lp1(&W.pre, x, 0.30f);
    x = os_run(&W.os, W.g * (x + 1.2f * hi), tape_shape) * W.lvl;
    W.de += 0.30f * (x - W.de) / 1.0f; x = W.de + (x - W.de) * 0.4545f;
    W.dc += 0.0015f * (x - W.dc); x -= W.dc;
    dl_push(&W.d, x);
    float wr = lfo_tick(&W.wr), ws = lfo_tick(&W.ws), fr = lfo_tick(&W.fr), fs = lfo_tick(&W.fs);
    float d = 1100 + W.dw * lerp(ws, wr, W.rnd) + W.df * lerp(fs, 0.5f * fs + fr, W.rnd);
    x = dl_cub(&W.d, clampf(d, 3, 3990));
    W.drop += 0.002f * (W.dropt - W.drop);
    float c = W.c * (0.3f + 0.7f * W.drop);                                   /* highs go first in a dropout */
    x = lp1(&W.lp[1], lp1(&W.lp[0], x, c), c);
    x += 0.25f * lp1(&W.bump, x, 0.014f); x -= lp1(&W.hp, x, 0.004f);         /* tape head bump */
    return 1.08f * x * W.drop;
}
const Effect fx_wow = { wow_init, wow_ctl, wow_tick, 2, 0, 0, 0 };

/* ================= Drive =================
 * k[0] DRIVE  k[1] BLEND (dry .. effect, half and half at noon)  k[2] LEVEL  k[3] TONE  k[4] TYPE, gentle to wild */
enum { D_TAPE, D_TUBE, D_OVER, D_TRANS, D_DIST, D_FUZZ, D_OCT, D_FOLD, D_COUNT };
struct Drive { Os os; float touch, amp, floor, fast, gate, gt, dg, da, dgate, depth, th, cd[32], wsum, wmax, wavg; int hold, cp, wn, calm; float g, lvl, tone, lp, hp1, hpc, env, bias, dc, pre, post, post2, mk, tc, e1, e2; Biquad scoop, body; };
FITS(Drive);
#define D STATE(Drive, SL_DRIVE)
static void drive_init(void) { float *p = (float *)&D; for (unsigned i = 0; i < sizeof D / 4; i++) p[i] = 0; os_init(&D.os); mu_lat = mu_zone == D_TUBE || mu_zone >= D_DIST ? 28 : 27; D.floor = 0.0006f; D.gate = D.gt = 1; }
static void drive_ctl(const float *k) {
    static const float lo[D_COUNT]  = { 1.0f, 2.0f, 1.5f, 1.6f, 4.0f, 8.0f, 6.0f, 1.6f };
    static const float oct[D_COUNT] = { 4.6f, 5.6f, 6.2f, 5.4f, 6.6f, 6.3f, 5.6f, 4.0f };
    static const float hpc[D_COUNT] = { 0.003f, 0.008f, 0.098f, 0.006f, 0.017f, 0.007f, 0.020f, 0.006f };
    static const float scoop[D_COUNT] = { 0, 1.5f, 0, 0, -4, -9, -3, 0 }, body[D_COUNT] = { 3, 1, 0, 0, 3, 3, 3, 0 };
    static const float trim[D_COUNT][3] = { { -2.2f, -13.5f, -16.4f }, { -10.7f, -15.1f, -14.5f }, { -1.8f, -8.8f, -12.5f }, { -4.6f, -14.9f, -15.2f }, { -9.5f, -17.4f, -16.1f }, { -15.3f, -16.8f, -15.2f }, { -10.9f, -14.8f, -14.1f }, { -4.6f, -13.7f, -13.6f } };
    int m = mu_zone;
    D.g = expmap(k[0], lo[m], oct[m]); D.hpc = hpc[m];
    D.lvl = trim3(trim[m], k[0]) * 1.14f * 3.52f * k[2] * k[2];
    D.tone = pole(expmap(k[3], m == D_OVER || m <= D_TUBE ? 900 : 700, 3.6f));
    /* the amp stage slows down as gain rises, which keeps high gain from getting fizzy */
    D.pre = m == D_TAPE || m == D_FOLD ? 1 : clampf(pole(clampf(1.4e6f / D.g, 2500, 9000)), 0, 1);
    /* Touch: picking harder, or opening the guitar's volume, pushes the stage harder still; playing softly cleans it up.
     * 1 = a normal strum. The loudness follows a little too, since clipping flattens it. */
    static const float give[D_COUNT] = { 0.25f, 0.65f, 0.55f, 0.55f, 0.50f, 0.65f, 0.45f, 0.30f }, follow[D_COUNT] = { 0.1f, 0.4f, 0.3f, 0.3f, 0.45f, 0.5f, 0.4f, 0.2f };
    float t = sqrt_(clampf(D.touch * 9.0f, 0, 3.0f));
    D.dg = 0.35f * (1 + give[m] * (t - 1) - D.gt) / CTL; D.da = (1 + follow[m] * (clampf(sqrt_(t), 0, 1.15f) - 1) - D.amp) / CTL * 0.35f;
    /* Gate: learns the hiss and hum between notes and closes a little above it. Never above -44 dB, so a fading
     * note is safe, and only as deep as the gain makes it necessary. */
    if (D.fast < D.floor) D.floor += 0.02f * (D.fast - D.floor);
    /* noise holds its level from one third of a second to the next; a ringing note always loses some */
    D.wsum += D.fast; if (D.fast > D.wmax) D.wmax = D.fast;
    if (++D.wn == 1024) {
        float avg = D.wsum * (1.0f / 1024);
        D.calm = avg > 0.955f * D.wavg && avg < 1.05f * D.wavg && D.wmax < 2.0f * avg ? D.calm + 1 : 0;
        if (D.calm >= 2 && 0.6f * D.wmax > D.floor && D.wmax < 0.006f) D.floor = 0.6f * D.wmax;
        D.wavg = avg; D.wsum = D.wmax = 0; D.wn = 0;
    }
    D.floor = clampf(D.floor, 0.0001f, 0.0030f); D.th = 2.2f * D.floor;
    if (D.fast > D.th * 1.5f) D.hold = 110; else if (D.fast > D.th && D.hold > 0) D.hold = D.hold < 40 ? 40 : D.hold; else if (D.hold > 0) D.hold--;
    D.depth = clampf(1.6f / (D.g * D.gt + 1e-3f), 0.02f, 1);
    float want = D.hold > 0 ? 1 : D.depth;
    D.dgate = (want > D.gate ? 0.6f : 0.012f) * (want - D.gate) / CTL;
    bq_peak(&D.scoop, m == D_TUBE ? 900 : 650, 0.7f, scoop[m]);
    bq_peak(&D.body, m == D_TAPE ? 90 : 120, 0.7f, body[m]);
}
SI float triode(float x) { return x > 0 ? softdiode(x) : 0.55f * softdiode(x * 1.8181818f); } /* one side runs out of room early */
static float sh_tube(float x) { /* two stages with a coupling capacitor between them */
    float y = triode(x + D.bias); D.tc += 0.00075f * (y - D.tc);
    return -triode(-2.6f * (y - D.tc));                      /* each stage inverts; stay in phase with the dry signal */
}
static float sh_over(float x) { return softdiode(x + 0.15f) - 0.1483f; }
static float sh_trans(float x) { /* clean, clean, clean, then suddenly not; lower ceiling on one side */
    if (x < 0) x *= 1.5f;
    float q = x * x, y = x / sqrt_(sqrt_(1.0f + q * q)); return x < 0 ? y * 0.6666667f : y;
}
static float sh_dist(float x) { float a = absf(x), y = a < 2.0f ? x * (1 - a * a * 0.0833333f) : (x < 0 ? -1.3333333f : 1.3333333f); return 0.78f * y; }
static float sh_fuzz(float x) { float y = 2.2f * softdiode(x + D.bias); return y > 0 ? softdiode(1.4f * y) : 0.85f * softdiode(y); }
static float sh_oct(float x) { /* full-wave rectifier doubles the pitch, then clips */
    float y = sqrt_(x * x + 0.0025f); D.tc += 0.0003f * (y - D.tc); return softdiode(1.6f * (y - D.tc) + 0.12f * x);
}
static float sh_fold(float x) { return sin1(0.16f * clampf(x, -60, 60)); }   /* every fold adds another set of harmonics */
static float drive_tick(float x) {
    float clean = 0, in = x, y; D.cd[D.cp & 31] = x;
    if (mu_zone == D_OVER) clean = 0.8f * D.cd[(D.cp - 27) & 31]; /* 720 Hz: mids driven, bass stays clean, both arriving together */
    D.hp1 += D.hpc * (x - D.hp1); x -= D.hp1;
    float a = absf(in); D.env += (a > D.env ? 0.02f : 0.0004f) * (a - D.env);
    D.touch += (a > D.touch ? 0.03f : 0.0007f) * (a - D.touch);
    float b = absf(x); D.fast += (b > D.fast ? 0.05f : 0.0012f) * (b - D.fast);
    D.gt += D.dg; D.amp += D.da; D.gate += D.dgate;
    float e = clampf(D.env * 4, 0, 1);
    D.bias = mu_zone == D_FUZZ ? 0.25f + 0.5f * e : 0.12f - 0.35f * e; /* fuzz gates as notes die; tubes shift bias when hit hard */
    if (mu_zone == D_TAPE) x += 1.2f * (x - lp1(&D.e1, x, 0.30f));
    x = lp1(&D.lp, x, D.pre) * D.g * D.gt;
    switch (mu_zone) {
    case D_TAPE:  y = os_run(&D.os, x, tape_shape); y = lp1(&D.e2, y, 0.30f) * 0.5455f + 0.4545f * y; break;
    case D_TUBE:  y = os_run8(&D.os, x, sh_tube); break;
    case D_OVER:  y = os_run(&D.os, x, sh_over); break;
    case D_TRANS: y = os_run(&D.os, x, sh_trans); break;
    case D_DIST:  y = os_run8(&D.os, x, sh_dist); break;
    case D_FUZZ:  y = os_run8(&D.os, x, sh_fuzz); break;
    case D_OCT:   y = os_run8(&D.os, x, sh_oct); break;
    default:      y = os_run8(&D.os, x, sh_fold); break;
    }
    D.cp = (D.cp + 1) & 31; y += clean; D.dc += 0.0022f * (y - D.dc); y -= D.dc;
    y = bq(&D.body, bq(&D.scoop, y));
    y = lp1(&D.post, y, D.tone); y = lp1(&D.post2, y, 0.75f);
    return D.lvl * y * D.amp * D.gate;
}
const Effect fx_drive = { drive_init, drive_ctl, drive_tick, 3, D_COUNT, 27, 0 };

/* ================= Delay =================
 * k[0] REPEATS  k[1] MIX  k[2] TIME 40 ms .. 2.7 s (reverse: 80 ms .. 1.34 s)  k[3] per type  k[4] TYPE */
enum { E_DIGITAL, E_TAPE, E_BBD, E_MODUL, E_MULTI, E_REVERSE, E_AMBIENT, E_COUNT };
#define E_MAX 121400
/* The long line holds 16-bit samples, twice as many as floats would fit. They are stored as square roots, which
 * keeps the steps fine for quiet sounds, so fading repeats stay clean. Range +-4. */
typedef struct { int16_t *b; int n, w; } Line16;
SI void ln_init(Line16 *d, int n) { d->b = (int16_t *)(void *)mu_alloc((n + 1) / 2); d->n = n; d->w = 0; }
SI void ln_push(Line16 *d, float x) {
    float c = 16383.5f * sqrt_(clampf(absf(x), 0, 3.999f)); int i = (int)(c + 0.5f);
    d->b[d->w] = (int16_t)(x < 0 ? -i : i); if (++d->w >= d->n) d->w = 0;
}
SI float ln_read(const Line16 *d, int k) { int i = d->w - k; float c = (float)d->b[i < 0 ? i + d->n : i]; return c * absf(c) * 3.7255e-9f; }
SI float ln_cub(const Line16 *d, float k) { int i = (int)k; return hermite(ln_read(d, i - 1), ln_read(d, i), ln_read(d, i + 1), ln_read(d, i + 2), k - (float)i); }
#define REV_X 800
struct Dly {
    Line16 d; Delay ap[4]; Biquad lp; Lfo w, f, m; float t, t2, tt, xf, fb, c, lc, hc, l1, l2, hp, bump, sg, wow, flt, grit, env, sm, pg;
    int pat, pwant, rp[2], rT[2], rt;
};
FITS(Dly);
#define E STATE(Dly, SL_DELAY)
#define E_PATS 5
static const float pat_t[E_PATS][4] = { { .25f, .5f, .75f, 1 }, { .375f, .75f, .875f, 1 }, { .3333333f, .5f, .8333333f, 1 }, { .236f, .382f, .618f, 1 }, { .4f, .65f, .85f, 1 } };
static const float pat_g[E_PATS][4] = { { .45f, .55f, .65f, .85f }, { .75f, .7f, .35f, .7f }, { .7f, .45f, .6f, .8f }, { .8f, .65f, .55f, .75f }, { .2f, .4f, .65f, .95f } };
static void delay_init(void) {
    static const short al[4] = { 337, 521, 787, 1103 };
    float *p = (float *)&E; for (unsigned i = 0; i < sizeof E / 4; i++) p[i] = 0;
    ln_init(&E.d, E_MAX); for (int i = 0; i < 4; i++) dl_init(&E.ap[i], al[i]);
    E.xf = 1; E.pat = -1; E.pg = 1; E.rp[1] = -1;
}
/* Tape and BBD: normal repeats up to 85 % of the knob, then past unity so the loop sings on its own, held by
 * its saturation. When bypassed the loop drops back below unity so nothing drones on forever. */
static float e_howl(float k, float top) { float f = k < 0.85f ? k * 1.08f : lerp(0.918f, top, (k - 0.85f) * 6.6666667f); return mu_active ? f : clampf(f, 0, 0.85f); }
static void delay_ctl(const float *k) {
    int z = mu_zone; float c = k[3];
    E.tt = (z == E_REVERSE ? expmap(k[2], 0.080f, 4.07f) : expmap(k[2], 0.040f, 6.08f)) * FS;
    if (mu_tapped > 0) E.tt = z == E_REVERSE ? clampf(mu_tapped, 0.080f * FS, 1.34f * FS) : clampf(mu_tapped, 0.040f * FS, E_MAX - 2400);
    if (E.t == 0) { E.t = E.tt; E.rT[0] = (int)E.tt; }
    E.rt = (int)E.tt; E.c = c; mu_beat = E.tt;
    E.fb = 0.95f * k[0];
    if (z == E_REVERSE) E.fb = 0.80f * k[0];                  /* overlapping slices add up, so the loop needs headroom */
    E.lc = 1; E.hc = 0.0025f;
    if (z == E_DIGITAL || z == E_REVERSE) {                   /* TONE: noon untouched, left darker, right thinner */
        if (c < 0.48f) E.lc = pole(expmap(c / 0.48f, 900, 4.4f));
        if (c > 0.52f) E.hc = pole(expmap((c - 0.52f) / 0.48f, 20, 5.6f));
    } else if (z == E_TAPE) {                                 /* AGE */
        E.sg = 1.5f + 1.5f * c; E.hc = 0.010f; E.wow = 10 + 150 * c * c; E.flt = 0.8f + 6 * c * c;
        lfo_rand(&E.w, 1.1f); lfo_sine(&E.f, 7.3f, 0); bq_lp(&E.lp, expmap(1 - c, 2300, 1.7f), 0.65f);
        E.fb = e_howl(k[0], 1.3f);
    } else if (z == E_BBD) {                                  /* GRIT; a 4096-stage chip loses bandwidth as its clock slows */
        float clk = 4096 * FS / (2 * clampf(E.t, 1000, E_MAX));
        E.sg = 1.4f + 3.1f * c * c; E.hc = 0.013f; bq_lp(&E.lp, clampf(0.42f * clk, 1500, 6500) * (1.15f - 0.4f * c), 0.68f);
        lfo_rand(&E.w, 0.7f); E.wow = 5; E.flt = 0; E.fb = e_howl(k[0], 1.3f);
    } else if (z == E_MODUL) {                                /* MOVEMENT */
        E.wow = 8 + 230 * c * c; lfo_sine(&E.w, 0.55f, 0); lfo_sine(&E.m, 0.37f, 0.3f); E.lc = pole(9000);
    } else if (z == E_MULTI) {                                /* PATTERN */
        int n = (int)(c * E_PATS); E.pwant = n >= E_PATS ? E_PATS - 1 : n; if (E.pat < 0) E.pat = E.pwant;
        if (E.pg <= 0.001f) E.pat = E.pwant;
        E.lc = pole(8000); E.fb = 0.85f * k[0];
    } else { E.sm = 0.15f + 0.6f * c; E.lc = pole(6500 - 2500 * c); E.hc = 0.010f; E.fb = 0.93f * k[0]; }
}
static float e_tap(float t) { return ln_read(&E.d, (int)clampf(t, 1, E_MAX)); }
/* heads for the types that jump to a new time instead of bending pitch */
static float e_heads(float t, float *last) {
    if (mu_zone != E_MULTI) return *last = e_tap(mu_zone == E_AMBIENT ? t - 2748 : t);
    float y = 0; for (int i = 0; i < 4; i++) { float v = e_tap(t * pat_t[E.pat][i]); y += 0.6f * pat_g[E.pat][i] * v; *last = v; }
    return y;
}
static float e_jump(float *last) {
    float y = e_heads(E.t, last);
    if (E.xf < 1) {
        float l2, y2 = e_heads(E.t2, &l2), g = E.xf * E.xf * (3 - 2 * E.xf);
        y += g * (y2 - y); *last += g * (l2 - *last); E.xf += 1.0f / 1100;
        if (E.xf >= 1) { E.t = E.t2; E.xf = 1; }
    } else if (absf(E.tt - E.t) > 1) { E.t2 = E.tt; E.xf = 0; }
    return y;
}
SI void e_glide(void) { E.t += clampf(0.00012f * (E.tt - E.t), -4, 4); }
static float delay_tick(float x) {
    float y, f;
    switch (mu_zone) {
    case E_TAPE: {
        e_glide(); float w = E.wow * lfo_tick(&E.w) + E.flt * lfo_tick(&E.f);
        y = ln_cub(&E.d, clampf(E.t + w, 4, E_MAX - 4)); y = bq(&E.lp, y); y -= lp1(&E.hp, y, E.hc);
        y += 0.2f * lp1(&E.bump, y, 0.016f); f = y;
        ln_push(&E.d, sat(E.sg * (x + E.fb * 0.92f * f)) / E.sg); return y; }
    case E_BBD: {
        e_glide(); y = ln_cub(&E.d, clampf(E.t + E.wow * lfo_tick(&E.w), 4, E_MAX - 4));
        float a = absf(y); E.env += (a > E.env ? 0.01f : 0.0006f) * (a - E.env);
        y += 0.05f * E.c * E.c * E.env * noise();             /* the compander lets hiss breathe with the note */
        y = bq(&E.lp, y); y -= lp1(&E.hp, y, E.hc);
        float s = E.sg * (x + E.fb * 0.95f * y); s = sat(s + 0.12f * E.c * s * s); ln_push(&E.d, s / E.sg); return y; }
    case E_MODUL: {
        e_glide(); float a = E.wow * lfo_tick(&E.w), b = E.wow * lfo_tick(&E.m);
        float p = ln_cub(&E.d, clampf(E.t + a, 4, E_MAX - 4)), q = ln_cub(&E.d, clampf(E.t - b, 4, E_MAX - 4));
        y = 0.62f * (p + q); f = lp1(&E.l1, p, E.lc); break; }
    case E_REVERSE:
        y = 0;
        for (int j = 0; j < 2; j++) if (E.rp[j] >= 0) {
            int r = E.rp[j], T = E.rT[j]; float g = r < REV_X ? (float)r / REV_X : r > T ? (float)(T + REV_X - r) / REV_X : 1;
            y += sqrt_(g) * ln_read(&E.d, 2 * r + 1);
            if (r == T) { E.rp[!j] = 0; E.rT[!j] = E.rt; }
            E.rp[j] = r >= T + REV_X ? -1 : r + 1;
        }
        y = lp1(&E.l1, y, E.lc); y -= lp1(&E.hp, y, E.hc); f = y; ln_push(&E.d, x + safety(E.fb * f)); return y;
    case E_MULTI:
        E.pg += 0.004f * ((E.pat == E.pwant ? 1.0f : -0.01f) - E.pg);
        y = E.pg * e_jump(&f); f = lp1(&E.l1, f, E.lc); break;
    case E_AMBIENT:
        y = e_jump(&f); f = lp1(&E.l1, f, E.lc); f -= lp1(&E.hp, f, E.hc); f = x + safety(E.fb * f);
        for (int i = 0; i < 4; i++) f = ap_tick(&E.ap[i], f, E.sm);
        ln_push(&E.d, f); return y;
    default:
        y = e_jump(&f); f = y = lp1(&E.l1, y, E.lc); y -= lp1(&E.hp, y, E.hc); f = y;
        ln_push(&E.d, x + safety(E.fb * f)); return y;
    }
    f -= lp1(&E.hp, f, E.hc);
    ln_push(&E.d, x + safety(E.fb * f));
    return y;
}
const Effect fx_delay = { delay_init, delay_ctl, delay_tick, 0, E_COUNT, 0, 0 };

/* ================= Modulation =================
 * k[0] DEPTH  k[1] MIX  k[2] RATE  k[3] per type  k[4] TYPE */
enum { M_CHORUS, M_ENSEMBLE, M_FLANGER, M_PHASER, M_VIBRATO, M_TREMOLO, M_ROTARY, M_RING, M_COUNT };
struct Mod { Delay d, d2; Biquad xo[4]; Lfo l[6]; float dep, fb, fbs, lp, s[8], a, da, hp, w, x1, x2, amt, ph, inc, hr, dr, c; };
FITS(Mod);
#define ROT_BASE 22
#define M STATE(Mod, SL_MOD)
static void mod_init(void) {
    dl_init(&M.d, 2200); dl_init(&M.d2, 400);
    float *p = (float *)&M.l; for (unsigned i = 0; i < (sizeof M - ((char *)p - (char *)&M)) / 4; i++) p[i] = 0;
    if (mu_zone == M_ROTARY) {                               /* 24 dB/octave crossover whose halves stay in phase */
        mu_lat = ROT_BASE;
        for (int i = 0; i < 4; i++) { M.xo[i].s1 = M.xo[i].s2 = 0; if (i < 2) bq_lp(&M.xo[i], 800, 0.7071f); else bq_hp(&M.xo[i], 800, 0.7071f); }
    }
}
static void mod_ctl(const float *k) {
    static const float lo[M_COUNT] = { 0.12f, 0.15f, 0.04f, 0.05f, 0.8f, 0.8f, 0.7f, 15 }, oc[M_COUNT] = { 5.6f, 3.6f, 6.6f, 7.2f, 3.4f, 4.4f, 3.5f, 7.6f };
    int z = mu_zone; float hz = expmap(k[2], lo[z], oc[z]);
    if (mu_held > 0) hz = z == M_ROTARY ? (C_.hold && hz < 6.8f ? 6.8f : hz) : clampf(hz * exp2_(2.0f * mu_held), 0, lo[z] * exp2_(oc[z]) > hz ? lo[z] * exp2_(oc[z]) : hz);
    M.dep = k[0]; M.fb = k[3];
    if (z <= M_PHASER && z != M_ENSEMBLE)
        for (int i = 0; i < 3; i++) lfo_sine(&M.l[i], z == M_CHORUS ? hz * (1 + 0.13f * (float)i) : hz, (float)i / 3.0f);
    if (z == M_PHASER) { float f = expmap(0.5f + 0.5f * k[0] * M.l[0].v, 180, 3.9f), c = 3.14159265f * f / FS, t = (1 - c) / (1 + c); M.da = (t - M.a) / CTL; }
    if (z == M_ENSEMBLE) for (int i = 0; i < 3; i++) { lfo_sine(&M.l[i], hz, (float)i / 3.0f); lfo_sine(&M.l[i + 3], 5.9f, (float)i / 3.0f); }
    if (z == M_VIBRATO) { /* DEPTH is in pitch, so it stays the same when the rate changes; knob 4 = DRIFT */
        lfo_sine(&M.l[0], hz * (1 + 0.25f * M.fb * M.l[1].v), 0); lfo_rand(&M.l[1], 1.7f);
        M.amt = 0.038f * k[0] * k[0] * FS / (6.2831853f * hz);
    }
    if (z == M_TREMOLO) lfo_sine(&M.l[0], hz, 0);
    if (z == M_ROTARY) { /* the light horn spins up quickly, the heavy drum takes its time */
        if (M.hr == 0) { M.hr = hz; M.dr = 0.86f * hz; }
        M.hr += 0.0006f * (hz - M.hr); M.dr += 0.00018f * (0.86f * hz - M.dr);
        lfo_sine(&M.l[0], M.hr, 0); lfo_sine(&M.l[1], M.hr, 0.31f); lfo_sine(&M.l[2], M.dr, 0.1f); M.amt = 1 + 9 * k[3] * k[3];
    }
    if (z == M_RING) { M.inc = hz / FS; M.c = pole(expmap(k[3], 700, 4.6f)); }
}
static float mod_tick(float x) {
    float v0 = lfo_tick(&M.l[0]), y;
    switch (mu_zone) {
    case M_CHORUS: {                                         /* three voices, filtered like a BBD */
        dl_push(&M.d, x + 0.45f * M.fb * M.fbs);
        float dp = 12 + 170 * M.dep * M.dep;
        y = dl_cub(&M.d, 420 + dp * v0) + dl_cub(&M.d, 610 + dp * lfo_tick(&M.l[1])) - dl_cub(&M.d, 830 + dp * lfo_tick(&M.l[2]));
        y = lp1(&M.lp, y, 0.62f); M.hp += 0.012f * (y - M.hp); M.fbs = 0.5f * y;
        return 0.72f * (y - M.hp); }
    case M_ENSEMBLE: {                                       /* string machine: slow and fast three-phase wobble; knob 4 = the fast one */
        dl_push(&M.d, x); float a = 20 + 130 * M.dep, b = 1 + 13 * M.fb;
        y = dl_cub(&M.d, 330 + a * v0 + b * lfo_tick(&M.l[3])) + dl_cub(&M.d, 330 + a * lfo_tick(&M.l[1]) + b * lfo_tick(&M.l[4]))
          + dl_cub(&M.d, 330 + a * lfo_tick(&M.l[2]) + b * lfo_tick(&M.l[5]));
        return 0.62f * lp1(&M.lp, y, 0.66f); }
    case M_FLANGER: {                                        /* exponential sweep, 0.25 .. 9 ms */
        y = dl_cub(&M.d, clampf(11 * exp2_(2.6f + 2.55f * M.dep * v0), 3, 2100));
        M.fbs = lp1(&M.lp, y, 0.7f); dl_push(&M.d, x + sat(0.93f * M.fb * M.fbs));
        return y * (1 - 0.35f * M.fb); }
    case M_PHASER:                                           /* eight stages, four notches */
        M.a += M.da; y = x - sat(0.88f * M.fb * M.fbs);
        for (int i = 0; i < 8; i++) { float t = M.s[i] - M.a * y; M.s[i] = y + M.a * t; y = t; }
        M.fbs = y; return y * (1 - 0.3f * M.fb);
    case M_VIBRATO:
        dl_push(&M.d, x); M.w += 0.001f * (M.amt - M.w);
        return dl_cub(&M.d, clampf(400 + M.w * v0 + 60 * M.fb * M.dep * lfo_tick(&M.l[1]), 3, 2100));
    case M_TREMOLO: {                                        /* knob 4 = SHAPE, round to choppy */
        float q = 1 + 14 * M.fb * M.fb, s = 0.5f + 0.5f * sat(q * v0) / sat(q);
        M.w += 0.03f * (1 - M.dep * (1 - s) - M.w);
        return x * M.w * (1 + 0.5f * M.dep); }
    case M_ROTARY: {                                         /* cabinet drive, crossover, horn and drum. One pickup point and equal
                                                              * average delays: anything else combs in mono */
        x = sat(M.amt * x) / sqrt_(M.amt);
        float lo = bq(&M.xo[1], bq(&M.xo[0], x)), hi = bq(&M.xo[3], bq(&M.xo[2], x)), v1 = lfo_tick(&M.l[1]), v2 = lfo_tick(&M.l[2]), dp = 17 * M.dep;
        dl_push(&M.d, hi); dl_push(&M.d2, lo);
        y = dl_cub(&M.d, ROT_BASE + dp * v0) * (1 + 0.6f * M.dep * v1);
        lp1(&M.lp, y, 0.62f + 0.28f * M.dep * v1);           /* the horn is brighter facing you */
        return 0.62f * (M.lp + dl_cub(&M.d2, ROT_BASE + 0.35f * dp * v2) * (1 + 0.35f * M.dep * v2)); }
    default:                                                 /* ring modulator: half depth = AM, full = carrier only; knob 4 = TONE */
        M.ph += M.inc; if (M.ph >= 1) M.ph -= 1;
        y = x * (1 - M.dep + M.dep * sin1(M.ph)) * (1 + 0.7f * M.dep);
        return lp1(&M.lp, y, M.c);
    }
}
const Effect fx_mod = { mod_init, mod_ctl, mod_tick, 0, M_COUNT, 0,
    1 << M_ENSEMBLE | 1 << M_VIBRATO | 1 << M_TREMOLO | 1 << M_ROTARY | 1 << M_RING };
