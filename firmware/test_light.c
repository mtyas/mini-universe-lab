/* stdin: "quiet flicker" input peaks, one line per 50 ms. Prints per line 1 = lit, 0 = dark, and at the end the flickers given. */
#include <stdio.h>
#include <stdint.h>
#include "mu_switch.h"
int main(void) {
    Sense s = {0}; volatile uint32_t peak = 0; uint32_t now = 0, flick = 0; unsigned a, b; uint8_t was = 0;
    while (scanf("%u %u", &a, &b) == 2) {
        for (int i = 0; i < 50; i++) { now++; uint32_t v = s.phase == SN_FLICKER || s.phase == SN_SETTLE ? b : a; if (v > peak) peak = v; sw_sense(&s, now, &peak); flick += s.phase == SN_FLICKER && was != SN_FLICKER; was = s.phase; }
        puts(s.off ? "0" : "1");
    }
    printf("%u\n", flick); return 0;
}
