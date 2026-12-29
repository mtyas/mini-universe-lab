/* Hosts the nine effects: knob smoothing, click-free switching, bypass with tails, output safety. */
#include "mu_core.h"
#include "mu_engine.h"

float *mu_alloc(int n) {
    if (C_.used + n > ARENA_FLOATS) { mu_overflow = 1; return ARENA; }
    float *p = ARENA + C_.used; C_.used += n;
    return p;
}
#if MU_SET == 0 || defined MU_ALL
static const Effect *const table[MU_EFFECTS] = { &fx_plate, &fx_hall, &fx_room, &fx_spring, &fx_nebula, &fx_wow, &fx_drive, &fx_delay, &fx_mod };
#endif
#ifdef MU_ALL                       /* the plugin holds every firmware and can change between them */
#define SET C_.set
SI const Effect *effect(int m) { return SET == 1 ? &mk_fx[m] : SET == 2 ? &ns_fx[m] : SET == 3 ? &fu_fx[m] : SET == 4 ? &te_fx[m] : SET == 5 ? &ma_fx[m] : table[m]; }
void mu_set(int s) { C_.set = s; }
#else
#define SET MU_SET
#if MU_SET == 0
#define effect(m) table[m]
#elif MU_SET == 1
#define effect(m) (&mk_fx[m])
#elif MU_SET == 2
#define effect(m) (&ns_fx[m])
#elif MU_SET == 3
#define effect(m) (&fu_fx[m])
#elif MU_SET == 4
#define effect(m) (&te_fx[m])
#else
#define effect(m) (&ma_fx[m])
#endif
#endif
struct Engine { int mode, want, zone, on, cnt, wipe; /* memory still to clear before the next effect starts */ float t[5], k[5], tapk, fade, send, dry, wet, ddry, dwet, byp; float dl[32]; int dp, la, lb; float lx; /* dry delay: from, to, how far */ };
FITS(Engine);
#define G STATE(Engine, SL_ENGINE)

#ifdef MU_SINGLE
#define HYST 0.1f                   /* a real pot jitters */
#else
#define HYST 0.0f                   /* a plugin knob is exact and must match its label */
#endif
static int zone_of(float k, int n, int cur) {
    float p = k * (float)n; int z = (int)p; if (z >= n) z = n - 1;
    if (cur >= 0 && cur < n && p > (float)cur - HYST && p < (float)cur + 1 + HYST) return cur; /* hysteresis */
    return z;
}
static void load(void) {
    const Effect *e = effect(G.mode);
    C_.used = 0;                    /* already cleared */
    C_.hold = 0; mu_held = 0; mu_beat = 0;
    mu_zone = G.zone = e->zones ? zone_of(G.t[4], e->zones, -1) : 0;
    mu_lat = e->latency; e->init();
    for (int i = 0; i < 5; i++) G.k[i] = G.t[i];
    G.cnt = 0;
}
void mu_init(void) {
#ifdef MU_ALL
    int set = SET;
#endif
    for (int i = 0; i < SL_COUNT * MU_SLOT / 4; i++) ((uint32_t *)(void *)mu_inst)[i] = 0;
    for (int i = 0; i < ARENA_FLOATS; i++) ARENA[i] = 0;
    mu_seed = 22222;
#ifdef MU_ALL
    SET = set;
#endif
    mu_tapped = 0; G.tapk = 0.5f; G.mode = G.want = 0; G.on = mu_active = 1; G.send = 1; G.byp = 1; for (int i = 0; i < 5; i++) G.t[i] = 0.5f; load(); G.la = G.lb = mu_lat; G.lx = 1; G.fade = 0; }
