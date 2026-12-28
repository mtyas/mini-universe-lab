/* The footswitch logic on the PC, with a millisecond clock and a debounce like the pedal's. */
#include <stdio.h>
#include <stdlib.h>
#include "mu_switch.h"
static MuSwitch s; static uint32_t now; static int fx, fails; static uint32_t tempo;
#define CHECK(c, m) do { int k = (c) != 0; printf("%s %s\n", k ? "ok  " : "FAIL", m); fails += !k; } while (0)
static int seen_hold, seen_tap, seen_led;
static void run(uint32_t ms) { for (uint32_t i = 0; i < ms; i++) { now++; if (now % 10 == 0) sw_poll(&s, now, fx); seen_hold |= s.hold; seen_tap |= s.tapping; seen_led |= sw_led(&s, now); if (s.tempo) { tempo = s.tempo; s.tempo = 0; } } }
static void down(void) { uint32_t t = now; run(35); sw_press(&s, t); }
static void up(void) { uint32_t t = now; run(35); sw_release(&s, t); }
static void tap(uint32_t ms) { down(); run(ms); up(); }
static void start(int e, uint32_t t0) { now = t0; fx = e; sw_init(&s, 0, now); run(200); seen_hold = seen_tap = 0; tempo = 0; }
int main(void) {
    static const uint32_t T0[2] = { 0, 0xFFFFF000u };         /* the second run crosses the clock's wrap-around */
    for (int w = 0; w < 2; w++) {
        for (int e = 0; e < 9; e++) {
            char t[80]; start(e, T0[w]); tap(100); int a = s.on; run(300); tap(100); int b = s.on; snprintf(t, 80, "effect %d: tap off, tap on", e); CHECK(!a && b && !seen_hold && !seen_tap, t);
            start(e, T0[w]); down(); run(3000); int h = s.hold; up(); run(50); snprintf(t, 80, "effect %d: long hold", e);
            if (e <= 4 || e == 8) CHECK(h && !s.hold && s.on, t); else if (e == 7) CHECK(!seen_hold && s.on && s.tapping, t); else CHECK(!seen_hold && !seen_tap && !s.on, t);
            start(e, T0[w]); tap(80); run(200); down(); run(600); h = s.hold; up(); run(20); snprintf(t, 80, "effect %d: from bypass, on at once, no accidental extras", e); CHECK(s.on && !h && !seen_tap, t);
        }
        start(7, T0[w]); down(); run(1200); CHECK(s.tapping, "delay: tap mode after a second"); up(); run(600);
        for (int i = 0; i < 4; i++) { tap(90); run(500 - 90 - 70); } CHECK(abs((int)tempo - 500) <= 1 && s.on, "taps every 500 ms give 500 ms, effect stays on");
        for (int i = 0; i < 4; i++) { tap(90); run(300 - 90 - 70); } CHECK(abs((int)tempo - 300) <= 1, "a new tempo takes over");
        CHECK(s.tapping, "still in tap mode"); run(2100); CHECK(!s.tapping, "ends after two quiet seconds"); tap(100); CHECK(!s.on, "then a tap is on/off again");
        start(7, T0[w]); down(); run(1200); up(); run(400); tap(90); run(2500); CHECK(!tempo && !s.tapping && s.on, "a single tap changes nothing");
        start(7, T0[w]); down(); run(1200); up(); run(2500); CHECK(!s.tapping && !tempo && s.on, "tap mode without taps just ends");
        start(7, T0[w]); down(); run(1200); up(); run(1990 - 35); tap(90); run(1800 - 160); tap(90); CHECK(abs((int)tempo - 1800) <= 1, "slow taps, 1800 ms");
        start(7, T0[w]); down(); run(700); up(); CHECK(!s.on && !s.tapping, "a lazy press on the delay is still on/off");
        start(7, T0[w]); down(); run(1200); up(); run(300); tap(90); fx = 1; run(50); CHECK(!s.tapping, "turning the selector ends tap mode"); run(300); tap(90); CHECK(!s.on, "and the switch works normally");
        start(1, T0[w]); down(); run(800); CHECK(s.hold, "frozen"); fx = 0; run(50); CHECK(!s.hold, "turning the selector ends the freeze"); up(); CHECK(s.on, "letting go afterwards does nothing");
        now = T0[w]; fx = 1; sw_init(&s, 1, now); seen_hold = 0; run(30); sw_press(&s, now); run(1500); sw_release(&s, now); CHECK(!s.uboot && s.on && !seen_hold, "held briefly at power-up: normal start"); run(200); tap(90); CHECK(!s.on, "and the switch works");
        now = T0[w]; sw_init(&s, 1, now); run(30); sw_press(&s, now); run(3500); CHECK(!s.uboot && s.ready, "held 3 s at power-up: ready, waiting for release"); sw_release(&s, now); CHECK(s.uboot, "let go: flash mode");
        now = T0[w]; sw_init(&s, 1, now); run(30); sw_press(&s, now); run(60000); CHECK(!s.uboot && !s.ready && s.on, "stuck switch: never flash mode"); sw_release(&s, now); CHECK(!s.uboot, "even if it comes loose later");
        start(1, T0[w]); down(); run(30000); up(); CHECK(!s.uboot, "a long freeze never enters flash mode");
    }
    srand(1); start(0, 0); int bad = 0; for (int i = 0; i < 200000; i++) { if (rand() % 3 == 0) fx = rand() % 9; if (rand() & 1) tap((uint32_t)(rand() % 1500)); else run((uint32_t)(rand() % 900)); bad |= s.uboot || s.hold || (tempo && (tempo < 120 || tempo >= 2000)); if (i > 20000) break; }
    CHECK(!bad, "random stamping: never flash mode, never stuck in freeze, tempo in range");
    static const uint32_t MS[6] = { 40, 130, 200, 500, 1000, 2700 }, WANT[6] = { 640, 520, 800, 500, 1000, 2700 };
    for (int i = 0; i < 6; i++) { /* across the clock's wrap-around */
        uint32_t st = 0xFFFFE000u, first = 0, last = 0, on = 0; int n = 0; uint8_t was = 1;
        for (uint32_t j = 0; j < 30000; j++) { uint32_t t = 0xFFFFE000u + j; uint8_t l = sw_blink(&st, t, MS[i]) != 0; on += l; if (l && !was) { if (!n) first = t; last = t; n++; } was = l; }
        char t[80]; uint32_t p = (last - first) / (uint32_t)(n - 1); snprintf(t, 80, "light: %u ms delay blinks every %u ms", MS[i], p); CHECK(p == WANT[i] && on > 500 && on < 15000, t);
    }
    { uint32_t st = 0, last = 0, lo = 9999, hi = 0; uint8_t was = 1; sw_blink(&st, 0, 1000);
      for (uint32_t t = 0; t < 60000; t++) { uint8_t l = sw_blink(&st, t, 198 + (t * 7u / 50u) % 5u) != 0; if (l && !was) { if (last) { uint32_t d = t - last; if (d < lo) lo = d; if (d > hi) hi = d; } last = t; } was = l; }
      printf("     jittery knob at 200 ms: blinks %u to %u ms apart\n", lo, hi); CHECK(hi - lo < 30, "a jittery knob does not make the light stumble"); }
    { uint32_t st = 5; CHECK(sw_blink(&st, 900, 0) == 20 && sw_blink(&st, 90000, 500) == 20, "steady on other effects, restarts cleanly"); }
    printf("%d failures\n", fails); return fails != 0;
}
