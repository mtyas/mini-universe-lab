#include "mu_core.h"
#ifdef MU_SINGLE
#ifdef MU_PEDAL
__attribute__((section(".pool")))
#endif
_Alignas(16) char mu_inst[MU_STATE_BYTES];
#else
_Thread_local char *mu_inst;
#endif

static void bq_set(Biquad *f, float b0, float b1, float b2, float a0, float a1, float a2) {
    float i = 1.0f / a0; f->b0 = b0 * i; f->b1 = b1 * i; f->b2 = b2 * i; f->a1 = a1 * i; f->a2 = a2 * i;
}
void bq_lp(Biquad *f, float hz, float q) {
    float w = hz / FS, c = sin1(w + 0.25f), al = sin1(w) / (2 * q);
    bq_set(f, (1 - c) / 2, 1 - c, (1 - c) / 2, 1 + al, -2 * c, 1 - al);
}
void bq_hp(Biquad *f, float hz, float q) {
    float w = hz / FS, c = sin1(w + 0.25f), al = sin1(w) / (2 * q);
    bq_set(f, (1 + c) / 2, -(1 + c), (1 + c) / 2, 1 + al, -2 * c, 1 - al);
}
void bq_peak(Biquad *f, float hz, float q, float db) {
    float A = exp2_(db / 12.0412f), w = hz / FS, c = sin1(w + 0.25f), al = sin1(w) / (2 * q);
    bq_set(f, 1 + al * A, -2 * c, 1 - al * A, 1 + al / A, -2 * c, 1 - al / A);
}
