/* SPDX-License-Identifier: MIT
 * Loads the VST3 and the CLAP side by side, gives both the same guitar and compares: every firmware must sound the same in both.
 * Then: saving and loading a song, and the window. Built and run by tools/test_vst3.py */
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <vector>
#include <string>
#include "public.sdk/source/vst/hosting/module.h"
#include "public.sdk/source/vst/hosting/hostclasses.h"
#include "public.sdk/source/vst/hosting/plugprovider.h"
#include "public.sdk/source/vst/hosting/parameterchanges.h"
#include "public.sdk/source/vst/hosting/processdata.h"
#include "public.sdk/source/common/memorystream.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include <clap/clap.h>
using namespace Steinberg; using namespace Steinberg::Vst;
void *moduleHandle = nullptr; /* the SDK asks for it; a program has none */
enum { N = 480, BLOCKS = 200, PARAMS = 9, FW = 8 };
static int bad; static void check(bool ok, const char *w) { printf("%s %s\n", ok ? "ok  " : "FAIL", w); bad += !ok; }
static float guitar(int i) { double t = i / 48000.0, u = fmod(t, 0.5); return (float)(0.3 * exp(-5 * u) * (sin(6.2831853 * 110 * t) + 0.5 * sin(6.2831853 * 220 * t) + 0.3 * sin(6.2831853 * 330 * t))); }
/* ---- a tiny CLAP host ---- */
static const void *h_ext(const clap_host_t *, const char *) { return nullptr; }
static void h_nop(const clap_host_t *) {}
static const clap_host_t HOST = { CLAP_VERSION_INIT, nullptr, "test", "", "", "1", h_ext, h_nop, h_nop, h_nop };
static std::vector<clap_event_param_value_t> evs;
static uint32_t e_size(const clap_input_events_t *) { return (uint32_t)evs.size(); }
static const clap_event_header_t *e_get(const clap_input_events_t *, uint32_t i) { return &evs[i].header; }
static bool e_push(const clap_output_events_t *, const clap_event_header_t *) { return true; }
static std::vector<float> run_clap(const clap_plugin_factory_t *f, const double *v) {
    std::vector<float> o(N * BLOCKS); const clap_plugin_t *p = f->create_plugin(f, &HOST, "io.github.mtyas.mini-universe"); p->init(p); p->activate(p, 48000, 1, N); p->start_processing(p); evs.clear();
    const int order[PARAMS] = { FW, 0, 1, 2, 3, 4, 5, 6, 7 };
    for (int i : order) { clap_event_param_value_t e = { { sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0 }, (clap_id)i, nullptr, -1, -1, -1, -1, v[i] }; evs.push_back(e); }
    std::vector<float> l(N), r(N), a(N), b(N);
    for (int k = 0; k < BLOCKS; k++) {
        for (int i = 0; i < N; i++) l[i] = r[i] = guitar(k * N + i);
        float *in[2] = { l.data(), r.data() }, *out[2] = { a.data(), b.data() }; clap_audio_buffer_t ib = { in, nullptr, 2, 0, 0 }, ob = { out, nullptr, 2, 0, 0 };
        clap_input_events_t ie = { nullptr, e_size, e_get }; clap_output_events_t oe = { nullptr, e_push }; clap_process_t q = { -1, N, nullptr, &ib, &ob, 1, 1, &ie, &oe }; p->process(p, &q); evs.clear();
        for (int i = 0; i < N; i++) o[k * N + i] = a[i];
    }
    p->stop_processing(p); p->deactivate(p); p->destroy(p); return o;
}
static double norm(IEditController *ec, int i, double v) { ParameterInfo f; for (int32 k = 0; k < ec->getParameterCount(); k++) if (ec->getParameterInfo(k, f) == kResultOk && f.id == (ParamID)i) return f.stepCount > 0 ? v / f.stepCount : v; return v; }
static std::vector<float> run_vst(IComponent *c, IEditController *ec, const double *v, bool set) {
    std::vector<float> o(N * BLOCKS); FUnknownPtr<IAudioProcessor> ap(c); ProcessSetup s = { kRealtime, kSample32, N, 48000 }; ap->setupProcessing(s);
    c->activateBus(kAudio, kInput, 0, true); c->activateBus(kAudio, kOutput, 0, true); c->setActive(true); ap->setProcessing(true);
    HostProcessData d; d.prepare(*c, N, kSample32); d.numSamples = N; ParameterChanges none;
    for (int k = 0; k < BLOCKS; k++) {
        ParameterChanges pc; d.inputParameterChanges = &none;
        if (!k && set) { const int order[PARAMS] = { FW, 0, 1, 2, 3, 4, 5, 6, 7 }; for (int i : order) { int32 x; auto *q = pc.addParameterData((ParamID)i, x); q->addPoint(0, norm(ec, i, v[i]), x); } d.inputParameterChanges = &pc; }
        for (int ch = 0; ch < 2; ch++) for (int i = 0; i < N; i++) d.inputs[0].channelBuffers32[ch][i] = guitar(k * N + i);
        ap->process(d); for (int i = 0; i < N; i++) o[k * N + i] = d.outputs[0].channelBuffers32[0][i];
    }
    ap->setProcessing(false); c->setActive(false); return o;
}
static double diff(const std::vector<float> &a, const std::vector<float> &b) { double e = 0, s = 0; for (size_t i = 0; i < a.size(); i++) { e += (a[i] - b[i]) * (a[i] - b[i]); s += b[i] * b[i]; } return s > 0 ? sqrt(e / s) : 9; }
struct Frame : IPlugFrame { tresult PLUGIN_API resizeView(IPlugView *, ViewRect *) override { return kResultOk; } tresult PLUGIN_API queryInterface(const TUID, void **o) override { *o = nullptr; return kNoInterface; } uint32 PLUGIN_API addRef() override { return 1; } uint32 PLUGIN_API release() override { return 1; } };
int main(int ac, char **av) {
    if (ac < 4) return 2;
    int firmwares = atoi(av[3]); std::string err; HostApplication app; PluginContextFactory::instance().setPluginContext(&app);
    auto mod = VST3::Hosting::Module::create(av[1], err); if (!mod) { printf("FAIL load: %s\n", err.c_str()); return 1; }
    HMODULE cl = LoadLibraryA(av[2]); auto *en = (const clap_plugin_entry_t *)(void *)GetProcAddress(cl, "clap_entry"); en->init(av[2]); auto *cf = (const clap_plugin_factory_t *)en->get_factory(CLAP_PLUGIN_FACTORY_ID);
    auto fac = mod->getFactory(); char t[200];
    for (auto &ci : fac.classInfos()) if (ci.category() == kVstAudioEffectClass) {
        printf("%s | %s | %s | %s\n", ci.name().c_str(), ci.vendor().c_str(), ci.version().c_str(), ci.subCategoriesString().c_str());
        double last[PARAMS] = {};
        IPtr<PlugProvider> pp = owned(new PlugProvider(fac, ci, true)); pp->initialize(); IPtr<IComponent> c = pp->getComponentPtr(); IPtr<IEditController> ec = pp->getControllerPtr(); check(c && ec, "created"); if (!c || !ec) return 1;
        check(ec->getParameterCount() >= PARAMS, "all knobs are there");
        bool d = true; for (int i = 0; i < PARAMS; i++) d &= fabs(ec->getParamNormalized(i) - (i >= 2 && i < 7 ? 0.5 : 0)) < 1e-9; check(d, "a new one starts with the first firmware, knobs at noon, nothing held");
        for (int fw = 0; fw < firmwares; fw++) { double worst = 0; for (int e = 0; e < 9; e += 4) {
            double v[PARAMS] = { (double)e, 0, .4, .6, .5, .7, .3, 0, (double)fw };
            IPtr<PlugProvider> q = owned(new PlugProvider(fac, ci, true)); q->initialize(); auto qc = q->getComponentPtr(); auto qe = q->getControllerPtr();
            auto a = run_vst(qc, qe, v, true), b = run_clap(cf, v); worst = fmax(worst, diff(a, b)); for (int i = 0; i < PARAMS; i++) last[i] = v[i];
            if (fw == firmwares - 1 && e == 8) { /* a song saved and opened again */
                MemoryStream st; check(qc->getState(&st) == kResultOk, "saves"); st.seek(0, IBStream::kIBSeekSet, nullptr); check(c->setState(&st) == kResultOk, "loads"); st.seek(0, IBStream::kIBSeekSet, nullptr); ec->setComponentState(&st);
                auto r = run_vst(c, ec, last, false); snprintf(t, sizeof t, "a loaded song sounds the same (difference %.2g)", diff(r, b)); check(diff(r, b) < 1e-3, t); check(fabs(ec->getParamNormalized(FW) - 1) < 1e-9, "the firmware is remembered"); } }
            snprintf(t, sizeof t, "firmware %d sounds as in the CLAP (difference %.2g)", fw, worst); check(worst < 1e-3, t); }
        IPtr<IPlugView> view = owned(ec->createView(ViewType::kEditor)); check(view != nullptr, "has a window");
        if (view) {
            Frame fr; view->setFrame(&fr); ViewRect r; view->getSize(&r); HWND w = CreateWindowA("STATIC", "", WS_POPUP, 0, 0, r.getWidth(), r.getHeight(), nullptr, nullptr, GetModuleHandle(nullptr), nullptr);
            check(view->isPlatformTypeSupported(kPlatformTypeHWND) == kResultTrue && view->attached(w, kPlatformTypeHWND) == kResultOk, "the window opens"); MSG m; for (int i = 0; i < 30; i++) { while (PeekMessage(&m, nullptr, 0, 0, PM_REMOVE)) DispatchMessage(&m); Sleep(10); }
            snprintf(t, sizeof t, "it is drawn inside the host's window, %d x %d", (int)r.getWidth(), (int)r.getHeight()); check(GetWindow(w, GW_CHILD) != nullptr && r.getWidth() > 400, t); view->removed(); view->setFrame(nullptr); DestroyWindow(w); }
    }
    PluginContextFactory::instance().setPluginContext(nullptr); printf("%d failures\n", bad); fflush(stdout); return bad != 0;
}
