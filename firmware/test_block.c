/* The pedal's audio block code, on the PC: levels, order, overload and bad-number handling. */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "mu_block.h"
static uint32_t now_, step_; static uint32_t clk(void) { return now_ += step_; }
static int fails;
#define CHECK(c, m) do { int k = (c); printf("%s %s\n", k ? "ok  " : "FAIL", m); fails += !k; } while (0)
static int32_t in[2*MB_FRAMES], out[2*MB_FRAMES];
static long pos; static void sine(double a) { for (int i = 0; i < MB_FRAMES; i++, pos++) { in[2*i] = (int32_t)(a * 8388607 * sin(pos * 0.0626)) & 0xFFFFFF; in[2*i+1] = 0x7FFFFF; } } /* top byte left clear, as the DMA stores it */
int main(void) {
    /* The DMA ring has two slots. At each interrupt the output hands over the slot that plays one block later, the
     * input hands over the block just recorded. Whichever comes first, the block must end up in that slot. */
    static int32_t ring[2][2 * MB_FRAMES]; mu_init(); mb.mode = MB_THRU; step_ = 100;
    for (int order = 0; order < 2; order++) {
        int same = 1, lr = 1; memset(ring, 0x55, sizeof ring); mb.queued = 0; mb.slot = 0;
        for (int b = 0; b < 50; b++) {
            int32_t *d = ring[b & 1]; sine(0.5);
            if (order) { mb_input(in, MB_FRAMES, clk); mb_output(d, MB_FRAMES); } else { mb_output(d, MB_FRAMES); mb_input(in, MB_FRAMES, clk); }
            for (int i = 0; i < MB_FRAMES; i++) { same &= d[2*i] == mb_s24(in[2*i]); lr &= d[2*i] == d[2*i+1]; }
        }
        CHECK(same, order ? "input first: bit exact, in the very next slot" : "output first: bit exact, in the very next slot"); CHECK(lr, "both output slots carry the guitar, right input ignored");
    }
    { int quiet = 1; mb_output(ring[0], MB_FRAMES); mb_output(ring[1], MB_FRAMES); for (int i = 0; i < 2 * MB_FRAMES; i++) quiet &= !ring[0][i] && !ring[1][i];
      sine(0.5); mb_input(in, MB_FRAMES, clk); quiet &= !ring[0][2] && ring[1][2] == mb_s24(in[2]); CHECK(quiet, "a missing block is silence, and the next one lands in the newest slot"); }
    { int32_t big[4 * MB_FRAMES + 1]; memset(big, 1, sizeof big); mb_output(big, 2 * MB_FRAMES); sine(0.5); mb_input(in, MB_FRAMES, clk); CHECK(!big[0] && !big[4*MB_FRAMES-1] && big[4*MB_FRAMES] == 0x01010101, "an odd-sized slot gets silence and nothing past its end"); mb.queued = 0; }
    mb.mode = MB_FX; mb.reset = 1; mb.out_peak = 0; mu_knob(1, 0); mu_on(0);
    for (int m = 0; m < 9; m++) { mu_mode(m); for (int i = 0; i < 5; i++) mu_knob(i, .7f); mu_on(1); double e = 0; int ok = 1; for (int b = 0; b < 2800; b++) { sine(0.3); mb_input(in, MB_FRAMES, clk); mb_output(out, MB_FRAMES); for (int i = 0; i < MB_FRAMES; i++) { double v = out[2*i] / 8388608.0; ok &= fabs(v) <= 1; e += v * v; } if (mb.reset == 2) mb.reset = 0; }
        char t[64]; snprintf(t, 64, "effect %d: rms %.3f, in range", m, sqrt(e / 2800 / MB_FRAMES)); CHECK(ok && e > 10, t); }
    CHECK(!mb.nans && !mb.tripped && !mu_overflow, "no bad numbers, no overload, memory fits");
    step_ = MB_BUDGET * 2; for (int b = 0; b < 240; b++) { sine(0.1); mb_input(in, MB_FRAMES, clk); mb_output(out, MB_FRAMES); }
    CHECK(mb.mode == MB_THRU && mb.tripped == 1, "too slow: falls back to pass-through by itself");
    step_ = 100; mb.mode = MB_FX; for (int b = 0; b < 400; b++) { sine(0.1); mb_input(in, MB_FRAMES, clk); mb_output(out, MB_FRAMES); }
    CHECK(mb.mode == MB_FX && mb.tripped == 1, "can be switched back on");
    for (int m = 0; m < 9; m++) { /* spoil the memory of a running effect */
        if (m == 5 || m == 6) continue; /* these two keep little or nothing in the arena */
        mu_mode(m); for (int b = 0; b < 400; b++) { sine(0.1); mb_input(in, MB_FRAMES, clk); mb_output(out, MB_FRAMES); }
        uint32_t n0 = mb.nans; for (int i = 0; i < ARENA_FLOATS; i++) ARENA[i] = NAN;
        int fin = 1, dry = 0; for (int b = 0; b < 1600 && mb.nans == n0; b++) { sine(0.1); mb_input(in, MB_FRAMES, clk); mb_output(out, MB_FRAMES); dry = 1; for (int i = 0; i < MB_FRAMES; i++) { fin &= abs(out[2*i]) <= 8388607; dry &= mb.out[i] == mb_s24(in[2*i]); } }
        char t[80]; snprintf(t, 80, "effect %d spoilt: restarted %d, dry block sent %d", m, (int)(mb.nans - n0), dry);
        CHECK(fin && (m == 7 ? 1 : mb.nans == n0 + 1 && dry && mb.reset == 2), t); mb.reset = 0;
    }
    uint32_t n1 = mb.nans;
    for (int b = 0; b < 800; b++) { if (mb.reset == 2) mb.reset = 0; sine(0.1); mb_input(in, MB_FRAMES, clk); } CHECK(mb.nans == n1, "and it stays healthy afterwards");
    printf("%d failures\n", fails); return fails != 0;
}
