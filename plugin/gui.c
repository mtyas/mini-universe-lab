/* SPDX-License-Identifier: MIT
 * The plugin's window (Windows). Everything is drawn here, pixel by pixel, and moves with the sound; only the letters come from
 * the system. Included by mu_clap.c. */
#define WIN32_LEAN_AND_MEAN
#define NOGDICAPMASKS
#include <windows.h>
#include <windowsx.h>
#define GW 880
#define GH 540
#define TX 232                      /* the tabs: first, width, step */
#define TW 100
#define TS 107
#define SY 54                       /* the picture: from here ... */
#define SB 330                      /* ... to here */
typedef struct { float x, y, vx, vy, life, hue; } Spark;
typedef struct {
    Mu *m; HWND w; HDC dc; HBITMAP bm; HFONT f[4]; uint32_t *px; int W, H; float s, t; int drag, hot, moved; double dv, dstart; int dy0, dx0; bool shown;
    float band[48], level, slow, beat, bass, bassavg, wave[512]; int fw; float mix;     /* mix: 0 .. 1 while a new firmware's picture comes in */
    struct { float x, y, z; } star[260]; Spark sp[160]; float fire[48][124], grow[18], mn, mm; uint32_t rnd; int sel; float selx, frame_ms;
} Gui;
static const uint32_t ACC[FIRMWARES] = { 0x6FB7FF, 0xE6A6FF, 0x35E8D8, 0xFF8A3C, 0x7BE88C, 0xBFD4F2 }, ACC2[FIRMWARES] = { 0xB58CFF, 0xFFC46B, 0xFF4FA3, 0xFFD257, 0xFFE27A, 0xFFA05C }, SKY1[FIRMWARES] = { 0x060A1C, 0x150823, 0x070B20, 0x0B0606, 0x03100B, 0x080A10 }, SKY2[FIRMWARES] = { 0x141E48, 0x3A1440, 0x2A1450, 0x2A0C08, 0x0E3626, 0x232A38 };
static const char *const MOTTO[FIRMWARES] = { "Reverbs, tape, drive, delay and movement", "Your guitar, wearing other instruments", "A band that follows you", "Nine ways to overheat a signal", "Phrases that live, mutate and die", "The guitar makes real things ring" };
static float rf_(Gui *g) { g->rnd = g->rnd * 1664525u + 1013904223u; return (float)(g->rnd >> 8) * 5.9604645e-8f; }
static float cl(float x, float a, float b) { return x < a ? a : x > b ? b : x; }
/* ---------- drawing ---------- */
static uint32_t mixc(uint32_t a, uint32_t b, float t) { uint32_t o = 0; t = cl(t, 0, 1); for (int s = 0; s < 24; s += 8) { float p = (float)(a >> s & 255), q = (float)(b >> s & 255); o |= (uint32_t)(p + (q - p) * t + 0.5f) << s; } return o; }
static inline void add(uint32_t *p, uint32_t c, int a) { /* light on top of light; a 0..256 */
    uint32_t d = *p, r = (d >> 16 & 255) + ((c >> 16 & 255) * (uint32_t)a >> 8), g = (d >> 8 & 255) + ((c >> 8 & 255) * (uint32_t)a >> 8), b = (d & 255) + ((c & 255) * (uint32_t)a >> 8);
    *p = (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b);
}
static inline void over(uint32_t *p, uint32_t c, int a) { uint32_t d = *p; uint32_t rb = d & 0xFF00FF, g = d & 0x00FF00; rb += (((c & 0xFF00FF) - rb) * (uint32_t)a) >> 8; g += (((c & 0x00FF00) - g) * (uint32_t)a) >> 8; *p = (rb & 0xFF00FF) | (g & 0x00FF00); }
#define BOX(x0_, y0_, x1_, y1_) int X0 = (int)cl((x0_) * g->s, 0, (float)g->W), Y0 = (int)cl((y0_) * g->s, 0, (float)g->H), X1 = (int)cl((x1_) * g->s + 1, 0, (float)g->W), Y1 = (int)cl((y1_) * g->s + 1, 0, (float)g->H); float inv = 1 / g->s; (void)inv
static void rect(Gui *g, float x0, float y0, float x1, float y1, uint32_t c, float a) { BOX(x0, y0, x1 - 1 / g->s, y1 - 1 / g->s); int A = (int)(cl(a, 0, 1) * 256); for (int y = Y0; y < Y1; y++) for (int x = X0; x < X1; x++) over(&g->px[y * g->W + x], c, A); }
static void glow(Gui *g, float cx, float cy, float r, uint32_t c, float a) {
    BOX(cx - r, cy - r, cx + r, cy + r); float q = 1 / (r * r);
    for (int y = Y0; y < Y1; y++) { float dy = ((float)y + 0.5f) * inv - cy; for (int x = X0; x < X1; x++) { float dx = ((float)x + 0.5f) * inv - cx, d = 1 - (dx * dx + dy * dy) * q; if (d > 0) add(&g->px[y * g->W + x], c, (int)(cl(d * d * a, 0, 1) * 256)); } }
}
static void disc(Gui *g, float cx, float cy, float r, uint32_t c, float a) {
    BOX(cx - r - 1, cy - r - 1, cx + r + 1, cy + r + 1);
    for (int y = Y0; y < Y1; y++) { float dy = ((float)y + 0.5f) * inv - cy; for (int x = X0; x < X1; x++) { float dx = ((float)x + 0.5f) * inv - cx, d = (r - sqrtf(dx * dx + dy * dy)) * g->s + 0.5f; if (d > 0) over(&g->px[y * g->W + x], c, (int)(cl(d, 0, 1) * a * 256)); } }
}
/* part of a ring; angles in turns, 0 = up, clockwise */
static void arc(Gui *g, float cx, float cy, float r, float w, float a0, float a1, uint32_t c, float a) {
    BOX(cx - r - w, cy - r - w, cx + r + w, cy + r + w);
    for (int y = Y0; y < Y1; y++) { float dy = ((float)y + 0.5f) * inv - cy; for (int x = X0; x < X1; x++) {
        float dx = ((float)x + 0.5f) * inv - cx, e = sqrtf(dx * dx + dy * dy), d = (w * 0.5f - fabsf(e - r)) * g->s + 0.5f; if (d <= 0) continue;
        float t = atan2f(dx, -dy) * 0.15915494f, k = 6.2831853f * r * g->s; float in = fminf((t - a0) * k, (a1 - t) * k) + 0.5f; if (in <= 0) continue;
        over(&g->px[y * g->W + x], c, (int)(cl(d, 0, 1) * cl(in, 0, 1) * a * 256)); } }
}
static void line(Gui *g, float x0, float y0, float x1, float y1, float w, uint32_t c, float a, int light) {
    BOX(fminf(x0, x1) - w, fminf(y0, y1) - w, fmaxf(x0, x1) + w, fmaxf(y0, y1) + w); float vx = x1 - x0, vy = y1 - y0, l = 1 / (vx * vx + vy * vy + 1e-9f);
    for (int y = Y0; y < Y1; y++) for (int x = X0; x < X1; x++) { float px = ((float)x + 0.5f) * inv - x0, py = ((float)y + 0.5f) * inv - y0, t = cl((px * vx + py * vy) * l, 0, 1), dx = px - t * vx, dy = py - t * vy, d = (w * 0.5f - sqrtf(dx * dx + dy * dy)) * g->s + 0.5f;
        if (d > 0) { int A = (int)(cl(d, 0, 1) * a * 256); if (light) add(&g->px[y * g->W + x], c, A); else over(&g->px[y * g->W + x], c, A); } }
}
static void text(Gui *g, int font, float x0, float y0, float x1, float y1, const char *s, uint32_t c, UINT how) {
    RECT r = { (int)(x0 * g->s), (int)(y0 * g->s), (int)(x1 * g->s), (int)(y1 * g->s) }; SelectObject(g->dc, g->f[font]); SetTextColor(g->dc, RGB(c >> 16 & 255, c >> 8 & 255, c & 255)); DrawTextA(g->dc, s, -1, &r, how | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_NOCLIP);
}
/* ---------- listening ---------- */
static void hear(Gui *g) {
    enum { N = 1024 }; static float win[N]; if (!win[N / 2]) for (int i = 0; i < N; i++) win[i] = 0.5f - 0.5f * cosf(6.2831853f * (float)i / N);
    float re[N], im[N], e = 0; uint32_t w = g->m->sw; const float *sc = g->m->scope;
    for (int i = 0; i < N; i++) { float v = sc[(w - N + (uint32_t)i) & 4095]; e += v * v; int j = 0; for (int b = 0; b < 10; b++) j |= (i >> b & 1) << (9 - b); re[j] = v * win[i]; im[j] = 0; }
    for (int i = 0; i < 512; i++) g->wave[i] = sc[(w - 512 + (uint32_t)i) & 4095];
    for (int n = 2; n <= N; n *= 2) for (int k = 0; k < n / 2; k++) { float c = cosf(6.2831853f * (float)k / (float)n), s = -sinf(6.2831853f * (float)k / (float)n); for (int i = k; i < N; i += n) { int j = i + n / 2; float a = re[j] * c - im[j] * s, b = re[j] * s + im[j] * c; re[j] = re[i] - a; im[j] = im[i] - b; re[i] += a; im[i] += b; } }
    e = sqrtf(e / N); g->slow = fmaxf(g->slow * 0.997f, fmaxf(e, 0.004f)); float n = cl(e / g->slow, 0, 1); if (e < 0.0003f) n = 0; g->level += (n > g->level ? 0.6f : 0.12f) * (n - g->level);
    for (int b = 0; b < 48; b++) { int lo = (int)(2 * powf(200, (float)b / 48)), hi = (int)(2 * powf(200, (float)(b + 1) / 48)); if (hi <= lo) hi = lo + 1; float p = 0; for (int k = lo; k < hi && k < N / 2; k++) p = fmaxf(p, re[k] * re[k] + im[k] * im[k]); p = sqrtf(p) / (N * 0.25f) / (g->slow * 1.6f) * (1 + 0.05f * (float)b); p = e < 0.0003f ? 0 : cl(sqrtf(p), 0, 1); g->band[b] += (p > g->band[b] ? 0.55f : 0.14f) * (p - g->band[b]); }
    float bs = (g->band[2] + g->band[4] + g->band[7]) / 3; if (bs > g->bassavg * 1.35f + 0.05f) g->beat = 1; g->bassavg += 0.08f * (bs - g->bassavg); g->beat *= 0.88f; g->bass = bs;
}
static Spark *spark(Gui *g) { int b = 0; for (int i = 0; i < 160; i++) { if (g->sp[i].life <= 0) return &g->sp[i]; if (g->sp[i].life < g->sp[b].life) b = i; } return &g->sp[b]; }
/* ---------- the six pictures ---------- */
static void sky(Gui *g, uint32_t a, uint32_t b) { int y0 = (int)(SY * g->s), y1 = (int)(SB * g->s); for (int y = y0; y < y1 && y < g->H; y++) { uint32_t c = mixc(a, b, powf((float)(y - y0) / (float)(y1 - y0), 1.4f)); uint32_t *p = g->px + y * g->W; for (int x = 0; x < g->W; x++) p[x] = c; } }
static void scene_lab(Gui *g) {
    float cx = GW / 2, cy = 176, sp = 0.003f + 0.018f * g->level;
    for (int i = 0; i < 260; i++) { g->star[i].z -= sp; if (g->star[i].z < 0.06f || g->star[i].z > 1) { g->star[i].x = rf_(g) * 2 - 1; g->star[i].y = rf_(g) * 2 - 1; g->star[i].z = 1; } float z = 1 / g->star[i].z, x = cx + g->star[i].x * 300 * z, y = cy + g->star[i].y * 110 * z; if (x < 0 || x > GW || y < SY + 2 || y > SB - 2) continue; float b = 1 - g->star[i].z; glow(g, x, y, 1 + 2.2f * b, i % 5 ? 0xDDE8FF : ACC2[0], b); }
    glow(g, 180, 110, 240, 0x3A2C90, 0.35f + 0.2f * g->bass); glow(g, 720, 230, 260, 0x14507A, 0.35f + 0.2f * g->level); glow(g, cx, cy, 130 + 50 * g->level, ACC[0], 0.30f + 0.35f * g->level);
    for (int half = 0; half < 2; half++) { /* the ring is the sound itself: behind the planet first, then in front */
        float ox = 0, oy = 0; for (int i = 0; i <= 128; i++) { float a = ((float)i / 128 * 0.5f + (half ? 0.25f : 0.75f)) * 6.2831853f, r = 118 + 40 * cl(g->wave[(i * 2 + half * 256) & 511] / (g->slow * 3), -1, 1) * cl(sinf((float)i / 128 * 3.14159f) * 4, 0, 1), x = cx + r * sinf(a), y0 = -r * 0.24f * cosf(a), y = cy + y0 + (x - cx) * -0.16f; if (i) { line(g, ox, oy, x, y, 5, ACC[0], 0.12f, 1); line(g, ox, oy, x, y, 1.7f, mixc(ACC[0], 0xFFFFFF, 0.5f), 0.9f, 1); } ox = x; oy = y; }
        if (!half) { float r = 56 + 3 * g->bass; disc(g, cx, cy, r, 0x101A44, 1); int s = (int)(r * g->s); int px = (int)(cx * g->s), py = (int)(cy * g->s);
            for (int y = -s; y <= s; y++) for (int x = -s; x <= s; x++) { float u = (float)x / (float)s, v = (float)y / (float)s, d = u * u + v * v; if (d >= 1 || py + y < 0 || py + y >= g->H) continue; float z = sqrtf(1 - d), l = cl(-0.55f * u - 0.5f * v + 0.67f * z, 0, 1), lon = u / (z + 0.35f) + g->t * 0.12f, n = 0.5f + 0.25f * sinf(9 * v + 1.6f * sinf(3 * lon + 2 * v)) + 0.2f * sinf(17 * v + 1.3f * sinf(5 * lon)); add(&g->px[(py + y) * g->W + px + x], mixc(0x3B63C8, 0xC0A2FF, n), (int)(230 * l * l * cl((1 - d) * 12, 0, 1)) + (int)(40 * d * d)); } }
    }
}
static void scene_mask(Gui *g) {
    for (int l = 0; l < 6; l++) { /* six ribbons, low notes behind, high ones in front */
        float e = 0; for (int b = l * 7 + 3; b < l * 7 + 10; b++) e = fmaxf(e, g->band[b < 48 ? b : 47]); uint32_t c = mixc(ACC[1], ACC2[1], (float)l / 5); float base = 205 - 12 * (float)l, *q = (float[GW / 8 + 2]){ 0 };
        for (int i = 0; i <= GW / 8; i++) { float x = (float)i * 8 / GW; q[i] = base - (10 + 85 * e) * sinf(3.14159f * x) * (0.55f + 0.45f * sinf(x * (7 + 2.3f * (float)l) + g->t * (0.7f + 0.23f * (float)l) + (float)l * 1.9f)) + 6 * g->wave[(i * 4) & 511] / g->slow; }
        for (int i = 0; i < GW / 8; i++) line(g, (float)i * 8, q[i], (float)i * 8 + 8, q[i + 1], 2.2f, c, 0.75f, 1);
        int X = g->W; for (int x = 0; x < X; x++) { float u = (float)x / g->s / 8; int i = (int)u; if (i > GW / 8 - 1) i = GW / 8 - 1; float y = q[i] + (q[i + 1] - q[i]) * (u - (float)i); int a = (int)(y * g->s), n = (int)(70 * g->s); for (int k = 0; k < n; k++) if (a + k >= (int)(SY * g->s) && a + k < (int)(SB * g->s)) add(&g->px[(a + k) * X + x], c, (int)((float)(n - k) / (float)n * (12 + 46 * e))); }
    }
    static const int gap = 3; for (int b = gap; b < 48; b++) if (g->band[b] > 0.42f && g->band[b] >= g->band[b - 1] && (b == 47 || g->band[b] > g->band[b + 1]) && rf_(g) < 0.22f) { Spark *s = spark(g); *s = (Spark){ 60 + (GW - 120) * (float)b / 48, 214, (rf_(g) - 0.5f) * 0.6f, -0.8f - 1.3f * g->band[b], 1, (float)b / 48 }; }
    for (int i = 0; i < 160; i++) if (g->sp[i].life > 0) { Spark *s = &g->sp[i]; s->x += s->vx + 0.4f * sinf(g->t * 2 + (float)i); s->y += s->vy; s->life -= 0.011f; uint32_t c = mixc(ACC[1], ACC2[1], s->hue); if (s->y > SY + 12) { glow(g, s->x, s->y, 15, c, 0.55f * s->life); disc(g, s->x, s->y, 3.4f * s->life + 0.8f, mixc(c, 0xFFFFFF, 0.6f), s->life); } }
}
static void scene_night(Gui *g) {
    float mx = 680, my = 112; glow(g, mx, my, 150 + 40 * g->beat, 0xB060FF, 0.35f + 0.3f * g->beat); disc(g, mx, my, 30, 0xFFE9F4, 0.95f); disc(g, mx + 9, my - 5, 27, 0x241046, 0.25f);
    for (int i = 0; i < 70; i++) { float x = (float)(i * 197 % GW), y = SY + 6 + (float)(i * 89 % 120); glow(g, x, y, 1.6f, 0xFFFFFF, 0.35f + 0.3f * sinf(g->t * 2 + (float)i)); }
    for (int i = 0; i < 22; i++) { float x = (float)i * 41 - 8, h = 40 + (float)(i * 53 % 38); rect(g, x, 246 - h - 14, x + 38, 246, 0x1A1140, 1); }
    for (int i = 0; i < 24; i++) { /* every building is a band of the sound; its windows light up from the ground */
        float x = 14 + (float)i * 35.6f, h = 52 + (float)(i * 37 % 50), e = fmaxf(g->band[2 * i], g->band[2 * i + 1]); uint32_t c = mixc(ACC2[2], ACC[2], (float)i / 23); rect(g, x, 246 - h, x + 30, 246, 0x0A0820, 1); rect(g, x, 246 - h, x + 30, 246 - h + 1.5f, c, 0.25f + 0.75f * e);
        int rows = (int)(h / 9); for (int r = 0; r < rows; r++) for (int k = 0; k < 3; k++) { float on = cl(e * (float)rows * 1.15f - (float)r, 0, 1); int home = (i * 7 + r * 5 + k * 3) % 11 == 0; rect(g, x + 4 + (float)k * 8, 246 - 7 - (float)r * 9, x + 9 + (float)k * 8, 246 - 2.5f - (float)r * 9, on > 0.05f ? c : 0xFFD98A, fmaxf(on * 0.95f, home ? 0.45f : 0.05f)); }
        if (e > 0.3f) glow(g, x + 15, 246 - h * 0.5f, 46, c, 0.22f * e);
    }
    rect(g, 0, 246, GW, SB, 0x0A0720, 1); int y0 = (int)(246 * g->s), y1 = (int)(SB * g->s); /* wet street: the same picture, upside down and shaking */
    for (int y = y0; y < y1; y++) { int k = y0 - 1 - (int)((float)(y - y0) * 1.25f), sh = (int)(g->s * 2.2f * sinf((float)y * 0.7f / g->s + g->t * 5)); if (k < (int)(SY * g->s)) break; float f = 0.42f * (1 - (float)(y - y0) / (float)(y1 - y0)); for (int x = 0; x < g->W; x++) { int q = x + sh; if (q >= 0 && q < g->W) add(&g->px[y * g->W + x], g->px[k * g->W + q], (int)(256 * f)); } }
    for (int i = 0; i < 9; i++) { float p = fmodf((float)i / 9 + g->t * 0.06f, 1), y = 246 + 84 * p * p; rect(g, 0, y, GW, y + 0.8f + p, ACC2[2], (0.10f + 0.5f * g->beat) * p); }
}
static void scene_fire(Gui *g) {
    enum { FW = 124, FH = 48 }; float drive = (float)g->m->v[P_KNOB], heat = 0.34f + 0.12f * drive + 0.62f * g->level;
    for (int x = 0; x < FW; x++) { float b = g->band[(x < FW / 2 ? FW / 2 - 1 - x : x - FW / 2) * 46 / (FW / 2)]; g->fire[FH - 1][x] = cl(heat * (0.55f + 0.6f * rf_(g)) + 0.45f * b * g->level, 0, 1.25f); }
    for (int step = 0; step < 2; step++) for (int y = 0; y < FH - 1; y++) for (int x = 0; x < FW; x++) { int d = (int)(rf_(g) * 3) - 1, q = x + d; q = q < 0 ? 0 : q >= FW ? FW - 1 : q; float v = 0.5f * g->fire[y + 1][q] + 0.25f * (g->fire[y + 1][x] + g->fire[y + 2 < FH ? y + 2 : FH - 1][q]) - 0.030f * rf_(g); g->fire[y][x] = v < 0 ? 0 : v; }
    int y0 = (int)(SY * g->s), y1 = (int)(SB * g->s); static uint32_t pal[256]; if (!pal[255]) for (int i = 0; i < 256; i++) { float v = (float)i / 255; pal[i] = v < 0.33f ? mixc(0x000000, 0x9A1406, v * 3) : v < 0.66f ? mixc(0x9A1406, 0xFF7A18, (v - 0.33f) * 3) : mixc(0xFF7A18, 0xFFF0B0, (v - 0.66f) * 3); }
    for (int y = y0; y < y1; y++) { float v = (float)(y - y0) / (float)(y1 - y0) * (FH - 1.01f); int j = (int)v; float fy = v - (float)j; uint32_t *p = g->px + y * g->W; for (int x = 0; x < g->W; x++) { float u = (float)x / (float)g->W * (FW - 1.01f); int i = (int)u; float fx = u - (float)i, a = g->fire[j][i] + (g->fire[j][i + 1] - g->fire[j][i]) * fx, b = g->fire[j + 1][i] + (g->fire[j + 1][i + 1] - g->fire[j + 1][i]) * fx, t = a + (b - a) * fy; add(p + x, pal[(int)(cl(t, 0, 1) * 255)], 235); } }
    if (rf_(g) < 0.15f + 0.8f * g->level) { Spark *s = spark(g); *s = (Spark){ GW * rf_(g), SB - 40, (rf_(g) - 0.5f) * 2, -1.5f - 3.5f * rf_(g) * (0.4f + g->level), 1, rf_(g) }; }
    for (int i = 0; i < 160; i++) if (g->sp[i].life > 0) { Spark *s = &g->sp[i]; float ox = s->x, oy = s->y; s->x += s->vx + 0.8f * sinf(g->t * 4 + (float)i); s->y += s->vy; s->life -= 0.014f; if (s->y > SY + 4) line(g, ox, oy, s->x, s->y, 1.8f, 0xFFC060, s->life, 1); }
}
static void scene_terra(Gui *g) { /* a jar in the dark: every plant is a band of the sound, grows when it hears something and sinks back slowly */
    glow(g, 440, 330, 420, 0x1E7A4C, 0.30f + 0.25f * g->level); for (int i = 0; i < 40; i++) { float a = g->t * (0.10f + 0.005f * (float)i) + (float)i * 2.4f, x = GW * (0.5f + 0.5f * sinf(a * 0.7f + (float)i)), y = 130 + 62 * sinf(a * 1.3f + (float)i * 1.7f), b = 0.5f + 0.5f * sinf(g->t * 3 + (float)i * 2.1f); glow(g, x, y, 9, ACC2[4], b * (0.15f + 0.7f * g->level)); }
    for (int i = 0; i < 18; i++) {
        float e = fmaxf(g->band[(i * 5 + 3) % 48], 0.8f * g->band[(i * 5 + 4) % 48]), *h = &g->grow[i]; *h += (e > *h ? 0.10f : 0.012f) * (e - *h);
        float x = 28 + 48.5f * (float)i, y = 262, len = 5 + 12.5f * *h, a = 0.10f * sinf((float)i * 2.7f); uint32_t c = mixc(0x1F9A5A, ACC[4], *h); float ox = x, oy = y;
        for (int k = 0; k < 13; k++) { a += 0.030f * sinf(g->t * (0.8f + 0.05f * (float)i) + (float)k * 0.35f + (float)i) + 0.012f * sinf((float)i * 1.3f); ox = x; oy = y; x += len * sinf(a); y -= len * cosf(a); line(g, ox, oy, x, y, 4.2f - 0.26f * (float)k, c, 0.95f, 0);
            if (k > 1 && k < 12) { float s = k & 1 ? 1.0f : -1.0f, l = (15 - (float)k) * (0.35f + 1.1f * *h), b = a + s * (1.05f + 0.15f * sinf(g->t * 1.7f + (float)(k + i))); float lx = x + l * sinf(b), ly = y - l * cosf(b); line(g, x, y, lx, ly, 3.2f, mixc(c, 0x0B3A24, 0.25f), 0.9f, 0); disc(g, lx, ly, 1.5f + 2.3f * *h, c, 0.9f); } }
        uint32_t f = mixc(ACC2[4], 0xFF7FB0, (float)(i * 7 % 10) / 9); glow(g, x, y, 12 + 26 * *h, f, 0.25f + 0.6f * *h); disc(g, x, y, 2 + 4 * *h, mixc(f, 0xFFFFFF, 0.4f), 1);
    }
    rect(g, 0, 262, GW, SB, 0x0A140D, 1); for (int i = 0; i < 110; i++) { float y = 268 + 9 * cl(g->wave[(i * 4) & 511] / (g->slow * 3), -1, 1); line(g, (float)i * 8, y, (float)i * 8 + 8, 268 + 9 * cl(g->wave[(i * 4 + 4) & 511] / (g->slow * 3), -1, 1), 1.6f, 0x8A6A3C, 0.8f, 0); }
}
static void scene_matter(Gui *g) { /* sand on a shaking plate gathers where the plate stands still; which pattern depends on what is ringing */
    enum { CW = 222, CH = 71 }; static float cell[CH][CW]; float s = 0, n = 0; for (int b = 0; b < 48; b++) { float e = g->band[b] * g->band[b]; s += e * (float)b; n += e; } if (n > 0.02f) { float c = s / n; g->mn += 0.035f * (1.5f + 0.17f * c - g->mn); g->mm += 0.035f * (3.5f + 0.24f * c + 2 * g->bass - g->mm); }
    float cx[2][CW], cy[2][CH], a = g->mn + 1, b = g->mm + 1, w = 0.34f - 0.22f * g->level; for (int i = 0; i < CW; i++) { float x = ((float)i / (CW - 1) - 0.5f) * 3.2f * 3.14159f; cx[0][i] = cosf(a * x); cx[1][i] = cosf(b * x); } for (int j = 0; j < CH; j++) { float y = ((float)j / (CH - 1) - 0.5f) * 3.14159f; cy[0][j] = cosf(a * y); cy[1][j] = cosf(b * y); }
    for (int j = 0; j < CH; j++) for (int i = 0; i < CW; i++) { float v = fabsf(cx[0][i] * cy[1][j] - cx[1][i] * cy[0][j]), q = cl(1 - v / w, 0, 1); cell[j][i] += 0.25f * (q * q * (0.45f + 0.55f * rf_(g)) - cell[j][i]); }
    int y0 = (int)(SY * g->s), y1 = (int)(SB * g->s); glow(g, 440, 180, 420, ACC2[5], 0.10f + 0.30f * g->level);
    for (int y = y0; y < y1; y++) { float v = (float)(y - y0) / (float)(y1 - y0) * (CH - 1.01f); int j = (int)v; float fy = v - (float)j; uint32_t *p = g->px + y * g->W; for (int x = 0; x < g->W; x++) { float u = (float)x / (float)g->W * (CW - 1.01f); int i = (int)u; float fx = u - (float)i, q = (cell[j][i] * (1 - fx) + cell[j][i + 1] * fx) * (1 - fy) + (cell[j + 1][i] * (1 - fx) + cell[j + 1][i + 1] * fx) * fy; add(p + x, mixc(ACC[5], ACC2[5], g->level * (0.3f + 0.7f * fabsf(2 * (float)x / (float)g->W - 1))), (int)(q * (70 + 180 * g->level))); } }
    if (g->beat > 0.8f) for (int i = 0; i < 5; i++) { Spark *k = spark(g); *k = (Spark){ GW * rf_(g), 90 + 150 * rf_(g), (rf_(g) - 0.5f) * 5, -2.5f * rf_(g) - 0.6f, 1, rf_(g) }; } /* grains thrown up by a hard stroke */
    for (int i = 0; i < 160; i++) if (g->sp[i].life > 0) { Spark *k = &g->sp[i]; k->x += k->vx; k->y += k->vy; k->vy += 0.10f; k->life -= 0.02f; if (k->y > SY + 4 && k->y < SB) disc(g, k->x, k->y, 1.6f, 0xFFF2DC, k->life); }
}
/* ---------- the whole window ---------- */
static float knob_x(int k) { return 116 + 162 * (float)k; }
static double shown_v(Gui *g, int id) { return g->drag == id ? g->dv : g->m->v[id]; }
static float node_x(int i) { return 60 + 95 * (float)i; }
static float node_y(int i) { float u = (float)(i - 4) / 4; return 282 + 9 * u * u; }
static const char *fx_name(const Mu *m, int e) { return fw_of(m) ? FX2[fw_of(m) - 1][e] : FXN[e]; }
static bool can_hold(const Mu *m) { int f = fw_of(m), e = (int)m->v[P_EFFECT]; return f == 0 ? e <= 4 || e == 8 : f == 1 ? e == 8 : f >= 4; }
static void paint(Gui *g) {
    LARGE_INTEGER a, b, fr; QueryPerformanceCounter(&a); Mu *m = g->m; int fw = fw_of(m), e = (int)(m->v[P_EFFECT] + 0.5); bool on = m->v[P_BYPASS] < 0.5; char s[96]; const clap_plugin_t *p = &m->plugin;
    if (fw != g->fw) { g->fw = fw; g->mix = 0; memset(g->sp, 0, sizeof g->sp); } g->mix = cl(g->mix + 0.05f, 0, 1); g->t += 0.033f; hear(g); GdiFlush();
    uint32_t ac = ACC[fw], ac2 = ACC2[fw], panel = mixc(0x0B0D14, SKY2[fw], 0.10f);
    for (int i = 0; i < g->W * g->H; i++) g->px[i] = panel;
    sky(g, SKY1[fw], SKY2[fw]); if (fw == 0) scene_lab(g); else if (fw == 1) scene_mask(g); else if (fw == 2) scene_night(g); else if (fw == 3) scene_fire(g); else if (fw == 4) scene_terra(g); else scene_matter(g);
    if (!on) rect(g, 0, SY, GW, SB, 0x08090E, 0.72f);
    if (g->mix < 1) rect(g, 0, SY, GW, SB, 0xFFFFFF, 0.5f * (1 - g->mix) * (1 - g->mix));
    rect(g, 0, SB, GW, GH, panel, 1);                                          /* nothing of the picture behind the knobs */
    /* a darker foot for the nine positions */
    { int y0 = (int)(248 * g->s), y1 = (int)(SB * g->s); for (int y = y0; y < y1; y++) { int A = (int)(190 * cl((float)(y - y0) / (float)(y1 - y0) * 2.2f, 0, 1)); for (int x = 0; x < g->W; x++) over(&g->px[y * g->W + x], 0x07080D, A); } }
    g->selx += 0.25f * (node_x(e) - g->selx); for (int i = 0; i < 8; i++) line(g, node_x(i), node_y(i), node_x(i + 1), node_y(i + 1), 1.4f, 0x8A93A8, 0.45f, 0);
    { float u = (g->selx - node_x(4)) / 380; glow(g, g->selx, 282 + 9 * u * u, 30 + 10 * g->level, ac, 0.8f); }
    for (int i = 0; i < 9; i++) { int h = g->hot == 200 + i; disc(g, node_x(i), node_y(i), i == e ? 7.5f : h ? 6.5f : 4.5f, i == e ? 0xFFFFFF : h ? ac : 0xAAB2C6, 1); }
    /* header */
    rect(g, 0, 0, GW, SY, 0x0A0B11, 1); rect(g, 0, SY - 1, GW, SY, ac, 0.6f);
    for (int i = 0; i < FIRMWARES; i++) { float x = TX + TS * (float)i; int h = g->hot == 100 + i; if (i == fw) { rect(g, x, 10, x + TW, 44, ac, 0.20f); rect(g, x, 42, x + TW, 44, ac, 1); } else rect(g, x, 10, x + TW, 44, 0xFFFFFF, h ? 0.12f : 0.05f); }
    /* knobs */
    for (int k = 0; k < 5; k++) {
        float x = knob_x(k), y = 416, v = (float)shown_v(g, P_KNOB + k), a0 = -0.375f, a1 = a0 + 0.75f * v; int h = g->hot == P_KNOB + k || g->drag == P_KNOB + k;
        arc(g, x, y, 40, 5, -0.375f, 0.375f, 0x2A2F3D, 1); if (v > 0.002f) arc(g, x, y, 40, 5, a0, a1, mixc(ac, ac2, v), 1);
        glow(g, x + 40 * sinf(a1 * 6.2831853f), y - 40 * cosf(a1 * 6.2831853f), 13 + (h ? 5 : 0) + 5 * g->level, ac2, 0.9f); disc(g, x, y, 31, 0x05060A, 0.8f); disc(g, x, y, 29.5f, h ? 0x343B4E : 0x272C3A, 1); disc(g, x, y - 1.5f, 27, h ? 0x3A4257 : 0x2D3343, 1);
        line(g, x + 12 * sinf(a1 * 6.2831853f), y - 12 * cosf(a1 * 6.2831853f), x + 24 * sinf(a1 * 6.2831853f), y - 24 * cosf(a1 * 6.2831853f), 3.4f, 0xFFFFFF, 1, 0);
    }
    /* foot: lamp, freeze, level */
    disc(g, 34, 516, 8, 0x05060A, 1); disc(g, 34, 516, 5.5f, on ? 0xFF4038 : 0x40201E, 1); if (on) glow(g, 34, 516, 20, 0xFF4038, 0.6f); rect(g, 16, 502, 134, 530, 0xFFFFFF, g->hot == P_BYPASS ? 0.10f : 0.04f);
    int hold = can_hold(m); if (hold) rect(g, 146, 502, 264, 530, m->v[P_HOLD] > 0.5 ? ac : 0xFFFFFF, m->v[P_HOLD] > 0.5 ? 0.45f : g->hot == P_HOLD ? 0.10f : 0.04f);
    for (int i = 0; i < 24; i++) rect(g, 640 + 9 * (float)i, 511, 646 + 9 * (float)i, 521, (float)i < 24 * g->level ? mixc(ac, ac2, (float)i / 23) : 0x232837, 1);
    /* letters last */
    text(g, 1, 18, 0, TX, SY - 2, "MINI UNIVERSE", 0xFFFFFF, DT_LEFT); for (int i = 0; i < FIRMWARES; i++) text(g, 0, TX + TS * (float)i, 10, TX + TW + TS * (float)i, 42, i ? FWN[i] : "Lab", i == fw ? 0xFFFFFF : 0xB4BBCB, DT_CENTER);
    text(g, 2, 20, 62, 640, 104, fx_name(m, e), 0xFFFFFF, DT_LEFT); text(g, 0, 22, 102, 640, 122, MOTTO[fw], mixc(ac, 0xFFFFFF, 0.55f), DT_LEFT);
    for (int i = 0; i < 9; i++) text(g, 3, node_x(i) - 60, node_y(i) + 10, node_x(i) + 60, node_y(i) + 30, fx_name(m, i), i == e ? 0xFFFFFF : 0xA9B1C4, DT_CENTER);
    for (int k = 0; k < 5; k++) { float x = knob_x(k); text(g, 0, x - 80, 344, x + 80, 366, knob_name(m, k), 0xDCE1EC, DT_CENTER); pa_text(p, (clap_id)(P_KNOB + k), shown_v(g, P_KNOB + k), s, sizeof s); text(g, 0, x - 80, 462, x + 80, 484, s, mixc(ac, 0xFFFFFF, 0.35f), DT_CENTER); }
    text(g, 3, 50, 502, 134, 530, on ? "Effect on" : "Bypassed", 0xDCE1EC, DT_LEFT); if (hold) text(g, 3, 146, 502, 264, 530, fw == 0 && e == 8 ? "Fast" : "Freeze", 0xFFFFFF, DT_CENTER);
    text(g, 3, 480, 502, 628, 530, "Output", 0x8A93A8, DT_RIGHT);
    QueryPerformanceCounter(&b); QueryPerformanceFrequency(&fr); g->frame_ms += 0.1f * ((float)(b.QuadPart - a.QuadPart) * 1000 / (float)fr.QuadPart - g->frame_ms);
}
/* ---------- hands ---------- */
static void send_edit(Mu *m, int kind, int id, double v) {
    if (m->ew - __atomic_load_n(&m->er, __ATOMIC_ACQUIRE) >= 255) return;
    m->edit[m->ew & 255].kind = kind; m->edit[m->ew & 255].id = (clap_id)id; m->edit[m->ew & 255].v = v; __atomic_store_n(&m->ew, m->ew + 1, __ATOMIC_RELEASE); if (m->hp && m->hp->request_flush) m->hp->request_flush(m->host);
}
static void tap_edit(Mu *m, int id, double v) { send_edit(m, 0, id, 0); send_edit(m, 1, id, v); send_edit(m, 2, id, 0); }
static int under(Gui *g, float x, float y) {
    x /= g->s; y /= g->s; for (int i = 0; i < FIRMWARES; i++) if (y > 8 && y < 46 && x >= TX + TS * (float)i && x < TX + TW + TS * (float)i) return 100 + i;
    for (int i = 0; i < 9; i++) if (fabsf(x - node_x(i)) < 47 && y > node_y(i) - 16 && y < node_y(i) + 32) return 200 + i;
    for (int k = 0; k < 5; k++) if (fabsf(x - knob_x(k)) < 52 && y > 366 && y < 488) return P_KNOB + k;
    if (y > 500 && y < 532) { if (x > 16 && x < 134) return P_BYPASS; if (x > 146 && x < 264 && can_hold(g->m)) return P_HOLD; }
    return -1;
}
static void surface(Gui *g, int W, int H) {
    if (g->bm) DeleteObject(g->bm);
    for (int i = 0; i < 4; i++) if (g->f[i]) DeleteObject(g->f[i]);
    g->W = W; g->H = H; g->s = (float)W / GW; if ((float)H / GH < g->s) g->s = (float)H / GH;
    BITMAPINFO bi = { 0 }; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = W; bi.bmiHeader.biHeight = -H; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; void *px = NULL; g->bm = CreateDIBSection(g->dc, &bi, DIB_RGB_COLORS, &px, NULL, 0); g->px = (uint32_t *)px; SelectObject(g->dc, g->bm); SetBkMode(g->dc, TRANSPARENT);
    static const int size[4] = { 15, 21, 34, 13 }, wt[4] = { 500, 700, 700, 500 }; for (int i = 0; i < 4; i++) g->f[i] = CreateFontA(-(int)((float)size[i] * g->s + 0.5f), 0, 0, 0, wt[i], 0, 0, 0, DEFAULT_CHARSET, OUT_TT_PRECIS, 0, ANTIALIASED_QUALITY, 0, "Segoe UI");
}
static LRESULT CALLBACK gui_proc(HWND w, UINT msg, WPARAM wp, LPARAM lp) {
    Gui *g = (Gui *)GetWindowLongPtrA(w, GWLP_USERDATA); if (!g) return DefWindowProcA(w, msg, wp, lp); Mu *m = g->m;
    switch (msg) {
    case WM_ERASEBKGND: return 1;
    case WM_TIMER: if (g->px && IsWindowVisible(w)) { paint(g); InvalidateRect(w, NULL, FALSE); } return 0;
    case WM_PAINT: { PAINTSTRUCT ps; HDC d = BeginPaint(w, &ps); BitBlt(d, 0, 0, g->W, g->H, g->dc, 0, 0, SRCCOPY); EndPaint(w, &ps); return 0; }
    case WM_LBUTTONDOWN: { int h = under(g, (float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp));
        if (h >= 200) tap_edit(m, P_EFFECT, h - 200); else if (h >= 100) tap_edit(m, P_FW, h - 100); else if (h == P_BYPASS || h == P_HOLD) tap_edit(m, h, m->v[h] < 0.5);
        else if (h >= P_KNOB) { g->drag = h; g->dv = m->v[h]; g->dy0 = GET_Y_LPARAM(lp); SetCapture(w); send_edit(m, 0, h, 0); } return 0; }
    case WM_LBUTTONDBLCLK: { int h = under(g, (float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp)); if (h >= P_KNOB && h < P_HOLD) tap_edit(m, h, 0.5); else return gui_proc(w, WM_LBUTTONDOWN, wp, lp); return 0; }
    case WM_MOUSEMOVE: if (g->drag >= 0) { int y = GET_Y_LPARAM(lp); g->dv = cl((float)(g->dv + (g->dy0 - y) / (g->s * (wp & MK_SHIFT ? 1200.0 : 200.0))), 0, 1); g->dy0 = y; send_edit(m, 1, g->drag, g->dv); }
        else { g->hot = under(g, (float)GET_X_LPARAM(lp), (float)GET_Y_LPARAM(lp)); TRACKMOUSEEVENT t = { sizeof t, TME_LEAVE, w, 0 }; TrackMouseEvent(&t); SetCursor(LoadCursor(NULL, g->hot >= 0 ? IDC_HAND : IDC_ARROW)); } return 0;
    case WM_MOUSELEAVE: g->hot = -1; return 0;
    case WM_LBUTTONUP: if (g->drag >= 0) { send_edit(m, 2, g->drag, 0); ReleaseCapture(); } return 0;
    case WM_CAPTURECHANGED: g->drag = -1; return 0;
    case WM_MOUSEWHEEL: { POINT q = { GET_X_LPARAM(lp), GET_Y_LPARAM(lp) }; ScreenToClient(w, &q); int h = under(g, (float)q.x, (float)q.y); if (h >= P_KNOB && h < P_HOLD) tap_edit(m, h, cl((float)(m->v[h] + GET_WHEEL_DELTA_WPARAM(wp) / 120.0 * (GET_KEYSTATE_WPARAM(wp) & MK_SHIFT ? 0.005 : 0.03)), 0, 1)); return 0; }
    }
    return DefWindowProcA(w, msg, wp, lp);
}
#define GUI SELF; Gui *g = (Gui *)m->gui
static HINSTANCE self_dll(void) { HMODULE h = NULL; GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)(void *)gui_proc, &h); return h; }
static int gui_users;
static bool gui_api(const clap_plugin_t *p, const char *api, bool floating) { (void)p; return !floating && !strcmp(api, CLAP_WINDOW_API_WIN32); }
static bool gui_pref(const clap_plugin_t *p, const char **api, bool *floating) { (void)p; *api = CLAP_WINDOW_API_WIN32; *floating = false; return true; }
static bool gui_create(const clap_plugin_t *p, const char *api, bool floating) {
    SELF; if (!gui_api(p, api, floating) || m->gui) return false; Gui *g = (Gui *)calloc(1, sizeof *g); if (!g) return false;
    g->m = m; g->drag = g->hot = -1; g->rnd = 7; g->mix = 1; g->fw = fw_of(m); g->selx = node_x((int)m->v[P_EFFECT]); g->slow = 0.02f; for (int i = 0; i < 260; i++) { g->star[i].x = rf_(g) * 2 - 1; g->star[i].y = rf_(g) * 2 - 1; g->star[i].z = 0.06f + 0.94f * rf_(g); }
    if (!gui_users++) { WNDCLASSA c = { 0 }; c.style = CS_DBLCLKS; c.lpfnWndProc = gui_proc; c.hInstance = self_dll(); c.lpszClassName = "MiniUniverseWindow"; RegisterClassA(&c); }
    g->dc = CreateCompatibleDC(NULL); surface(g, GW, GH); m->gui = g; return g->px != NULL;
}
static void gui_destroy(const clap_plugin_t *p) {
    GUI; if (!g) return; m->gui = NULL; if (g->w) { KillTimer(g->w, 1); SetWindowLongPtrA(g->w, GWLP_USERDATA, 0); DestroyWindow(g->w); }
    DeleteDC(g->dc); DeleteObject(g->bm); for (int i = 0; i < 4; i++) DeleteObject(g->f[i]);
    free(g); if (!--gui_users) UnregisterClassA("MiniUniverseWindow", self_dll());
}
static bool gui_size(const clap_plugin_t *p, uint32_t *w, uint32_t *h) { GUI; if (!g) return false; *w = (uint32_t)g->W; *h = (uint32_t)g->H; return true; }
static bool gui_adjust(const clap_plugin_t *p, uint32_t *w, uint32_t *h) { (void)p; double s = fmin(*w / (double)GW, *h / (double)GH); s = s < 0.75 ? 0.75 : s > 3 ? 3 : s; *w = (uint32_t)(GW * s + 0.5); *h = (uint32_t)(GH * s + 0.5); return true; }
static bool gui_set(const clap_plugin_t *p, uint32_t w, uint32_t h) { GUI; if (!g) return false; gui_adjust(p, &w, &h); if ((int)w != g->W || (int)h != g->H) surface(g, (int)w, (int)h); if (g->w) SetWindowPos(g->w, NULL, 0, 0, (int)w, (int)h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE); return g->px != NULL; }
static bool gui_scale(const clap_plugin_t *p, double s) { return gui_set(p, (uint32_t)(GW * s + 0.5), (uint32_t)(GH * s + 0.5)); }
static bool gui_can(const clap_plugin_t *p) { (void)p; return true; }
static bool gui_hints(const clap_plugin_t *p, clap_gui_resize_hints_t *h) { (void)p; h->can_resize_horizontally = h->can_resize_vertically = true; h->preserve_aspect_ratio = true; h->aspect_ratio_width = GW; h->aspect_ratio_height = GH; return true; }
static bool gui_parent(const clap_plugin_t *p, const clap_window_t *w) {
    GUI; if (!g || g->w) return false; g->w = CreateWindowExA(0, "MiniUniverseWindow", "Mini Universe", WS_CHILD | WS_CLIPSIBLINGS, 0, 0, g->W, g->H, (HWND)w->win32, NULL, self_dll(), NULL); if (!g->w) return false;
    SetWindowLongPtrA(g->w, GWLP_USERDATA, (LONG_PTR)g); paint(g); return true;
}
static bool gui_transient(const clap_plugin_t *p, const clap_window_t *w) { (void)p; (void)w; return false; }
static void gui_title(const clap_plugin_t *p, const char *t) { (void)p; (void)t; }
static bool gui_show(const clap_plugin_t *p) { GUI; if (!g || !g->w) return false; ShowWindow(g->w, SW_SHOW); SetTimer(g->w, 1, 33, NULL); return true; }
static bool gui_hide(const clap_plugin_t *p) { GUI; if (!g || !g->w) return false; KillTimer(g->w, 1); ShowWindow(g->w, SW_HIDE); return true; }
static const clap_plugin_gui_t ext_gui = { gui_api, gui_pref, gui_create, gui_destroy, gui_scale, gui_size, gui_can, gui_hints, gui_adjust, gui_set, gui_parent, gui_transient, gui_title, gui_show, gui_hide };
