/* What happens to one block of audio. No hardware access, so tests/test_block.c runs this same code on the PC. */
#ifndef MU_BLOCK_H
#define MU_BLOCK_H
#include <stdint.h>
#include "../dsp/mu_core.h"
#include "../dsp/mu_engine.h"
#define MB_FRAMES 32                 /* 0.73 ms */
#define MB_BUDGET ((uint32_t)(24000000.0f * MB_FRAMES / FS)) /* 24 MHz ticks until the next block */
enum { MB_THRU, MB_FX };
typedef struct {
    int32_t out[MB_FRAMES]; int queued; int32_t *slot;      /* newest finished block; the output slot still waiting for one */
    volatile int mode, reset; int hot;
    volatile uint32_t blocks, load, load_max, late, tripped, nans, in_peak, out_peak, play;
} MuBlock;
static MuBlock mb;

static inline void mb_copy(int32_t *d) { for (int i = 0; i < MB_FRAMES; i++) d[2 * i] = d[2 * i + 1] = mb.out[i]; }

static inline int32_t mb_s24(int32_t w) { return (int32_t)((uint32_t)w << 8) >> 8; }

/* input words: left, right, left, right; the guitar is on the left, the right slot only carries noise */
static void mb_input(const int32_t *in, int n, uint32_t (*clock)(void)) {
    uint32_t t0 = clock(); static float x[MB_FRAMES], y[MB_FRAMES]; int32_t *o = mb.out; uint32_t pi = 0, po = 0;
    if (n > MB_FRAMES) n = MB_FRAMES;
    for (int i = 0; i < n; i++) { int32_t s = mb_s24(in[2 * i]); uint32_t a = (uint32_t)(s < 0 ? -s : s); if (a > pi) pi = a; o[i] = s; x[i] = (float)s * 1.1920929e-7f; }
    if (mb.reset == 1) { mu_init(); mb.hot = 0; mb.reset = 2; }
    if (mb.mode == MB_FX) {
        int bad = 0;
        mu_process(x, y, n);
        for (int i = 0; i < n; i++) {
            float v = y[i];
            if (!(v > -4.0f && v < 4.0f)) { bad = 1; break; }
            int32_t s = (int32_t)(clampf(v, -0.9999f, 0.9999f) * 8388607.0f); uint32_t a = (uint32_t)(s < 0 ? -s : s); if (a > po) po = a; o[i] = s;
        }
        if (bad) { for (int i = 0; i < n; i++) o[i] = mb_s24(in[2 * i]); mb.nans++; mu_init(); mb.reset = 2; } /* 2 = main loop must send the knobs again */
    }
    /* The slot handed out at this same moment only starts playing one block from now: fill it straight away. */
    if (mb.slot) { mb_copy(mb.slot); mb.slot = 0; mb.queued = 0; } else mb.queued = 1;
    mb.blocks++; if (pi > mb.play) mb.play = pi; mb.in_peak = pi > mb.in_peak ? pi : mb.in_peak; mb.out_peak = po > mb.out_peak ? po : mb.out_peak;
    uint32_t t = clock() - t0; mb.load += (int32_t)(t - mb.load) / 8; if (t > mb.load_max) mb.load_max = t;
#if MU_SET
    if (t > MB_BUDGET - MB_BUDGET / 7) C_.lean = 1;
#endif
    if (t > MB_BUDGET) mb.late++;
    /* too slow for real time: give up the effect rather than starve the controls and the USB console */
    mb.hot = t > MB_BUDGET - MB_BUDGET / 16 ? mb.hot + 1 : mb.hot > 0 ? mb.hot - 1 : 0;
    if (mb.hot > 160 && mb.mode == MB_FX) { mb.mode = MB_THRU; mb.tripped++; mb.hot = 0; }
}
static void mb_output(int32_t *out, int n) {
    if (n == MB_FRAMES && mb.queued) { mb_copy(out); mb.queued = 0; mb.slot = 0; return; } /* input came first */
    for (int i = 0; i < 2 * n; i++) out[i] = 0;                /* silence, should the block never arrive */
    mb.slot = n == MB_FRAMES ? out : 0;
}
#endif
