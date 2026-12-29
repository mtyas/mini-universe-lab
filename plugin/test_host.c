/* Small CLAP host that puts the built plugin through its paces */
#include <clap/clap.h>
#include <windows.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static int cb, resc, fails;
#define CHECK(c, ...) do { int ok_ = (c); printf("%s ", ok_ ? "ok  " : "FAIL"); printf(__VA_ARGS__); puts(""); if (!ok_) fails++; } while (0)
static void rescan(const clap_host_t *h, clap_param_rescan_flags f) { (void)h; (void)f; resc++; }
static void clr(const clap_host_t *h, clap_id i, clap_param_clear_flags f) { (void)h; (void)i; (void)f; }
static void rf(const clap_host_t *h) { (void)h; }
static const clap_host_params_t hp = { rescan, clr, rf };
static const void *ext(const clap_host_t *h, const char *id) { (void)h; return strcmp(id, CLAP_EXT_PARAMS) ? NULL : &hp; }
static void rcb(const clap_host_t *h) { (void)h; cb++; }
static const clap_host_t host = { CLAP_VERSION_INIT, NULL, "test", "", "", "1", ext, rf, rf, rcb };
static clap_event_param_value_t ev[16]; static uint32_t nev;
static uint32_t esz(const clap_input_events_t *l) { (void)l; return nev; }
static const clap_event_header_t *eget(const clap_input_events_t *l, uint32_t i) { (void)l; return &ev[i].header; }
static bool epush(const clap_output_events_t *l, const clap_event_header_t *e) { (void)l; (void)e; return true; }
static const clap_input_events_t ie = { NULL, esz, eget }; static const clap_output_events_t oe = { NULL, epush };
static void set(clap_id id, double v, uint32_t t) { clap_event_param_value_t *e = &ev[nev++]; memset(e, 0, sizeof *e); e->header = (clap_event_header_t){ sizeof *e, t, 0, CLAP_EVENT_PARAM_VALUE, 0 }; e->param_id = id; e->note_id = e->port_index = e->channel = e->key = -1; e->value = v; }
static void run(const clap_plugin_t *p, const float *x, float *y, int n, int block) {
    static float r[1 << 20], ol[1 << 20];
    for (int i = 0; i < n; i += block) {
        int c = n - i < block ? n - i : block; float *in[2] = { (float *)x + i, (float *)x + i }, *out[2] = { ol, r };
        clap_audio_buffer_t ib = { in, NULL, 2, 0, 0 }, ob = { out, NULL, 2, 0, 0 };
        clap_process_t q = { i, (uint32_t)c, NULL, &ib, &ob, 1, 1, &ie, &oe };
        p->process(p, &q); nev = 0; memcpy(y + i, ol, (size_t)c * 4); if (memcmp(ol, r, (size_t)c * 4)) fails++;
    }
}
static char blob[4096]; static size_t bn, br;
static int64_t wr(const clap_ostream_t *s, const void *b, uint64_t n) { (void)s; if (n > 7) n = 7; memcpy(blob + bn, b, n); bn += n; return (int64_t)n; }
static int64_t rd(const clap_istream_t *s, void *b, uint64_t n) { (void)s; if (n > 5) n = 5; if (n > bn - br) n = bn - br; memcpy(b, blob + br, n); br += n; return (int64_t)n; }
int main(int c, char **v) {
    HMODULE l = LoadLibraryA(v[c - 1]); if (!l) { printf("cannot load, error %lu\n", GetLastError()); return 1; }
    const clap_plugin_entry_t *e = (const clap_plugin_entry_t *)(void *)GetProcAddress(l, "clap_entry"); if (!e || !e->init(v[1])) return 1;
    const clap_plugin_factory_t *f = e->get_factory(CLAP_PLUGIN_FACTORY_ID); const clap_plugin_descriptor_t *d = f->get_plugin_descriptor(f, 0);
    const clap_plugin_t *a = f->create_plugin(f, &host, d->id), *b = f->create_plugin(f, &host, d->id);
    CHECK(a && b && a->init(a) && b->init(b), "two copies of \"%s\" created", d->name);
    const clap_plugin_params_t *pa = a->get_extension(a, CLAP_EXT_PARAMS); const clap_plugin_state_t *st = a->get_extension(a, CLAP_EXT_STATE); const clap_plugin_latency_t *la = a->get_extension(a, CLAP_EXT_LATENCY);
    enum { N = 1 << 18 }; float *x = calloc(N, 4), *y = calloc(N, 4), *z = calloc(N, 4), *w = calloc(N, 4);
    double rates[4] = { 44100, 48000, 88200, 96000 };
    for (int r = 0; r < 4; r++) {
        a->activate(a, rates[r], 1, 4096); a->start_processing(a);
        for (int i = 0; i < N; i++) x[i] = (float)(0.3 * sin(2 * 3.14159265358979 * 1000 * i / rates[r]));
        set(3, 0, 0); run(a, x, y, N, 512); int lat = (int)la->get(a); double er = 0, s = 0, cs = 0, cc = 0, om = 2 * 3.14159265358979 * 1000 / rates[r]; int A = N / 2, M = A / 441 * 441;
        /* Mix = 0 must be the dry sine: fit it, then check gain, delay against the reported latency, and what is left over */
        for (int i = A; i < A + M; i++) { cs += y[i] * sin(om * (i - lat)); cc += y[i] * cos(om * (i - lat)); }
        double p1 = 2 * cs / M, p2 = 2 * cc / M, off = -atan2(p2, p1) / om, gain = 20 * log10(hypot(p1, p2) / 0.3);
        for (int i = A; i < A + M; i++) { double q = y[i] - p1 * sin(om * (i - lat)) - p2 * cos(om * (i - lat)); er += q * q; s += y[i] * y[i]; }
        double res = 10 * log10(er / s + 1e-20);
        CHECK(res < -80 && fabs(off) <= 0.51 && fabs(gain) < 0.05, "%.0f Hz: dry path residue %.0f dB, gain %+.3f dB, latency %d (true delay %+.2f samples off)", rates[r], res, gain, lat, off);
        a->stop_processing(a); a->deactivate(a);
    }
    { const clap_plugin_t *c = f->create_plugin(f, &host, f->get_plugin_descriptor(f, 0)->id); int ok = c && c->init(c); double q; for (int i = 0; ok && i < 9; i++) { pa->get_value(c, (clap_id)i, &q); clap_param_info_t pi; pa->get_info(c, (uint32_t)i, &pi); if (q != (i >= 2 && i < 7 ? 0.5 : 0) || q != pi.default_value) ok = 0; } CHECK(ok, "a new one starts with the first firmware, knobs at noon, nothing held"); c->destroy(c); }
    srand(1); for (int i = 0; i < N; i++) x[i] = i < N / 2 ? 0.4f * ((float)rand() / RAND_MAX - 0.5f) : 0;
    a->activate(a, 48000, 1, 4096); b->activate(b, 48000, 1, 4096);
    for (int m = 0; m < 9; m++) {
        set(0, m, 0); set(3, 0.5, 0); run(a, x, y, N, 480); double pk = 0, en = 0; int bad = 0;
        for (int i = 0; i < N; i++) { if (!isfinite(y[i])) bad = 1; pk = fmax(pk, fabs(y[i])); en += y[i] * y[i]; }
        a->on_main_thread(a); char t[7][64], nm[5][64]; clap_param_info_t pi;
        for (int i = 0; i < 7; i++) { double q; pa->get_value(a, (clap_id)i, &q); pa->value_to_text(a, (clap_id)i, q, t[i], 64); double back; if (!pa->text_to_value(a, (clap_id)i, t[i], &back)) bad = 1; }
        for (int i = 0; i < 5; i++) { pa->get_info(a, (uint32_t)i + 2, &pi); strcpy(nm[i], pi.name); }
        CHECK(!bad && pk < 1.1 && en > 1, "%-13s peak %.2f | %s %s, %s %s, %s %s, %s %s, %s %s", t[0], pk, nm[0], t[2], nm[1], t[3], nm[2], t[4], nm[3], t[5], nm[4], t[6]);
    }
    CHECK(cb >= 8 && resc >= 8, "knob names refresh when the effect changes (%d)", resc);
    { const int fx[4] = { 4, 6, 7, 8 }, nz[4] = { 8, 8, 7, 8 }, kn[4] = { 6, 6, 6, 6 };
      for (int q = 0; q < 4; q++) for (int z = 0; z < nz[q]; z++) {
        for (int i = 2; i < 7; i++) set((clap_id)i, 0.5, 0);
        set(0, fx[q], 0); set((clap_id)kn[q], (z + 0.5) / nz[q], 0); run(a, x, y, N, 512); a->on_main_thread(a);
        double pk = 0, en = 0, v4; int bad = 0; for (int i = 0; i < N; i++) { if (!isfinite(y[i])) bad = 1; pk = fmax(pk, fabs(y[i])); en += y[i] * y[i]; }
        char t[64], n5[64]; clap_param_info_t pi; pa->get_info(a, 5, &pi); pa->value_to_text(a, (clap_id)kn[q], (z + 0.5) / nz[q], t, 64);
        pa->get_value(a, 5, &v4); pa->value_to_text(a, 5, v4, n5, 64);
        CHECK(!bad && pk < 1.1 && en > 1 && pi.name[0], "  type %-18s peak %.2f, knob 4: %s %s", t, pk, pi.name, n5);
      }
      for (int i = 2; i < 7; i++) set((clap_id)i, 0.5, 0); }
    /* copy B must sound the same whether or not copy A is running beside it */
    a->reset(a); b->reset(b); set(0, 4, 0); run(b, x, y, N, 256); b->reset(b); set(0, 1, 0); run(a, x, w, 256, 256);
    for (int i = 0; i < N; i += 256) { run(a, x + i, w + i, 256, 256); run(b, x + i, z + i, 256, 256); }
    double df = 0; for (int i = 48000; i < N; i++) df = fmax(df, fabs(y[i] - z[i])); 
    set(0, 4, 0); b->reset(b); run(b, x, y, N, 256); b->reset(b); run(b, x, w, N, 77); double d2 = 0, d3 = 0;
    for (int i = 0; i < N; i++) { d2 = fmax(d2, fabs(y[i] - w[i])); d3 = fmax(d3, fabs(y[i] - z[i])); }
    CHECK(d3 < 1e-6, "copies do not disturb each other (diff %.1e)", d3); CHECK(d2 < 1e-6, "same sound at any buffer size (diff %.1e)", d2); (void)df;
    set(4, 0.123, 0); set(1, 1, 0); run(a, x, y, 64, 64); clap_ostream_t os = { NULL, wr }; clap_istream_t is = { NULL, rd }; double q1, q2; bool s1 = st->save(a, &os), s2 = st->load(b, &is);
    pa->get_value(a, 4, &q1); pa->get_value(b, 4, &q2); CHECK(s1 && s2 && q1 == q2 && q1 == 0.123, "settings save and reload");
    for (int f = 0; f < 6; f++) { /* the other firmwares: different sound, names that follow, settings that come back */
        static float in[64000], o1[64000]; clap_param_info_t pi; char t[64]; double pk = 0, q3 = 0; cb = 0;
        set(8, f, 0); set(0, 0, 0); for (int i = 0; i < 64000; i++) in[i] = 0.2f * (float)(sin(i * 0.0288) + 0.5 * sin(i * 0.0576)) * (float)exp(-(i % 24000) / 9000.0); run(a, in, o1, 64000, 64); a->on_main_thread(a);
        for (int i = 0; i < 64000; i++) { if (!(o1[i] == o1[i])) pk = 99; if (fabs(o1[i]) > pk) pk = fabs(o1[i]); }
        pa->get_info(a, 2, &pi); pa->value_to_text(a, 0, 0, t, sizeof t); bn = br = 0; st->save(a, &os); st->load(b, &is); pa->get_value(b, 8, &q3);
        CHECK(pk > 0.02 && pk <= 1.0 && q3 == f, "firmware %d: %s, first knob %s, peak %.2f, saved and reloaded", f, t, pi.name, pk);
    }
    a->deactivate(a); b->deactivate(b); a->destroy(a); b->destroy(b); e->deinit(); printf("%d failures\n", fails); return fails != 0;
}
