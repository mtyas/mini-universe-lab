/* SPDX-License-Identifier: MIT
 * Furnace: nine ways to overheat a signal. Each one models what happens inside a different thing, with its own memory,
 * instead of one curve with nine equalizers.
 * A drive  B noise gate (far left: off; further right: higher and snappier)  C level (noon = as loud as the guitar)  D tone (noon = as is)  E character, different for each */
#include "over.h"
#include "furnace_levels.h"
enum { F_VELVET, F_TAPE, F_IRON, F_EDGE, F_STACK, F_FUZZ, F_OCTAVE, F_ORIGAMI, F_WRECK };
typedef struct { float c, hp, lp; } Stage;          /* charge on the coupling capacitor, what passes it, Miller capacitance */
struct Furnace {
    Os os; Stage st[3]; int g, hold, open, flip, cnt; float kd, drive, dd, e, ref, inv, key, kl, kh, gate, th, up, dn;
    float hpc, hp, prc, pr, lvl, dl, gl, gh, tl, tc, p1, p2, pc, dc, env, slow, a, b, c, d, h1, h2, v, play[4], flux, last, lo1, lo2, sub, sg, sh, rate, bits, ph, wob, lfo;
    Biquad q[4]; int nq;
};
FITS(Furnace);
#define F STATE(Furnace, SL_DRIVE)
/* ---------- what each position does to one (oversampled) sample ---------- */
/* A tube: bends early on one side; when the grid is driven positive it draws current and charges the capacitor before it, so
 * hard playing pushes the working point down and it needs a moment to come back. That is the "bloom" and the "choke". */
#define TUBE_LP 0.6f
SI float tube(Stage *s, float x, float grid, float leak) {
    s->lp += TUBE_LP * (x - s->lp); float v = s->lp - s->c; if (v > 0.6f) { s->c += grid * (v - 0.6f); } s->c -= leak * s->c;
    float y = v > 0 ? sat(v * 0.95f) : 1.5f * sat(v * 0.62f); s->hp += 0.0004f * (y - s->hp); return y - s->hp;
}
static float sh_velvet(float x) {
    float y = tube(&F.st[0], x * 0.8f + F.a, 0.0010f, 0.00012f); y = tube(&F.st[1], -y * F.b - F.a * 0.6f, 0.0010f, 0.00012f);
    return -y;
}
/* Tape: magnetism follows the field only after it has moved far enough, a little different for each grain: four of them here. */
static float sh_tape(float x) {
    float y = 0; static const float r[4] = { 0.03f, 0.10f, 0.24f, 0.5f }; x = sat(x * 0.8f) * 1.25f;
    for (int i = 0; i < 4; i++) { float w = r[i] * F.a; if (F.play[i] < x - w) F.play[i] = x - w; else if (F.play[i] > x + w) F.play[i] = x + w; y += F.play[i]; }
    return sat(0.36f * y);
}
/* Iron: a core can only hold so much magnetism, and that is the sum of the signal over time: low notes fill it first. */
static float sh_iron(float x) {
    F.flux += F.a * x - 0.0009f * F.flux; F.flux = clampf(F.flux, -6, 6); float m = F.flux, y = sat(m * 1.1f); if (m > F.v + 0.05f) F.v = m - 0.05f; else if (m < F.v - 0.05f) F.v = m + 0.05f;
    y = 0.75f * y + 0.25f * sat(1.1f * F.v); float o = (y - F.last) / F.a; F.last = y; return 0.8f * o + 0.35f * sat(x * F.b);
}
/* Diodes across an amplifier with a small capacitor: the harder they conduct, the quicker they follow. Germanium bends early
 * and never quite flattens, silicon later, an LED late and hard. */
