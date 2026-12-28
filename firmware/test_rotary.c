/* Every selector reading seen on the real pedal must decode to its position. */
#include <stdio.h>
#include <stdint.h>
#include "board/mu_rotary_cal.h"
/* copied from board/mu_controls.h by hand: keep the same */
static const uint16_t MU_CENTRES[9] = MU_ROT_CENTRES;

/* nearest centre index for raw; distance written to *dist when given */
static uint8_t mu_rot_nearest(int32_t raw, int32_t *dist)
{
    uint8_t best = 0;
    int32_t bd = 0x7FFFFFFF;
    for (uint8_t i = 0; i < 9u; i++) {
        int32_t d = raw - (int32_t)MU_CENTRES[i];
        if (d < 0) d = -d;
        if (d < bd) { bd = d; best = i; }
    }
    if (dist) *dist = bd;
    return best;
}

/* acceptance window for position i: 42 % of the smaller neighbour gap */
static int32_t mu_rot_window(uint8_t i)
{
    int32_t gap = 1000;
    if (i) gap = (int32_t)MU_CENTRES[i] - (int32_t)MU_CENTRES[i - 1];
    if (i < 8u) {
        int32_t g = (int32_t)MU_CENTRES[i + 1] - (int32_t)MU_CENTRES[i];
        if (g < gap) gap = g;
    }
    int32_t w = gap * 21 / 50;   /* readings drift by 20-30 between visits; 5 steady samples still guard against passing contacts */
    if (w < 8) w = 8;
    return w;
}

int main(void) {
    static const int seen[][2] = {{8,1},{54,1},{37,1},{56,1},{150,2},{164,2},{172,2},{264,3},{270,3},{276,3},{384,4},{386,4},{396,4},{506,5},{515,5},{526,5},{640,6},{659,6},{760,7},{772,7},{880,8},{883,8},{994,9},{1007,9},{1022,9},{1023,9}};
    int bad = 0; for (unsigned i = 0; i < sizeof seen / sizeof seen[0]; i++) { int32_t d; int n = mu_rot_nearest(seen[i][0], &d); int ok = d <= mu_rot_window((uint8_t)n) && n + 1 == seen[i][1]; bad += !ok; if (!ok) printf("FAIL %d -> %d\n", seen[i][0], n + 1); }
    for (int i = 0; i < 9; i++) printf("%d: %d +- %d\n", i + 1, MU_CENTRES[i], (int)mu_rot_window((uint8_t)i));
    printf("%d failures\n", bad); return bad != 0; }
