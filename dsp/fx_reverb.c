/* Plate, Hall, Room, Spring.  k[0] DECAY  k[1] MIX  k[2..4] PARAM 1..3 */
#include "mu_core.h"

/* loop gain that reaches -60 dB after t60 seconds */
#define HALL_EASE 0.70f
#define HALL_LEVEL 0.40f
SI float rt_gain(float samples, float t60) { return exp2_(-9.96578f * samples / (FS * t60)); }

/* ================= Plate =================
 * A steel sheet, not a space: bending waves reach the pickup highs first, the echo density is high from
 * the first milliseconds, and the top end stays alive. So: a dispersive chain (delay falls with frequency),
 * then a tank tapped in many places for instant density. The lines are long and all of them drift a little,
 * because short or motionless ones ring at fixed pitches. */
#define PL_DISP 35
struct Plate {
    Delay pre, in[4], l[8], ap[8]; Lfo m[8]; Biquad pres;
    float dz[PL_DISP], da[PL_DISP], lz[8][2], lp[8], lo[8], g[8], ga[8], bw, hp, pd, pdt, cbw, cd, dep, da2, lc, norm;
};
FITS(Plate);
#define P STATE(Plate, SL_PLATE)
#define PL_A -0.60f
static const short pl_len[8] = { 1777, 2083, 2411, 2749, 3109, 3491, 3863, 4253 };
static const short pl_ap[8]  = { 601, 677, 757, 853, 947, 1051, 1163, 1277 };
SI float ap1(float *z, float a, float x) { float y = a * x + *z; *z = x - a * y; return y; }
static void plate_init(void) {
    static const short in[4] = { 149, 211, 317, 461 };
    static const signed char cnt[6] = { 2, 3, 4, 6, 8, 12 };
    dl_init(&P.pre, 6700);
    for (int i = 0; i < 4; i++) dl_init(&P.in[i], in[i]);
    for (int i = 0; i < 8; i++) { P.m[i].ph = 0.125f * (float)i; P.m[i].a = P.m[i].b = P.m[i].v = 0; dl_init(&P.l[i], pl_len[i] + 80); dl_init(&P.ap[i], pl_ap[i] + 32); P.lp[i] = P.lo[i] = P.lz[i][0] = P.lz[i][1] = 0; }
    int n = 0; float f = 110;
    for (int j = 0; j < 6; j++, f *= 2) for (int c = 0; c < cnt[j]; c++) {
        float w = sin1(f / (2 * FS)) / sin1(f / (2 * FS) + 0.25f); P.da[n] = (w - 1) / (w + 1); P.dz[n++] = 0;
    }
    P.bw = P.hp = 0; P.pd = 1; P.pres.s1 = P.pres.s2 = 0; bq_peak(&P.pres, 3400, 0.55f, 4.5f);
}
static void plate_ctl(const float *k) {
    float t60 = expmap(k[0], 0.5f, 3.8f), g2 = 0, disp = 2 * (1 - PL_A) / (1 + PL_A);
    for (int i = 0; i < 8; i++) { P.g[i] = rt_gain((float)pl_len[i] + disp, t60); P.ga[i] = rt_gain((float)pl_ap[i], t60); g2 += P.g[i] * P.g[i] * P.ga[i] * P.ga[i] * 0.125f; }
    P.norm = sqrt_(1.0f - g2);
    P.pdt = 1 + k[2] * k[2] * 6600; P.cbw = pole(expmap(k[3], 3500, 2.4f)); P.cd = pole(expmap(k[3], 4800, 2.1f));
    P.dep = (15 + 18 * k[4] * k[4]) * (1 - mu_held); P.da2 = 10.0f * (1 - mu_held); P.lc = 0.05f * (1 - mu_held); P.cd = lerp(P.cd, 1, mu_held);
    if (mu_held > 0) for (int i = 0; i < 8; i++) { P.g[i] = lerp(P.g[i], 1, mu_held); P.ga[i] = lerp(P.ga[i], 1, mu_held); }
    for (int i = 0; i < 8; i++) lfo_rand(&P.m[i], 1.0f + 0.5f * k[4] + 0.09f * (float)i);
}
static float plate_tick(float x) {
    static const short tap[8][3] = { { 397, 1093, 1621 }, { 151, 907, 1831 }, { 787, 1409, 2269 }, { 283, 1201, 2503 }, { 1033, 1733, 2857 }, { 593, 1327, 3067 }, { 71, 983, 2137 }, { 499, 1571, 3301 } };
    float v[8], y = 0, e;
    dl_push(&P.pre, x); P.pd += 0.0006f * (P.pdt - P.pd);
    x = lp1(&P.bw, dl_lin(&P.pre, P.pd), P.cbw); x -= lp1(&P.hp, x, 0.020f);
    for (int i = 0; i < PL_DISP; i++) x = ap1(&P.dz[i], P.da[i], x);
    for (int i = 0; i < 4; i++) x = ap_tick(&P.in[i], x, 0.62f);
    e = x; x *= 1 - mu_held;
    for (int i = 0; i < 8; i++) {
        float lf = lfo_tick(&P.m[i]);
        v[i] = dl_cub(&P.l[i], (float)pl_len[i] + 36 + P.dep * lf);
        float q = 0.75f * (dl_read(&P.l[i], tap[i][0]) - dl_read(&P.l[i], tap[i][1])) + 0.55f * dl_read(&P.l[i], tap[i][2]);
        y += (i & 2) ? -q : q;
        v[i] = ap1(&P.lz[i][0], PL_A, v[i]); v[i] = ap1(&P.lz[i][1], PL_A, v[i]);
        v[i] = lp1(&P.lp[i], v[i], P.cd); v[i] -= P.lc * lp1(&P.lo[i], v[i], 0.020f);
        /* the diffuser's own delay loses energy at the same rate as the lines, so no pitch outlives the others */
        float z = P.ga[i] * dl_lin(&P.ap[i], (float)pl_ap[i] + 15 - P.da2 * P.m[(i + 3) & 7].v), /* the diffusers drift too, against the lines: no pitch can settle */
              w = v[i] * P.g[i] - 0.5f * z; dl_push(&P.ap[i], w); v[i] = z + 0.5f * w;
        y += (i & 1) ? -v[i] : v[i];
    }
    for (int s = 1; s < 8; s <<= 1) for (int i = 0; i < 8; i++) if (!(i & s)) { float a = v[i], b = v[i | s]; v[i] = a + b; v[i | s] = a - b; }
    for (int i = 0; i < 8; i++) dl_push(&P.l[i], 0.35355339f * v[i] + ((i & 1) ? -x : x));
    return 0.32f * bq(&P.pres, y * P.norm + 0.35f * e);
}
const Effect fx_plate = { plate_init, plate_ctl, plate_tick, 0, 0, 0, 0 };

