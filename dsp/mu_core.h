/* Shared DSP building blocks. Freestanding C, single-precision float, no libm,
 * so the same source builds for the PC simulator and for the pedal's chip. */
#ifndef MU_CORE_H
#define MU_CORE_H
#include <stdint.h>

#ifndef MU_SET
#define MU_SET 0                    /* which firmware: 0 Lab, 1 Masquerade, 2 Night Shift, 3 Furnace, 4 Terrarium, 5 Matter */
#endif
#define FS 44100.0f
#define CTL 16                      /* samples per control tick */
#define ARENA_FLOATS (288 * 1024 / 4) /* the pedal's free SRAM pool */
#define SI static inline

/* ---------- maths ---------- */
SI float clampf(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
SI float absf(float x) { return x < 0 ? -x : x; }
SI float lerp(float a, float b, float t) { return a + (b - a) * t; }
SI float exp2_(float x) {
    x = clampf(x, -40.0f, 40.0f);
    int i = (int)(x + 64.0f) - 64;
    float f = x - (float)i;
    union { uint32_t u; float f; } v = { (uint32_t)(i + 127) << 23 };
    return v.f * (1.0f + f * (0.6931472f + f * (0.2402265f + f * (0.0555041f + f * (0.0096181f + f * 0.0013333f)))));
}
/* sine of a phase in turns */
SI float sin1(float p) {
    p -= (float)(int)p; if (p < 0) p += 1.0f;
    float x = p < 0.25f ? p : p < 0.75f ? 0.5f - p : p - 1.0f;
    float y = x * 6.2831853f, y2 = y * y;
    return y * (1.0f + y2 * (-0.16666667f + y2 * (0.008333333f + y2 * (-0.00019841f + y2 * 0.0000027f))));
}
SI float sqrt_(float x) {
    if (x <= 0) return 0;
    union { float f; uint32_t u; } v = { x };
    v.u = 0x5f375a86u - (v.u >> 1);
    float r = v.f;
    for (int i = 0; i < 3; i++) r *= 1.5f - 0.5f * x * r * r;
    return x * r;
}
SI float expmap(float k, float lo, float log2ratio) { return lo * exp2_(k * log2ratio); }
/* one-pole coefficient for a cutoff in Hz */
SI float pole(float hz) { return 1.0f - exp2_(-9.0647203f * hz / FS); }
/* smooth saturation, exact +-1 beyond +-3 */
SI float sat(float x) { x = clampf(x, -3.0f, 3.0f); float q = x * x; return x * (27.0f + q) / (27.0f + 9.0f * q); }
/* transparent below 0.7, never beyond 1.0 */
SI float safety(float x) {
    float a = absf(x);
    if (a <= 0.7f) return x;
    a = 0.7f + 0.3f * sat((a - 0.7f) / 0.3f);
    return x < 0 ? -a : a;
}
/* ---------- per-instance state ----------
 * Everything mutable lives in one block. The pedal uses one static block (MU_SINGLE);
 * the plugin gives every copy its own and points mu_inst at it before each call. */
#define MU_SLOT 4096
enum { SL_COMMON, SL_ENGINE, SL_PLATE, SL_FDN, SL_SPRING, SL_WOW, SL_DRIVE, SL_DELAY, SL_MOD, SL_HALL, SL_NEBULA, SL_COUNT };
#define MU_STATE_BYTES (SL_COUNT * MU_SLOT + ARENA_FLOATS * 4)
#ifdef MU_SINGLE
extern char mu_inst[MU_STATE_BYTES];
#else
extern _Thread_local char *mu_inst;
#endif
#define STATE(type, slot) (*(struct type *)(void *)(mu_inst + (slot) * MU_SLOT))
#define FITS(type) _Static_assert(sizeof(struct type) <= MU_SLOT, "state too big")
struct Common { uint32_t seed; int zone, used, overflow, lat, on, hold;
#ifdef MU_ALL
    int set;
#endif
#if MU_SET || defined MU_ALL
    int lean;                       /* set when the chip is nearly full: the synthesizer lets its quietest note go */
#endif
    float hz, tap, beat; };
#define C_ (*(struct Common *)(void *)(mu_inst + SL_COMMON * MU_SLOT))
#define mu_seed C_.seed
#define mu_zone C_.zone
#define mu_overflow C_.overflow
#define mu_lat C_.lat               /* dry delay in samples, starts at the effect's latency */
#define mu_active C_.on             /* 0 while bypassed with tails ringing */
#define mu_held C_.hz               /* 0 .. 1, glides while the footswitch is held: reverbs freeze, modulation speeds up */
#define mu_tapped C_.tap            /* tapped delay time in samples, 0 = the TIME knob decides */
#define mu_beat C_.beat             /* delay time in samples, for the light; 0 on the other effects */
#define ARENA ((float *)(void *)(mu_inst + SL_COUNT * MU_SLOT))
SI float noise(void) { mu_seed = mu_seed * 1664525u + 1013904223u; return (float)(int32_t)mu_seed * 4.6566129e-10f; }

/* ---------- memory ---------- */
float *mu_alloc(int n);

/* ---------- delay line: read(d) gives the sample pushed d pushes ago ---------- */
typedef struct { float *b; int n, w; } Delay;
SI void dl_init(Delay *d, int n) { d->b = mu_alloc(n); d->n = n; d->w = 0; }
SI float dl_read(const Delay *d, int k) { int i = d->w - k; return d->b[i < 0 ? i + d->n : i]; }
SI void dl_push(Delay *d, float x) { d->b[d->w] = x; if (++d->w >= d->n) d->w = 0; }
SI float dl_lin(const Delay *d, float k) { int i = (int)k; float f = k - (float)i, a = dl_read(d, i); return a + f * (dl_read(d, i + 1) - a); }
SI float hermite(float ym, float y0, float y1, float y2, float f) {
    float c1 = 0.5f * (y1 - ym), c2 = ym - 2.5f * y0 + 2.0f * y1 - 0.5f * y2, c3 = 0.5f * (y2 - ym) + 1.5f * (y0 - y1);
    return ((c3 * f + c2) * f + c1) * f + y0;
}
SI float dl_cub(const Delay *d, float k) { /* k >= 2 */
    int i = (int)k;
    return hermite(dl_read(d, i - 1), dl_read(d, i), dl_read(d, i + 1), dl_read(d, i + 2), k - (float)i);
}
SI float ap_tick(Delay *d, float x, float g) { float z = dl_read(d, d->n), w = x - g * z; dl_push(d, w); return z + g * w; }
SI float ap_mod(Delay *d, float x, float g, float k) { float z = dl_lin(d, k), w = x - g * z; dl_push(d, w); return z + g * w; }

/* ---------- filters ---------- */
typedef struct { float b0, b1, b2, a1, a2, s1, s2; } Biquad;
SI float bq(Biquad *f, float x) { float y = f->b0 * x + f->s1; f->s1 = f->b1 * x - f->a1 * y + f->s2; f->s2 = f->b2 * x - f->a2 * y; return y; }
void bq_lp(Biquad *f, float hz, float q);
void bq_hp(Biquad *f, float hz, float q);
void bq_peak(Biquad *f, float hz, float q, float db);
SI float lp1(float *s, float x, float c) { return *s += c * (x - *s); }

/* ---------- smooth random / sine LFO, updated once per control tick ---------- */
typedef struct { float ph, a, b, v, dv; } Lfo;
SI void lfo_sine(Lfo *l, float hz, float offs) {
    l->ph += hz * CTL / FS; if (l->ph >= 1) l->ph -= 1;
    float t = sin1(l->ph + offs); l->dv = (t - l->v) / CTL;
}
/* raised-cosine glide between random targets, about hz targets a second */
SI void lfo_rand(Lfo *l, float hz) {
    l->ph += hz * CTL / FS;
    if (l->ph >= 1) { l->ph -= 1; l->a = l->b; l->b = noise(); }
    float s = l->ph * l->ph * (3.0f - 2.0f * l->ph), t = l->a + (l->b - l->a) * s;
    l->dv = (t - l->v) / CTL;
}
SI float lfo_tick(Lfo *l) { return l->v += l->dv; }

/* ---------- effects ---------- */
typedef struct {
    void (*init)(void);
    void (*ctl)(const float *k);          /* smoothed knobs, every CTL samples */
    float (*tick)(float x);               /* wet only */
    uint8_t law;                          /* 0 = wet over dry, 1 = straight crossfade, 2 = no mix knob, effect only, 3 = plain dry-to-wet over the whole knob */
    uint8_t zones;                        /* >0: PARAM 3 selects one of this many modes */
    uint8_t latency;                      /* dry delay needed to line up with the wet */
    uint16_t straight;                    /* modes (one bit each) that use the straight crossfade even when law is 0 */
} Effect;
extern const Effect mk_fx[9], ns_fx[9], fu_fx[9], te_fx[9], ma_fx[9]; /* Masquerade, Night Shift, Furnace, Terrarium, Matter */
extern const Effect fx_plate, fx_hall, fx_room, fx_spring, fx_nebula, fx_wow, fx_drive, fx_delay, fx_mod;
/* mu_zone = the mode PARAM 3 currently selects */
#endif