void mu_mode(int m) { if (m >= 0 && m < MU_EFFECTS) G.want = m; }
void mu_knob(int i, float v) {
    if (i < 0 || i > 4) return;
    G.t[i] = clampf(v, 0, 1);
    if (i == 2 && absf(G.t[2] - G.tapk) > 0.025f) mu_tapped = 0;
}
void mu_hold(int on) { C_.hold = on && (SET || G.mode <= 4 || G.mode == 8); }
void mu_tap(float seconds) { mu_tapped = clampf(seconds, 0, 10) * FS; G.tapk = G.t[2]; }
void mu_on(int on) { G.on = on; mu_active = on; }
int mu_beat_ms(void) { return (int)(mu_beat * (1000.0f / FS)); }
int mu_memory(void) { return C_.used * 4; }

static void control(void) {
    const Effect *e = effect(G.mode);
    for (int i = 0; i < 5; i++) { G.k[i] += 0.02f * (G.t[i] - G.k[i]); if (absf(G.t[i] - G.k[i]) < 1e-4f) G.k[i] = G.t[i]; }
    int z = e->zones ? zone_of(G.t[4], e->zones, G.zone) : 0;
    if (G.wipe || G.want != G.mode || z != G.zone) { /* fade out, swap in silence, fade in */
        G.fade -= CTL / (0.012f * FS);
        if (G.fade <= 0) { /* a little per tick: clearing it all at once would hold up the dry sound */
            G.fade = 0; if (!G.wipe) G.wipe = C_.used + 1;
            int to = G.wipe - 1 > 1024 ? G.wipe - 1025 : 0;
            for (int i = to; i < G.wipe - 1; i++) ARENA[i] = 0;
            G.wipe = to + 1;
            if (!to) { G.wipe = 0; G.mode = G.want; load(); e = effect(G.mode); }
        }
    } else if (G.fade < 1) { G.fade += CTL / (0.025f * FS); if (G.fade > 1) G.fade = 1; }
    float hs = CTL / ((G.mode == 8 ? 0.8f : 0.12f) * FS);
    mu_held = clampf(mu_held + (C_.hold ? hs : -hs), 0, 1);
    float m = G.k[1], d, w;
    if (e->law == 2) { w = 1; d = 0; }
    else if (e->law == 3) { w = m; d = 1 - m; }
    else if (e->law || (e->straight >> G.zone & 1)) { w = clampf(2 * m, 0, 1); d = 1 - w; } /* noon and up = effect only */
    else { d = clampf(2 - 2 * m, 0, 1); w = clampf(2 * m, 0, 1); w *= sqrt_(w); }
    if (SET == 0 && G.mode <= 4) d += mu_held * (clampf(d, 0.7f, 1) - d); /* you can always hear yourself over a frozen reverb */
    int tails = (SET && SET != 3) || (SET == 0 && (G.mode <= 4 || G.mode == 7));
    if (!G.on) { d = 1; if (!tails) w = 0; }
    d = 1 - G.fade * (1 - d);                 /* the dry signal never drops out while switching */
    w *= G.fade;
    G.ddry = (d - G.dry) / CTL; G.dwet = (w - G.wet) / CTL;
    if (!G.wipe) e->ctl(G.k);
}
void mu_process(const float *in, float *out, int n) {
    for (int i = 0; i < n; i++) {
        if (G.cnt == 0) { control(); G.cnt = CTL; }
        G.cnt--;
        const Effect *e = effect(G.mode);
        float x = in[i];
        G.dl[G.dp] = x; float dry = G.dl[(G.dp - G.lb) & 31];
        if (G.lx < 1) { dry = lerp(G.dl[(G.dp - G.la) & 31], dry, G.lx); G.lx += 1.0f / 256; } /* slide to a new delay without a click */
        else if (G.lb != mu_lat) { G.la = G.lb; G.lb = mu_lat; G.lx = 0; }
        G.dp = (G.dp + 1) & 31;
        G.send += 0.004f * ((G.on ? 1.0f : 0.0f) - G.send);
        G.dry += G.ddry; G.wet += G.dwet;
        float y = G.wipe ? 0 : e->tick(x * G.send + 1e-9f * noise());
        out[i] = safety(G.dry * dry + G.wet * y);
    }
}
