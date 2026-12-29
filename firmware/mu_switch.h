/* What the one footswitch means. No hardware access, so test_switch_fw.c runs this same code on the PC.
 *   tap                     effect on / off
 *   hold, reverbs           freeze while held;   hold, modulation: speed up while held
 *   hold 1 s, delay         tap-tempo mode: tap the beat, ends 2 s after the last tap
 *   held while plugging in  3 s, then let go: flash mode. A switch that is stuck down never lets go, so it is ignored. */
#ifndef MU_SWITCH_H
#define MU_SWITCH_H
#include <stdint.h>
#define SW_HOLD 350u
#define SW_TAPMODE 1000u
#define SW_TAPEND 2000u
#define SW_BOOT 3000u
#define SW_BOOT_MAX 20000u
enum { SW_PLAIN, SW_MOMENT, SW_DELAY };                       /* what holding does on the current effect */
typedef struct {
    uint8_t on, down, spent, hold, tapping, boot, ready, uboot, ntap, kind; int fx;
    uint32_t t_down, t_last, t_enter, iv[3]; uint32_t tempo;  /* ms; the main loop sends a new one on and clears it */
    uint32_t beat, t_beat;                                    /* for the LED */
} MuSwitch;
static inline void sw_init(MuSwitch *s, int pressed, uint32_t now) { *s = (MuSwitch){ .on = 1, .fx = -1 }; if (pressed) { s->boot = 1; s->t_down = now; } }
#if defined MU_SET && MU_SET > 0
static inline int sw_kind(int effect) { (void)effect; return MU_SET == 3 ? SW_PLAIN : SW_MOMENT; } /* hold: freeze, where there is something to freeze */
#else
static inline int sw_kind(int effect) { return effect <= 4 || effect == 8 ? SW_MOMENT : effect == 7 ? SW_DELAY : SW_PLAIN; }
#endif

static inline void sw_beat(MuSwitch *s, uint32_t t) {
    uint32_t d = t - s->t_last;
    if (s->ntap && d >= 120u && d < SW_TAPEND) {
        /* a clearly different gap starts a new tempo; similar ones are averaged */
        uint32_t a = s->ntap > 1 ? s->iv[0] : d; if (d * 4u > a * 5u || d * 5u < a * 4u) s->ntap = 1;
        s->iv[2] = s->iv[1]; s->iv[1] = s->iv[0]; s->iv[0] = d;
        if (s->ntap < 4) s->ntap++;
        uint32_t sum = 0, n = s->ntap - 1u; for (uint32_t i = 0; i < n; i++) sum += s->iv[i];
        s->tempo = s->beat = sum / n;
    } else if (s->ntap && d < 120u) return;                   /* a bounce, not a beat */
    else s->ntap = 1;
    s->t_last = s->t_beat = t;
}
/* t = when the contact really moved, which is a little before the debounced event */
static inline void sw_press(MuSwitch *s, uint32_t t) {
    if (s->boot) return;
    s->down = 1; s->t_down = t; s->spent = 0;
    if (s->tapping) { sw_beat(s, t); s->spent = 1; }
    else if (!s->on || s->kind == SW_PLAIN) { s->on = !s->on; s->spent = 1; } /* nothing to wait for: act at once */
}
static inline void sw_release(MuSwitch *s, uint32_t t) {
    if (s->boot) { if (s->ready) s->uboot = 1; s->boot = 0; s->ready = 0; return; }
    if (!s->down) return;
    s->down = 0; s->hold = 0;
    if (!s->spent && t - s->t_down < (s->kind == SW_DELAY ? SW_TAPMODE : SW_HOLD)) s->on = !s->on;
}
static inline void sw_poll(MuSwitch *s, uint32_t now, int effect) {
    int k = sw_kind(effect);
    if (effect != s->fx) { s->fx = effect; s->kind = (uint8_t)k; s->hold = 0; s->tapping = 0; if (s->down) s->spent = 1; }
    if (s->boot) { uint32_t d = now - s->t_down; s->ready = d >= SW_BOOT && d < SW_BOOT_MAX; return; }
    if (s->down && !s->spent && !s->tapping) {
        if (k == SW_MOMENT && now - s->t_down >= SW_HOLD) { s->hold = 1; s->spent = 1; }
        if (k == SW_DELAY && now - s->t_down >= SW_TAPMODE) { s->tapping = 1; s->ntap = 0; s->beat = 0; s->t_enter = now; s->spent = 1; }
    }
    if (s->tapping) {
        if (s->down) s->t_enter = now;                        /* the clock only runs while the foot is up */
        uint32_t since = s->ntap && now - s->t_last < now - s->t_enter ? now - s->t_last : now - s->t_enter;
        if (!s->down && since >= SW_TAPEND) { s->tapping = 0; s->ntap = 0; }
    }
}
/* Is the pedal on or in true bypass? The switch never reaches the chip, and by hum alone the two are too close. But bypassed, the
 * input is left open and picks up fast switching of the light (peaks near 8000); with a guitar connected it hardly does (2000).
 * So: a level that is very low or loud means on. In between, while lit, flicker the light for 60 ms and compare with the 60 ms
 * before. A ringing note is as loud in both, so it does not count. While dark nothing flickers: only a level can light it again. */