/* ================= 8-line feedback delay network (Room) ================= */
struct Fdn {
    Delay pre, in[4], l[8], ap[8]; Lfo m[4];
    float lp[8], lo[8], g[8], len[8], out[8], cd, bw, cbw, hp, dep, size, sizet, pd, pdt, norm, early, late, er;
    float lc;
};
FITS(Fdn);
#define F STATE(Fdn, SL_FDN)
static const short room_len[8] = { 601, 719, 829, 953, 1061, 1187, 1319, 1439 };
static const short room_ap[8]  = { 113, 131, 151, 173, 191, 211, 229, 251 };
static void fdn_init(const short *len, const short *ap, const short *in, int pre) {
    dl_init(&F.pre, pre);
    for (int i = 0; i < 4; i++) { dl_init(&F.in[i], in[i]); F.m[i].ph = 0.25f * (float)i; F.m[i].a = F.m[i].b = F.m[i].v = 0; }
    for (int i = 0; i < 8; i++) { dl_init(&F.l[i], len[i] + 48); dl_init(&F.ap[i], ap[i]); F.len[i] = len[i]; F.lp[i] = F.lo[i] = 0; }
    F.bw = F.hp = 0; F.lc = 0.12f; F.size = F.sizet = 1; F.pd = F.pdt = 1;
}
static void fdn_ctl(float t60, float tone, float dep, float modhz) {
    float g2 = 0;
    for (int i = 0; i < 8; i++) { F.g[i] = rt_gain(F.len[i] * F.sizet + (float)F.ap[i].n, t60); g2 += F.g[i] * F.g[i] * 0.125f; }
    F.norm = sqrt_(1.0f - g2); F.cd = pole(expmap(tone, 1300, 3.4f)); F.cbw = pole(expmap(tone, 2500, 2.8f)); F.dep = dep;
    if (mu_held > 0) { for (int i = 0; i < 8; i++) F.g[i] = lerp(F.g[i], 1, mu_held); F.cd = lerp(F.cd, 1, mu_held); F.lc *= 1 - mu_held; F.dep *= 1 - mu_held; F.sizet = F.size; }
    for (int i = 0; i < 4; i++) lfo_rand(&F.m[i], modhz * (1.0f + 0.17f * (float)i));
}
static float fdn_tick(float x) {
    float v[8], y = 0, in = x * (1 - mu_held);
    F.size += 0.0002f * (F.sizet - F.size);
    for (int i = 0; i < 8; i++) {
        float d = F.len[i] * F.size; if (mu_held > 0) d += mu_held * ((float)(int)(d + 0.5f) - d); /* whole samples: nothing is lost while frozen */
        if (i & 1) v[i] = F.size == 1.0f ? dl_read(&F.l[i], (int)d) : dl_lin(&F.l[i], d);
        else v[i] = dl_lin(&F.l[i], d + 20 + F.dep * lfo_tick(&F.m[i >> 1]));
        v[i] = lp1(&F.lp[i], v[i], F.cd); v[i] -= F.lc * lp1(&F.lo[i], v[i], 0.013f);
        v[i] = ap_tick(&F.ap[i], v[i] * F.g[i], 0.5f);
        y += (i & 2) ? -v[i] : v[i];
    }
    for (int s = 1; s < 8; s <<= 1) for (int i = 0; i < 8; i++) if (!(i & s)) { float a = v[i], b = v[i | s]; v[i] = a + b; v[i | s] = a - b; }
    for (int i = 0; i < 8; i++) dl_push(&F.l[i], 0.35355339f * v[i] + ((i & 1) ? -in : in));
    return y * F.norm;
}
static float diffuse(float x, float g) { for (int i = 0; i < 4; i++) x = ap_tick(&F.in[i], x, g); return x; }

