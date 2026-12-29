/* SPDX-License-Identifier: MIT
 * A small, smooth room in 15 K numbers, for the firmwares that need their memory for something else. */
#ifndef MU_SPACE_H
#define MU_SPACE_H
#include "mu_core.h"
typedef struct { Delay l[8], ap[3]; float d[8], lo[8], g[8], c, norm; Lfo m[2]; } Space;
static const short sp_len[8] = { 1103, 1259, 1427, 1583, 1777, 1949, 2111, 2293 }, sp_ap[3] = { 241, 397, 613 };
static void sp_init(Space *s) { for (int i = 0; i < 8; i++) dl_init(&s->l[i], sp_len[i] + (i < 2 ? 24 : 0)); for (int i = 0; i < 3; i++) dl_init(&s->ap[i], sp_ap[i]); s->m[1].ph = 0.4f; }
static void sp_ctl(Space *s, float t60, float hz) {
    float q = 0; for (int i = 0; i < 8; i++) { float g = exp2_(-9.96578f * sp_len[i] / (FS * t60)); s->g[i] = g; q += 0.125f * g * g; }
    s->norm = 0.5f * sqrt_(1 - q); s->c = pole(hz); lfo_rand(&s->m[0], 0.7f); lfo_rand(&s->m[1], 0.9f);
}
SI float sp_tick(Space *s, float x) {
    float v[8], w = 0; for (int i = 0; i < 3; i++) x = ap_tick(&s->ap[i], x, 0.66f);
    for (int i = 0; i < 8; i++) { v[i] = i < 2 ? dl_lin(&s->l[i], (float)sp_len[i] + 11 * (1 + lfo_tick(&s->m[i]))) : dl_read(&s->l[i], sp_len[i]); v[i] = lp1(&s->d[i], v[i], s->c) * s->g[i]; v[i] -= 0.04f * lp1(&s->lo[i], v[i], 0.012f); w += i & 2 ? -v[i] : v[i]; }
    for (int k = 1; k < 8; k <<= 1) for (int i = 0; i < 8; i++) if (!(i & k)) { float p = v[i], b = v[i | k]; v[i] = p + b; v[i | k] = p - b; }
    for (int i = 0; i < 8; i++) dl_push(&s->l[i], 0.35355339f * v[i] + (i & 1 ? -x : x));
    return w * s->norm;
}
#endif