#define SENSE_N 10u
#define PAIRS 5u
enum { SN_LISTEN, SN_BEFORE, SN_SETTLE, SN_FLICKER, SN_AFTER };
typedef struct { uint32_t r[SENSE_N], a[PAIRS], b[PAIRS], t; uint8_t at, full, off, phase, n, rest; } Sense;   /* off = bypassed */
static inline uint32_t sw_mid(const uint32_t *v, uint32_t n) {
    uint32_t o[SENSE_N];
    for (uint32_t i = 0; i < n; i++) { uint32_t x = v[i], j = i; while (j && o[j - 1u] > x) { o[j] = o[j - 1u]; j--; } o[j] = x; }
    return o[n / 2u];
}
static inline void sw_sense(Sense *s, uint32_t now, volatile uint32_t *peak) {   /* peak = input peak since it was last cleared */
    static const uint8_t LEN[5] = { 250, 60, 6, 60, 6 };
    if (now - s->t < LEN[s->phase]) return;
    uint32_t v = *peak; *peak = 0; s->t = now;
    switch (s->phase) {
    case SN_BEFORE: s->a[s->n % PAIRS] = v; s->phase = SN_SETTLE; return;
    case SN_SETTLE: s->phase = SN_FLICKER; return;
    case SN_FLICKER:
        s->b[s->n % PAIRS] = v; s->n = (uint8_t)(s->n + 1u < 2u * PAIRS ? s->n + 1u : PAIRS); s->phase = SN_AFTER;
        if (s->n >= PAIRS) {
            uint32_t high = 0, b = sw_mid(s->b, PAIRS); for (uint32_t i = 0; i < PAIRS; i++) high += s->b[i] >= 5000u;
            if (high >= 4u && b * 5u >= sw_mid(s->a, PAIRS) * 7u) { s->off = 1; s->n = 0; }
            else if (high <= 1u) { s->rest = 12; s->n = 0; }        /* clearly on: no more flickers for 3 s, each may tick faintly */
        }
        return;
    case SN_AFTER: s->phase = SN_LISTEN; return;
    default: break;
    }
    s->r[s->at] = v; if (++s->at == SENSE_N) { s->at = 0; s->full = 1; }
    if (!s->full) return;
    uint32_t mid = sw_mid(s->r, SENSE_N), lo = v, k = s->at;
    for (int i = 0; i < 4; i++) { k = k ? k - 1u : SENSE_N - 1u; if (s->r[k] < lo) lo = s->r[k]; }        /* lowest of the last second */
    if (s->rest) s->rest--;
    if (mid < 2300u || mid > 25000u || lo > 25000u) { s->off = 0; s->n = 0; }
    else if (!s->off && !s->rest) s->phase = SN_BEFORE;
}
/* The light in time with the echoes. Short times are doubled until the eye can follow, which stays on the beat.
 * The doubling only changes well past its limits, or a knob resting on one would make the light stumble. */
static inline uint8_t sw_blink(uint32_t *start, uint32_t now, uint32_t ms) {
    static uint32_t mul = 1;
    if (!ms) { *start = now; return 20u; }
    while (ms * mul < 400u) mul *= 2u;
    while (mul > 1u && ms * mul > 900u) mul /= 2u;
    ms *= mul;
    if (now - *start >= ms) *start = now - *start < 2u * ms ? *start + ms : now;
    uint32_t lit = ms / 3u; if (lit > 120u) lit = 120u;
    return now - *start < lit ? 20u : 0;
}
/* The light, 0 or 20 and nothing between: dimming switches it 500 times a second, and that was audible and got into the input. */
static inline uint8_t sw_led(const MuSwitch *s, uint32_t now) {
    if (s->ready) return now / 60u & 1u ? 20u : 0;
    if (s->tapping) { if (s->beat) return (now - s->t_beat) % s->beat < 60u ? 20u : 0; return now / 40u & 1u ? 20u : 0; }
    return s->hold || s->on ? 20u : 0;
}
#endif