/* ================= Hall =================
 * Sixteen lines instead of eight: the echoes multiply twice as fast, so the tail is smooth almost at once.
 * Each second line drifts slowly. */
#define HN 16
struct Hall { Delay pre, in[4], l[HN], ap[HN]; Lfo m[HN / 2]; float lp[HN], lo[HN], g[HN], ge[HN], bw, hp, cd, cbw, dep, norm, pd, pdt, cde, lce; };
FITS(Hall);
#define H STATE(Hall, SL_HALL)
static const short hl_len[HN] = { 1709, 3863, 2137, 3389, 1877, 3673, 2297, 3221, 1789, 3767, 2029, 3511, 1951, 3581, 2221, 3301 };
static const short hl_ap[HN]  = { 223, 487, 281, 431, 251, 463, 307, 409, 233, 479, 271, 443, 263, 457, 293, 421 };
static void hall_init(void) {
    static const short in[4] = { 241, 397, 613, 887 };
    dl_init(&H.pre, 9000); H.bw = H.hp = 0; H.pd = H.pdt = 1;
    for (int i = 0; i < 4; i++) dl_init(&H.in[i], in[i]);
    for (int i = 0; i < HN; i++) { dl_init(&H.l[i], hl_len[i] + (i & 1 ? 2 : 42)); dl_init(&H.ap[i], hl_ap[i]); H.lp[i] = H.lo[i] = 0; }
    for (int i = 0; i < HN / 2; i++) { H.m[i].ph = 0.125f * (float)i; H.m[i].a = H.m[i].b = H.m[i].v = 0; }
}
static void hall_ctl(const float *k) {
    float t60 = expmap(k[0], 0.8f, 4.7f), g2 = 0, z = mu_held;
    for (int i = 0; i < HN; i++) { H.g[i] = rt_gain((float)(hl_len[i] + hl_ap[i]), t60); g2 += H.g[i] * H.g[i] * (1.0f / HN); H.ge[i] = lerp(H.g[i], 1, z); }
    H.norm = sqrt_(1.0f - g2); H.cd = pole(expmap(k[3], 1300, 3.4f)); H.cbw = pole(expmap(k[3], 2500, 2.8f));
    /* the lines are shorter than before, so sound meets the damping more often: ease it by the same amount */
    float q = HALL_EASE * (1 - H.cd) / (H.cd * H.cd) + 1e-4f;
    H.cde = lerp((sqrt_(1 + 4 * q) - 1) / (2 * q), 1, z); H.lce = 0.12f * HALL_EASE * (1 - z);
    H.dep = (1 + 17 * k[4]) * (1 - z); H.pdt = 1 + k[2] * k[2] * 8900;
    for (int i = 0; i < HN / 2; i++) lfo_rand(&H.m[i], (0.5f + 0.9f * k[4]) * (1.0f + 0.09f * (float)i));
}
static float hall_tick(float x) {
    float v[HN], y = 0;
    dl_push(&H.pre, x); H.pd += 0.0006f * (H.pdt - H.pd);
    x = lp1(&H.bw, dl_lin(&H.pre, H.pd), H.cbw); x -= lp1(&H.hp, x, 0.010f);
    for (int i = 0; i < 4; i++) x = ap_tick(&H.in[i], x, 0.65f);
    for (int i = 0; i < HN; i++) {
        v[i] = i & 1 ? dl_read(&H.l[i], hl_len[i]) : dl_lin(&H.l[i], (float)(hl_len[i] + 20) + H.dep * lfo_tick(&H.m[i >> 1]));
        v[i] = lp1(&H.lp[i], v[i], H.cde); v[i] -= H.lce * lp1(&H.lo[i], v[i], 0.013f);
        v[i] = ap_tick(&H.ap[i], v[i] * H.ge[i], 0.5f);
        y += (0x5A3Cu >> i & 1) ? -v[i] : v[i];
    }
    for (int s = 1; s < HN; s <<= 1) for (int i = 0; i < HN; i += 2 * s) for (int j = i; j < i + s; j++) { float a = v[j], b = v[j + s]; v[j] = a + b; v[j + s] = a - b; }
    float in = x * (1 - mu_held);
    for (int i = 0; i < HN; i++) dl_push(&H.l[i], 0.25f * v[i] + ((0x6996u >> i & 1) ? -in : in));
    return HALL_LEVEL * y * H.norm + 0.08f * x;
}
const Effect fx_hall = { hall_init, hall_ctl, hall_tick, 0, 0, 0, 0 };