static float sh_edge(float x) {
    float a = absf(x), k = F.a, t = x / (1 + a), h = clampf(x * 0.6f, -1, 1); h = 1.5f * h - 0.5f * h * h * h; t = lerp(t, h, k); if (x < 0) t *= F.b;
    float c = 0.06f + 0.10f * a; F.v += (c > 0.8f ? 0.8f : c) * (t - F.v); return F.v;
}
static float sh_stack(float x) {
    float y = tube(&F.st[0], x * F.c, 0.0012f, 0.0001f); y = tube(&F.st[1], -y * F.a, 0.0022f, 0.00015f); y = tube(&F.st[2], -y * F.b, 0.0022f, 0.00015f);
    return -sat(y * 1.7f * F.c);                    /* the power amp: less voltage left while it works hard */
}
/* Two transistors and a tired battery: the second one's working point is off, so only the strong part of a note gets through. */
static float sh_fuzz(float x) {
    float y = x > 0 ? x / (1 + 0.55f * x) : x / (1 - 0.9f * x); F.h1 += 0.0006f * (y - F.h1); y = (y - F.h1) * F.b;
    float v = y - F.st[0].c - F.a; if (v > 0) F.st[0].c += 0.0009f * (v > 4 ? 4 : v); F.st[0].c -= 0.00011f * F.st[0].c;
    v = v + 0.5f; v = v < 0 ? 0.08f * v / (1 - v) : v; F.v += 0.2f * (clampf(v, -1, 1) * (1.5f - 0.5f * clampf(v * v, 0, 1)) - F.v); return F.v;
}
static float sh_octave(float x) {
    float r = sqrt_(x * x + 0.004f) + 0.07f * x; F.h1 += 0.0003f * (r - F.h1); float y = lerp(x, 2.0f * (r - F.h1), F.a); /* the two halves are never quite equal */
    F.v += 0.16f * (sat(1.25f * y + 0.08f) - F.v); return F.v;
}
static float sh_origami(float x) {
    float y = sin1(0.16f * clampf(x + F.a, -40, 40)); return 0.75f * y + 0.4f * sin1(0.16f * y * F.b); /* folded, then the folded paper folded again */
}
/* ---------- setting up ---------- */
static const float lo_[9] = { .5f, .5f, .5f, .8f, .9f, 3, 2, .7f, .7f }, oct_[9] = { 4.6f, 4.2f, 4.2f, 6.0f, 5.6f, 6.2f, 5.0f, 4.0f, 4.4f }, hp_[9] = { 25, 20, 16, 240, 110, 60, 90, 40, 40 }, pre_[9] = { 14000, 18000, 18000, 9000, 9000, 6000, 3200, 4500, 14000 }, post_[9] = { 11000, 14000, 14000, 7500, 9000, 6000, 6500, 9000, 9000 };
static void start(int g) {
    float *p = (float *)&F; for (unsigned i = 0; i < sizeof F / 4; i++) p[i] = 0;
    os_init(&F.os); F.g = g; F.ref = 0.02f; F.inv = 50; F.sg = 1; F.hold = 0; mu_lat = 28;
}
static float loud(int g, float d, float e) { /* measured by tools/test_furnace.py: dB at five drives and three characters */
    int i = (int)(d * 4), j = (int)(e * 2); if (i > 3) i = 3; if (j > 1) j = 1; float a = d * 4 - (float)i, b = e * 2 - (float)j; const float (*t)[5] = level_[g];
    return exp2_(0.166096f * lerp(lerp(t[j][i], t[j][i + 1], a), lerp(t[j + 1][i], t[j + 1][i + 1], a), b));
}
static void ctl(const float *k) {
    int g = F.g; float e = k[4], d = expmap(k[0], lo_[g], oct_[g]); const float T = CTL / FS; F.e = e;
    F.dd = (d - F.drive) / CTL; F.dl = (loud(g, k[0], e) * 4 * k[2] * k[2] - F.lvl) / CTL;
    F.hpc = pole(hp_[g]); F.prc = pole(g == F_STACK || g == F_EDGE ? clampf(260000 / d, 3800, pre_[g]) : pre_[g]); F.pc = pole(post_[g]);
    float t = 2 * k[3] - 1; F.gl = exp2_(-1.2f * t); F.gh = exp2_(t < 0 ? 2.6f * t : 1.7f * t); F.tc = pole(850);
    /* gate */
    F.th = k[1] < 0.03f ? 0 : expmap(k[1], 0.0032f, 6); F.up = 0.05f; F.kd = expmap(k[1], 0.0011f, 2.2f); F.dn = 1 - exp2_(-1.4427f / (FS * expmap(k[1], 0.12f, -4.3f)));
    if (F.key > F.th || F.th <= 0) { F.open = 1; F.hold = (int)(40 - 32 * k[1]); } else if (F.key > 0.5f * F.th && F.open) F.hold = F.hold > 6 ? F.hold : 6; else if (F.hold > 0) F.hold--; else F.open = 0;
    /* how loud this guitar arrives: rises at once, falls over half a minute of playing, sooner if it was only a pop */
    if (F.slow > 0.0008f && F.slow > 0.02f * F.ref) F.ref -= F.ref * T * (F.slow < 0.15f * F.ref ? 0.2f : 0.03f); if (F.ref < 0.004f) F.ref = 0.004f;
    F.inv += 0.2f * (1 / F.ref - F.inv);
    F.nq = 0; float n = F.env > 1 ? 1 : F.env;
    switch (g) {
    case F_VELVET: F.a = 0.05f + 0.75f * e - 0.2f * n; F.b = 1.6f; break;                                  /* symmetric .. leaning hard on one side */
    case F_TAPE: F.a = 0.4f + 1.6f * e; bq_peak(&F.q[0], expmap(e, 45, 1.3f), 0.8f, 2 + 3 * e); bq_lp(&F.q[1], expmap(e, 17000, -2.1f), 0.6f); F.nq = 2; break; /* new, fast .. worn, slow */
    case F_IRON: F.a = expmap(e, 0.0025f, 2.6f); F.b = 0.8f + 0.8f * e; bq_peak(&F.q[0], 75, 0.8f, 1 + 4 * e); F.nq = 1; break;
    case F_EDGE: F.a = e; F.b = 0.82f + 0.18f * e; bq_peak(&F.q[0], 720, 0.6f, 4 - 3 * e); F.nq = 1; break;
    case F_STACK: F.a = 1.5f + 0.09f * d; F.b = 1.4f + 0.03f * d; F.c = 1 - 0.28f * n;                       /* small open box .. big closed one */
        bq_hp(&F.q[0], expmap(e, 120, -0.8f), 1.0f); bq_peak(&F.q[1], expmap(e, 420, -0.3f), 0.8f, -2 - 6 * e); bq_peak(&F.q[2], expmap(e, 2300, 0.55f), 1.1f, 6); bq_lp(&F.q[3], expmap(e, 5600, -0.35f), 0.85f); F.nq = 4; break;
    case F_FUZZ: F.a = -0.45f + 1.9f * e * e; F.b = 5; bq_peak(&F.q[0], 650, 0.7f, -4); bq_peak(&F.q[1], 110, 0.7f, 3); F.nq = 2; break;
    case F_OCTAVE: F.a = clampf(2 * e - 0.9f, 0, 1); F.sub = clampf(1.15f - 2.4f * e, 0, 1); bq_peak(&F.q[0], 700, 0.7f, -3); F.nq = 1; break;  /* below .. plain fuzz .. above */
    case F_ORIGAMI: F.lfo += T * (0.13f + 0.5f * e); if (F.lfo >= 1) F.lfo -= 1; F.a = e * (1.6f * sin1(F.lfo) * clampf(6 * n, 0, 1) + 2.2f * n); F.b = 2 + 2.5f * n * e; break; /* still .. moving */
    default: F.rate = expmap(e, 1, -4.6f) * (0.8f + 0.2f * n); F.bits = expmap(e, 200, -6); break;
    }
}
static float wreck(float x) { /* numbers that run out, a converter that cannot keep up, and a torn paper cone */
    F.ph += F.rate * (1 + 0.06f * F.e * F.wob);
    if (F.ph >= 1) { F.ph -= (float)(int)F.ph; F.wob = noise(); float w = 0.5f * x + 0.5f; w -= (float)((int)(w + 64) - 64); w = 2 * w - 1;   /* overflow: out at the top, in at the bottom */
        w = lerp(sat(x), w, clampf(1.2f * F.e, 0, 0.55f)); F.sh = (float)((int)(w * F.bits + 1024.5f) - 1024) / F.bits; }
    F.v += (0.25f + 0.55f * clampf(F.rate, 0, 1)) * (F.sh - F.v);
    float y = F.v, a = absf(y); if (a > 0.55f) y += (a - 0.55f) * noise() * (0.35f + 0.5f * F.e); return y;                                  /* it rattles only where it moves far */
}
static float run(float x) {
    int g = F.g; float a = absf(x); if (a > F.ref) F.ref += 0.012f * (a - F.ref);
    F.slow += (a > F.slow ? 0.02f : 0.0005f) * (a - F.slow); if (F.ref > 0.5f) F.ref = 0.5f;
    x *= F.inv; F.drive += F.dd; F.lvl += F.dl;
    /* the gate listens to the clean guitar without rumble or hiss, and closes the distorted one */
    F.kl += 0.35f * (x - F.kl); F.kh += 0.011f * (F.kl - F.kh); a = absf(F.kl - F.kh); F.key += (a > F.key ? 0.4f : F.kd) * (a - F.key);
    F.gate += F.open ? F.up * (1 - F.gate) : -F.dn * F.gate;
    a = absf(x); F.env += (a > F.env ? 0.010f : 0.0005f) * (a - F.env);
    F.hp += F.hpc * (x - F.hp); float in = x, y; x -= F.hp; x = lp1(&F.pr, x, F.prc);
    if (g == F_OCTAVE) { /* octave below: turn the wave over at every second crossing of its lowest part */
        F.lo1 += 0.030f * (in - F.lo1); F.lo2 += 0.030f * (F.lo1 - F.lo2); float s = F.lo2, h = 0.12f * F.env;
        if (F.flip ? s < -h : s > h) { F.flip = !F.flip; if (F.flip) F.cnt ^= 1; } F.sg += 0.02f * ((F.cnt ? 1.0f : -1.0f) - F.sg);
        x = lerp(x, 1.7f * F.lo1 * F.sg, F.sub);
    }
    x *= F.drive;
    switch (g) {
    case F_VELVET: y = os_run8(&F.os, x, sh_velvet); break;
    case F_TAPE: x += 1.1f * (x - lp1(&F.c, x, 0.3f)); y = os_run(&F.os, x, sh_tape); y = lp1(&F.d, y, 0.3f) * 0.524f + 0.476f * y; break; /* treble lifted going on, lowered coming off */
    case F_IRON: y = os_run(&F.os, x, sh_iron); break;
    case F_EDGE: y = os_run8(&F.os, x, sh_edge) + 0.5f * sat(F.hp); break;                                        /* the lows stay clean underneath */
    case F_STACK: y = os_run(&F.os, x, sh_stack); break;
    case F_FUZZ: y = os_run8(&F.os, x, sh_fuzz); break;
    case F_OCTAVE: y = os_run8(&F.os, x, sh_octave); break;
    case F_ORIGAMI: y = os_run8(&F.os, x, sh_origami); break;
    default: y = wreck(x); break;
    }
    F.dc += 0.0022f * (y - F.dc); y -= F.dc;
    for (int i = 0; i < F.nq; i++) y = bq(&F.q[i], y);
    F.tl += F.tc * (y - F.tl); y = F.tl * F.gl + (y - F.tl) * F.gh; y = lp1(&F.p1, y, F.pc); y = lp1(&F.p2, y, 0.8f);
    return clampf(y * F.lvl * F.ref * F.gate, -4, 4);
}
#define START(n) static void s##n(void) { start(n); }
START(0) START(1) START(2) START(3) START(4) START(5) START(6) START(7) START(8)
#define FX(n) { s##n, ctl, run, 2, 0, 28, 0 }
const Effect fu_fx[9] = { FX(0), FX(1), FX(2), FX(3), FX(4), FX(5), FX(6), FX(7), FX(8) };
