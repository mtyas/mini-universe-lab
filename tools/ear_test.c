/* SPDX-License-Identifier: MIT  The ear on its own, for tools/test_ear.py: samples in, notes out. */
#include "../dsp/ear.h"
static char mem[MU_STATE_BYTES]; static Ear *e;
_Thread_local char *mu_inst;
float *mu_alloc(int n) { float *p = ARENA + C_.used; C_.used += n; return p; }
#ifdef _WIN32
#define API __declspec(dllexport)
#else
#define API
#endif
API void start(void) { mu_inst = mem; for (unsigned i = 0; i < sizeof mem; i++) mem[i] = 0; e = ear_new(); }
API int run(const float *x, int n, float *out) { /* per decision: strike, then f, amp, on, fresh for each note */
    int m = 0; mu_inst = mem;
    for (int i = 0; i < n; i++) if (ear_tick(e, x[i])) { float *o = out + m++ * (1 + 4 * EAR_V); *o++ = (float)e->strike; for (int v = 0; v < EAR_V; v++) { *o++ = e->n[v].f; *o++ = e->n[v].amp; *o++ = (float)e->n[v].on; *o++ = (float)e->n[v].fresh; } }
    return m;
}
