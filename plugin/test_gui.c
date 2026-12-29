/* SPDX-License-Identifier: MIT
 * Opens the plugin's window as a host would, plays through it, clicks and drags, and saves pictures: test_gui.exe plugin.clap folder */
#include <clap/clap.h>
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
static int fails, outs, begins, ends; static double last[16];
#define CHECK(c, ...) do { int ok_ = (c); printf("%s ", ok_ ? "ok  " : "FAIL"); printf(__VA_ARGS__); puts(""); if (!ok_) fails++; } while (0)
static void rescan(const clap_host_t *h, clap_param_rescan_flags f) { (void)h; (void)f; } static void clr(const clap_host_t *h, clap_id i, clap_param_clear_flags f) { (void)h; (void)i; (void)f; } static void rf(const clap_host_t *h) { (void)h; }
static const clap_host_params_t hp = { rescan, clr, rf }; static const void *ext(const clap_host_t *h, const char *id) { (void)h; return strcmp(id, CLAP_EXT_PARAMS) ? NULL : &hp; }
static const clap_host_t host = { CLAP_VERSION_INIT, NULL, "test", "", "", "1", ext, rf, rf, rf };
static uint32_t esz(const clap_input_events_t *l) { (void)l; return 0; } static const clap_event_header_t *eget(const clap_input_events_t *l, uint32_t i) { (void)l; (void)i; return NULL; }
static bool epush(const clap_output_events_t *l, const clap_event_header_t *e) { (void)l; if (e->type == CLAP_EVENT_PARAM_VALUE) { const clap_event_param_value_t *v = (const void *)e; last[v->param_id] = v->value; outs++; } if (e->type == CLAP_EVENT_PARAM_GESTURE_BEGIN) begins++; if (e->type == CLAP_EVENT_PARAM_GESTURE_END) ends++; return true; }
static const clap_input_events_t ie = { NULL, esz, eget }; static const clap_output_events_t oe = { NULL, epush }; static double ph; static int clock_;
static void play(const clap_plugin_t *p, int blocks) { /* plucked chord, over and over, while the window lives */
    static float x[1470], l[1470], r[1470]; for (int b = 0; b < blocks; b++) {
        for (int i = 0; i < 1470; i++, clock_++) { double t = (clock_ % 24000) / 44100.0, s = 0; const double f[4] = { 110, 164.8, 220, 277.2 }; for (int k = 0; k < 4; k++) for (int h = 1; h < 7; h++) s += sin(6.283185307 * f[k] * h * t) / h * exp(-t * (2 + h)); x[i] = (float)(0.08 * s); } (void)ph;
        float *in[2] = { x, x }, *out[2] = { l, r }; clap_audio_buffer_t ib = { in, NULL, 2, 0, 0 }, ob = { out, NULL, 2, 0, 0 }; clap_process_t q = { 0, 1470, NULL, &ib, &ob, 1, 1, &ie, &oe }; p->process(p, &q);
        MSG m; while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) { TranslateMessage(&m); DispatchMessageA(&m); }
        HWND c = FindWindowExA(GetActiveWindow(), NULL, "MiniUniverseWindow", NULL); (void)c;
    }
}
static void save(HWND c, const char *dir, const char *name) {
    RECT r; GetClientRect(c, &r); HDC d = GetDC(NULL), md = CreateCompatibleDC(d); BITMAPINFO bi = { 0 }; bi.bmiHeader.biSize = 40; bi.bmiHeader.biWidth = r.right; bi.bmiHeader.biHeight = -r.bottom; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32; void *px; HBITMAP b = CreateDIBSection(d, &bi, 0, &px, NULL, 0); SelectObject(md, b); PrintWindow(c, md, 1 /* client only */);
    char f[512]; snprintf(f, sizeof f, "%s/%s.bmp", dir, name); FILE *o = fopen(f, "wb"); BITMAPFILEHEADER h = { 0x4D42, (DWORD)(54 + r.right * r.bottom * 4), 0, 0, 54 }; if (o) { fwrite(&h, 14, 1, o); fwrite(&bi.bmiHeader, 40, 1, o); fwrite(px, 4, (size_t)(r.right * r.bottom), o); fclose(o); } DeleteDC(md); DeleteObject(b); ReleaseDC(NULL, d);
}
static void click(HWND c, int x, int y) { SendMessageA(c, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM(x, y)); SendMessageA(c, WM_LBUTTONUP, 0, MAKELPARAM(x, y)); }
static void frames(HWND c, const clap_plugin_t *a, int n) { for (int i = 0; i < n; i++) { play(a, 1); SendMessageA(c, WM_TIMER, 1, 0); } }
int main(int n, char **v) {
    if (n < 3) return 2; HMODULE l = LoadLibraryA(v[1]); const clap_plugin_entry_t *e = l ? (const clap_plugin_entry_t *)(void *)GetProcAddress(l, "clap_entry") : NULL; if (!e || !e->init(v[1])) return 1;
    const clap_plugin_factory_t *f = e->get_factory(CLAP_PLUGIN_FACTORY_ID); const clap_plugin_t *a = f->create_plugin(f, &host, f->get_plugin_descriptor(f, 0)->id); a->init(a); a->activate(a, 44100, 1, 4096); a->start_processing(a);
    const clap_plugin_gui_t *g = a->get_extension(a, CLAP_EXT_GUI); const clap_plugin_params_t *pa = a->get_extension(a, CLAP_EXT_PARAMS); CHECK(g && g->is_api_supported(a, CLAP_WINDOW_API_WIN32, false), "has a window");
    HWND top = CreateWindowExA(WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW, "STATIC", "gui test", WS_POPUP | WS_CLIPCHILDREN, -3000, -3000, 900, 560, NULL, NULL, NULL, NULL); /* off the screen, takes no focus */
    ShowWindow(top, SW_SHOWNOACTIVATE); CHECK(g->create(a, CLAP_WINDOW_API_WIN32, false), "created"); clap_window_t w = { .api = CLAP_WINDOW_API_WIN32 }; w.win32 = top; CHECK(g->set_parent(a, &w) && g->show(a), "shown"); HWND c = GetWindow(top, GW_CHILD);
    static const int fxs[6] = { 1, 2, 4, 5, 0, 4 }; double q;
    for (int i = 0; i < 6; i++) { click(c, 232 + 107 * i + 50, 26); click(c, 60 + 95 * fxs[i], 284); frames(c, a, 75); pa->get_value(a, 8, &q); double fx; pa->get_value(a, 0, &fx); CHECK(q == i && fx == fxs[i], "clicks choose firmware %d, position %d", i, fxs[i]); char s[8]; snprintf(s, 8, "fw%d", i); save(c, v[2], s); }
    double was; pa->get_value(a, 2, &was); outs = begins = ends = 0; SendMessageA(c, WM_LBUTTONDOWN, 1, MAKELPARAM(116, 416)); for (int y = 416; y > 366; y -= 5) { SendMessageA(c, WM_MOUSEMOVE, 1, MAKELPARAM(116, y)); play(a, 1); } SendMessageA(c, WM_LBUTTONUP, 0, MAKELPARAM(116, 371)); play(a, 1); pa->get_value(a, 2, &q);
    CHECK(fabs(q - was - 0.225) < 0.01 && last[2] == q && begins == 1 && ends == 1, "drag turns the first knob %.2f -> %.2f; the host heard %d values between one touch and one release", was, q, outs);
    SendMessageA(c, WM_LBUTTONDBLCLK, 1, MAKELPARAM(116, 416)); play(a, 1); pa->get_value(a, 2, &q); CHECK(q == 0.5, "double click: back to noon"); click(c, 70, 516); play(a, 1); pa->get_value(a, 1, &q); CHECK(q == 1, "bypass button"); frames(c, a, 5); save(c, v[2], "bypass"); click(c, 70, 516); play(a, 1);
    uint32_t W = 1400, H = 2000; g->adjust_size(a, &W, &H); CHECK(W == 1400 && H == 859, "keeps its shape: %u x %u", W, H); g->set_size(a, W, H); click(c, (int)(282 * 1.591), 40); frames(c, a, 30); save(c, v[2], "large");
    LARGE_INTEGER t0, t1, fr; QueryPerformanceFrequency(&fr); for (int i = 0; i < 6; i++) { g->set_size(a, 880, 540); click(c, 232 + 107 * i + 50, 26); frames(c, a, 10); QueryPerformanceCounter(&t0); for (int k = 0; k < 20; k++) SendMessageA(c, WM_TIMER, 1, 0); QueryPerformanceCounter(&t1); double ms = (double)(t1.QuadPart - t0.QuadPart) * 1000 / (double)fr.QuadPart / 20; CHECK(ms < 16, "picture %d takes %.1f ms of every 33", i, ms); }
    for (int i = 0; i < 20; i++) { g->destroy(a); if (!g->create(a, CLAP_WINDOW_API_WIN32, false) || !g->set_parent(a, &w) || !g->show(a)) fails++; } play(a, 2); CHECK(GetWindow(top, GW_CHILD) != NULL, "opened and closed 20 times"); a->stop_processing(a); a->deactivate(a); a->destroy(a); CHECK(GetWindow(top, GW_CHILD) == NULL, "gone with the plugin"); printf("%d failures\n", fails); return fails;
}