/* Room: real early reflections, then a short dense tail. PARAM 1 = distance, PARAM 3 = size */
static void room_init(void) { static const short in[4] = { 89, 149, 223, 331 }; fdn_init(room_len, room_ap, in, 3000); F.er = 0; }
static void room_ctl(const float *k) {
    F.lc = 0.12f; F.sizet = 0.45f + 0.55f * k[4]; F.early = 0.62f * (1 - 0.8f * k[2]); F.late = 0.25f + 0.75f * k[2];
    fdn_ctl(expmap(k[0], 0.15f, 4.2f), k[3], 5, 0.8f);
}
static float room_tick(float x) {
    static const short t[10] = { 211, 389, 541, 797, 1031, 1277, 1511, 1823, 2207, 2677 };
    static const float g[10] = { 0.80f, -0.68f, 0.62f, 0.55f, -0.48f, 0.42f, -0.36f, 0.31f, 0.26f, -0.21f };
    x = lp1(&F.bw, x, F.cbw); x -= lp1(&F.hp, x, 0.012f); dl_push(&F.pre, x);
    float e = 0;
    for (int i = 0; i < 10; i++) e += g[i] * dl_lin(&F.pre, (float)t[i] * F.size);
    float l = fdn_tick(diffuse(0.5f * x + 0.35f * e, 0.6f));
    return F.early * e + 0.85f * F.late * l;
}
const Effect fx_room = { room_init, room_ctl, room_tick, 0, 0, 0, 0 };

/* ================= Spring =================
 * Three springs. Each loop has a dispersive chain for the chirp and diffusers that blur the round trips.
 * PARAM 3 (drip): at 0 the springs exchange all their energy and blur into a wash; turned up, they come
 * apart, the blur goes and the chirp gets longer, until every note goes "boing". */
