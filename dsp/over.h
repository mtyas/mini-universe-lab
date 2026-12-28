/* SPDX-License-Identifier: MIT */
#ifndef MU_OVER_H
#define MU_OVER_H
#include "mu_core.h"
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
#endif