#define SPR_SEC 42
struct Spring {
    float *z[3]; int pos[3], k[3]; Delay d[3], ap[3][2], in[2]; Biquad lp[3][2], hp, res; Lfo m[3];
    float g[3], c[3], o[3], ea, la, a, gd, gi, len[3], lent[3], ctone, tone, drip, hf; Delay hd;
};
FITS(Spring);
#define S STATE(Spring, SL_SPRING)
static const short spr_len[3] = { 1013, 1289, 1597 };
static void spring_init(void) {
    static const short al[3][2] = { { 229, 461 }, { 283, 547 }, { 349, 617 } };
    for (int i = 0; i < 3; i++) {
        S.k[i] = 4 + i; S.z[i] = mu_alloc(SPR_SEC * S.k[i]); S.pos[i] = 0; dl_init(&S.d[i], 2400); S.len[i] = S.lent[i] = spr_len[i];
        for (int j = 0; j < 2; j++) dl_init(&S.ap[i][j], al[i][j]);
        S.m[i].ph = 0.3f * (float)i; S.m[i].a = S.m[i].b = S.m[i].v = 0;
        static const float q[2] = { 0.5412f, 1.3066f };
        for (int j = 0; j < 2; j++) { S.lp[i][j].s1 = S.lp[i][j].s2 = 0; bq_lp(&S.lp[i][j], 0.88f * FS / (2.0f * (float)S.k[i]), q[j]); }
    }
    dl_init(&S.in[0], 97); dl_init(&S.in[1], 173);
    dl_init(&S.hd, 200); S.tone = S.hf = 0; S.hp.s1 = S.hp.s2 = S.res.s1 = S.res.s2 = 0;
    bq_hp(&S.hp, 140, 0.707f); bq_peak(&S.res, 1700, 0.7f, 5);
}
static void spring_ctl(const float *k) {
    float t60 = expmap(k[0], 0.6f, 2.8f), ten = 1.35f - 0.7f * k[2], dr = k[4];
    S.a = 0.25f + 0.47f * dr; S.drip = dr * dr;
    bq_peak(&S.res, 1700 + 1300 * dr, 0.7f, 5 + 3 * dr);
    dr = 0.44f + dr * (0.32f + 0.12f * dr);                   /* the audible part of the blur range, spread over the whole knob */ S.o[0] = 1; S.o[1] = 1 - 0.35f * dr; S.o[2] = 1 - 0.7f * dr;
    float blur = (1 - dr) * (1 - dr) * sqrt_(1 - dr); S.gd = 0.62f * blur; S.gi = 0.65f * blur; S.ea = 0.6f + 0.75f * dr; S.la = 0.75f * (1 - dr);
    /* turn the three loops into each other by an angle: half a turn = full exchange, none = independent; always lossless */
    float th = 0.5f * blur, co = sin1(th + 0.25f), si = 0.57735027f * sin1(th);
    S.c[0] = (1 + 2 * co) * 0.3333333f; S.c[1] = (1 - co) * 0.3333333f + si; S.c[2] = (1 - co) * 0.3333333f - si;
    float disp = SPR_SEC * (1 - S.a) / (1 + S.a);
    for (int i = 0; i < 3; i++) {
        S.lent[i] = (float)spr_len[i] * ten;
        S.g[i] = rt_gain(S.lent[i] + disp * (float)S.k[i] + (float)(S.ap[i][0].n + S.ap[i][1].n), t60);
        lfo_rand(&S.m[i], 0.9f + 0.2f * (float)i);
    }
    for (int i = 0; i < 3; i++) { S.g[i] = lerp(S.g[i], 0.9999f, mu_held); if (mu_held > 0) S.lent[i] = S.len[i]; }
    S.ctone = pole(expmap(k[3], 1300, 3.0f));
}
static float spring_tick(float x) {
    float in = bq(&S.hp, x), out = 0, y[3];
    in = 0.9f * sat(1.2f * in); dl_push(&S.hd, in);
    in = ap_tick(&S.in[1], ap_tick(&S.in[0], in, S.gi), S.gi);
    for (int i = 0; i < 3; i++) {
        S.len[i] += 0.0004f * (S.lent[i] - S.len[i]);
        float d = S.len[i] + 5 + 1.5f * lfo_tick(&S.m[i]); if (mu_held > 0) d += mu_held * ((float)(int)(S.len[i] + 5.5f) - d);
        y[i] = S.g[i] * dl_lin(&S.d[i], d);
    }
    for (int i = 0; i < 3; i++) {
        float v = (i == 1 ? -in : in) * (1 - mu_held) + S.c[0] * y[i] + S.c[1] * y[(i + 1) % 3] + S.c[2] * y[(i + 2) % 3], a = S.a, *z = S.z[i] + S.pos[i] * SPR_SEC;
        for (int s = 0; s < SPR_SEC; s++) { float w = v - a * z[s]; v = z[s] + a * w; z[s] = w; }
        if (++S.pos[i] >= S.k[i]) S.pos[i] = 0;
        v = bq(&S.lp[i][1], bq(&S.lp[i][0], v));
        float early = S.ea * v;                              /* heard straight away, before the blur */
        v = ap_tick(&S.ap[i][1], ap_tick(&S.ap[i][0], v, S.gd), S.gd);
        dl_push(&S.d[i], v); early += S.la * v; out += (i == 1 ? -S.o[i] : S.o[i]) * early;
    }
    float h = dl_read(&S.hd, 131); h -= lp1(&S.hf, h, 0.35f);
    out = bq(&S.res, out) + 0.3f * S.drip * h;
    return 0.38f * lp1(&S.tone, out, S.ctone);
}
const Effect fx_spring = { spring_init, spring_ctl, spring_tick, 0, 0, 0, 0 };
