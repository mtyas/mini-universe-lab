/* Mini Universe as a CLAP effect: the pedal's engine behind an effect selector, five knobs and a footswitch.
 * The engine is mono at 44.1 kHz like the pedal, so the wrapper sums the input and converts the sample rate. */
#include <clap/clap.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "../dsp/mu_core.h"
#include "../dsp/mu_engine.h"

enum { P_EFFECT, P_BYPASS, P_KNOB, P_HOLD = P_KNOB + 5, P_FW, P_COUNT }; /* P_HOLD = keeping the footswitch down */
static const char *const FXN[9] = { "Plate", "Hall", "Room", "Spring", "Nebula", "Wow & Flutter", "Drive", "Delay", "Modulation" };
static const char *const KN[9][5] = {
    { "Decay", "Mix", "Pre-delay", "Tone", "Movement" }, { "Decay", "Mix", "Pre-delay", "Tone", "Movement" },
    { "Decay", "Mix", "Distance", "Tone", "Size" },      { "Decay", "Mix", "Tension", "Tone", "Drip" },
    { "Sustain", "Mix", "Motion", "Colour", "World" },   { "Wow", "Tape Drive", "Flutter", "Tone", "Random" },
    { "Drive", "Blend", "Level", "Tone", "Type" },       { "Repeats", "Mix", "Time", "", "Type" },
    { "Depth", "Mix", "Rate", "", "Type" } };
/* knobs that select a mode, and the fourth knob's name for each mode of Delay and Modulation */
static const char *const T_NEB[8] = { "Strings", "Organ", "Stars", "Rewind", "Abyss", "Wormhole", "Shatter", "Aurora" };
static const char *const T_DRV[8] = { "Tape", "Tube", "Overdrive", "Transistor", "Distortion", "Fuzz", "Octave fuzz", "Wavefolder" };
static const char *const T_DLY[7] = { "Digital", "Tape", "BBD", "Modulated", "Multitap", "Reverse", "Ambient" };
static const char *const T_MOD[8] = { "Chorus", "Ensemble", "Flanger", "Phaser", "Vibrato", "Tremolo", "Rotary", "Ring mod" };
static const char *const T_PAT[5] = { "Even", "Dotted", "Gallop", "Golden", "Swell" };
static const char *const K_DLY[7] = { "Tone", "Age", "Grit", "Movement", "Pattern", "Tone", "Smear" };
static const char *const K_MOD[8] = { "Feedback", "Shimmer", "Feedback", "Feedback", "Drift", "Shape", "Horn Drive", "Tone" };
/* the other firmwares: names of the effects, their knobs and the choices on the last knob */
#define FIRMWARES 6
static const char *const FWN[FIRMWARES] = { "Mini Universe Lab", "Masquerade", "Night Shift", "Furnace", "Terrarium", "Matter" };
static const char *const FX2[5][9] = { { "Organ", "Tape Keys", "String Machine", "Electric Keys", "Bells & Bars", "Lead Synth", "Bass Synth", "Arpeggiator", "Cosmos" }, { "Rock", "Funk", "Jazz", "Hip-hop", "House", "Electro", "Latin", "Dub", "Dream" }, { "Velvet Tube", "Tape", "Iron", "Edge", "Stack", "Starved Fuzz", "Octave", "Origami", "Wreck" }, { "Garden", "Canon", "Flock", "Tides", "Hive", "Fossil", "Roots", "Weather", "Seance" }, { "Sitar", "Open Piano", "Bowed Metal", "Glass", "Gong", "Water Pipes", "Skin", "Ice", "Wind Harp" } };
static const char *const KN2[5][9][5] = { {
    { "Drive", "Mix", "Rotor", "Tone", "Organ" }, { "Swell", "Mix", "Wobble", "Tone", "Tape" }, { "Swell", "Mix", "Motion", "Filter", "Sound" }, { "Ring", "Mix", "Tremolo", "Tone", "Keys" }, { "Ring", "Mix", "Tremolo", "Tone", "Bell" },
    { "Glide", "Mix", "Vibrato", "Filter", "Sound" }, { "Length", "Mix", "Growl", "Filter", "Sound" }, { "Length", "Mix", "Speed", "Filter", "Pattern" }, { "Sustain", "Mix", "Sparks", "Colour", "Scene" } }, {
    { "Energy", "Mix", "Tempo", "Band", "Groove" }, { "Energy", "Mix", "Tempo", "Band", "Groove" }, { "Energy", "Mix", "Tempo", "Band", "Groove" }, { "Energy", "Mix", "Tempo", "Band", "Groove" }, { "Energy", "Mix", "Tempo", "Band", "Groove" },
    { "Energy", "Mix", "Tempo", "Band", "Groove" }, { "Energy", "Mix", "Tempo", "Band", "Groove" }, { "Energy", "Mix", "Tempo", "Band", "Groove" }, { "Energy", "Mix", "Tempo", "Band", "Groove" } }, {
    { "Drive", "Gate", "Level", "Tone", "Bias" }, { "Drive", "Gate", "Level", "Tone", "Tape age" }, { "Drive", "Gate", "Level", "Tone", "Core size" }, { "Drive", "Gate", "Level", "Tone", "Diode" }, { "Drive", "Gate", "Level", "Tone", "Cabinet" }, { "Drive", "Gate", "Level", "Tone", "Battery" }, { "Drive", "Gate", "Level", "Tone", "Below / above" }, { "Drive", "Gate", "Level", "Tone", "Movement" }, { "Drive", "Gate", "Level", "Tone", "Damage" } }, {
    { "Life", "Mix", "Mutation", "Colour", "Intervals" }, { "Life", "Mix", "Mutation", "Colour", "Intervals" }, { "Life", "Mix", "Mutation", "Colour", "Intervals" }, { "Life", "Mix", "Mutation", "Colour", "Intervals" }, { "Life", "Mix", "Stutter", "Colour", "Intervals" }, { "Life", "Mix", "Decay", "Colour", "Intervals" }, { "Life", "Mix", "Wandering", "Colour", "Intervals" }, { "Life", "Mix", "Storm", "Colour", "Intervals" }, { "Life", "Mix", "Mutation", "Colour", "Intervals" } }, {
    { "Ring", "Mix", "Buzz", "Colour", "Instrument" }, { "Ring", "Mix", "Force", "Colour", "Piano" }, { "Ring", "Mix", "Bow", "Colour", "Metal" }, { "Ring", "Mix", "Rub", "Colour", "Glass" }, { "Ring", "Mix", "Force", "Colour", "Gong" }, { "Ring", "Mix", "Breath", "Colour", "Pipes" }, { "Ring", "Mix", "Tension", "Colour", "Drum" }, { "Ring", "Mix", "Stretch", "Colour", "Ice" }, { "Ring", "Mix", "Wind", "Colour", "Harp" } } };
static const char *const Z4[4] = { "Same notes", "Octaves", "Fifths", "Five-note scale" };
static const char *const Z5[9][4] = { { "Sitar", "Tanpura", "Sarangi", "Twelve-string" }, { "Grand", "Honky-tonk", "Dulcimer", "Cathedral" }, { "Vibraphone", "Singing saw", "Cymbal", "Waterphone" }, { "Armonica", "Wine glasses", "Bottles", "Crystal" }, { "Tam-tam", "Singing bowl", "Thunder sheet", "Church bells" }, { "Pan pipes", "Drain", "Bamboo", "Flooded" }, { "Tabla", "Talking drum", "Frame drum", "Water drum" }, { "Lake", "Cables", "Slinky", "Glacier" }, { "Breeze", "Storm", "Wires", "Cavern" } };
static const char *const ZN2[2][9][8] = { {
    { "Jazz", "Full", "Soul", "Combo", "Pipe flutes", "Cathedral", "Harmonium", "Percussive" }, { "Strings", "Flute", "Choir", "Cellos", "Brass", "Oboe", "High choir", "Strings & flute" }, { "String machine", "Warm pad", "Pulse pad", "Slow sweep", "Brass pad", "Glass", "Voices", "Dark" },
    { "Tine piano", "Reed piano", "FM piano", "Clav", "Harpsichord", "Felt", "Toy piano", "Sub keys" }, { "Vibraphone", "Marimba", "Kalimba", "Music box", "Tubular bells", "Gamelan", "Glass", "Steel drum" }, { "Saw lead", "Super saw", "Square", "Acid", "Theremin", "Talker", "FM lead", "Trumpet" },
    { "Round", "Sub", "Reese", "Acid", "FM", "Upright", "Pick", "Fat square" }, { "Up", "Up & down", "Marimba weave", "FM valley", "Rhythm chords", "Music box fall", "Acid jumps", "Tine cascade" }, { "Warm orbit", "String nebula", "Choir of stars", "Ice", "Deep space", "Solar wind", "Pipes adrift", "Horizon" } }, {
    { "Straight", "Driving", "Ballad", "Punk" }, { "Tight", "Syncopated", "Sixteenths", "Heavy" }, { "Swing", "Slow walk", "Up", "Two in the bar" }, { "Boom bap", "Laid back", "Bounce", "Half time" }, { "House", "Techno", "Deep", "Broken" }, { "Classic", "Machine", "Slow bass", "Bossa box" }, { "Samba", "Clave", "Afrobeat", "Caravan" }, { "One drop", "Stepper", "Four square", "Empty" }, { "Pulse", "Tide", "Constellation", "Rain" } } };
static int zone(double v, int n) { int z = (int)((float)v * (float)n); return z >= n ? n - 1 : z; } /* same rounding as the engine */

/* ---------- windowed-sinc sample-rate converter ---------- */
#define TAPS 96
#define PHASES 256
#define RS_MAX 64                   /* most samples one sample can turn into */
typedef struct { double step, pos; int w; float h[TAPS * 2]; float t[PHASES + 1][TAPS]; } Rs;
static double bessel(double x) { double s = 1, t = 1; for (int k = 1; k < 40; k++) { t *= x / (2 * k); s += t * t; } return s; }
static void rs_init(Rs *r, double from, double to) {
    memset(r, 0, sizeof *r); r->step = from / to;
    double fc = 0.455 * (to < from ? to / from : 1.0);
    for (int p = 0; p <= PHASES; p++) {
        double sum = 0, v[TAPS];
        for (int k = 0; k < TAPS; k++) {
            double x = TAPS / 2 - k - (double)p / PHASES, u = x / (TAPS / 2.0), a = 2 * M_PI * fc * x;
            v[k] = (fabs(u) >= 1 ? 0 : bessel(7.5 * sqrt(1 - u * u))) * (fabs(a) < 1e-9 ? 1 : sin(a) / a); sum += v[k];
        }
        for (int k = 0; k < TAPS; k++) r->t[p][k] = (float)(v[k] / sum);
    }
}
static int rs_push(Rs *r, float x, float *out) { /* returns how many samples came out */
    if (--r->w < 0) r->w = TAPS - 1;
    r->h[r->w] = r->h[r->w + TAPS] = x;
    int n = 0; const float *h = r->h + r->w;
    while (r->pos < 1) {
        double f = r->pos * PHASES; int p = (int)f; float g = (float)(f - p), a = 0, b = 0;
        for (int k = 0; k < TAPS; k++) { a += h[k] * r->t[p][k]; b += h[k] * r->t[p + 1][k]; }
        out[n++] = a + g * (b - a); r->pos += r->step;
    }
    r->pos -= 1; return n;
}

typedef struct {
    clap_plugin_t plugin; const clap_host_t *host; const clap_host_params_t *hp;
    double v[P_COUNT]; int shown; char *mem; double rate; int resample;
    Rs *in, *out; float fifo[256]; int fr, fw;
    float scope[4096]; volatile uint32_t sw;                                    /* what was just heard, for the picture */
    struct { int kind; clap_id id; double v; } edit[256]; volatile uint32_t ew, er; /* from the window to the sound: 0 touch, 1 value, 2 let go */
    void *gui;
} Mu;
#define SELF Mu *m = (Mu *)p->plugin_data

static void bind(Mu *m) { mu_inst = m->mem; }
static void push_param(Mu *m, int id) {
    if (id == P_EFFECT) mu_mode((int)(m->v[id] + 0.5)); else if (id == P_BYPASS) mu_on(m->v[id] < 0.5); else if (id == P_HOLD) mu_hold(m->v[id] >= 0.5); else mu_knob(id - P_KNOB, (float)m->v[id]);
}
static int fw_of(const Mu *m) { return (int)(m->v[P_FW] + 0.5); }
static int type_of(const Mu *m) { if (fw_of(m)) return 0; int e = (int)m->v[P_EFFECT]; return e == 7 ? zone(m->v[P_KNOB + 4], 7) : e == 8 ? zone(m->v[P_KNOB + 4], 8) : 0; }
static int face(const Mu *m) { return fw_of(m) * 256 + (int)m->v[P_EFFECT] * 16 + type_of(m); }
static const char *knob_name(const Mu *m, int k) {
    int e = (int)m->v[P_EFFECT]; if (fw_of(m)) return KN2[fw_of(m) - 1][e][k]; return k == 3 && e == 7 ? K_DLY[type_of(m)] : k == 3 && e == 8 ? K_MOD[type_of(m)] : KN[e][k];
}
static void engine_start(Mu *m) { bind(m); mu_set((int)m->v[P_FW]); mu_init(); for (int i = 0; i < P_FW; i++) push_param(m, i); }
static void set_param(Mu *m, clap_id id, double v, bool live) {
    if (id >= P_COUNT || !(v == v)) return;
    double hi = id == P_EFFECT ? 8 : id == P_FW ? FIRMWARES - 1 : 1; v = v < 0 ? 0 : v > hi ? hi : v;
    if (id <= P_BYPASS || id >= P_HOLD) v = floor(v + 0.5);
    if (id == P_FW) { if (m->v[id] == v) return; m->v[id] = v; if (live) engine_start(m); } else { m->v[id] = v; if (live) push_param(m, (int)id); }
    if (face(m) != m->shown) m->host->request_callback(m->host); /* knob names follow the effect and its type */
}
static void event(Mu *m, const clap_event_header_t *e, bool live) {
    if (e->space_id == CLAP_CORE_EVENT_SPACE_ID && e->type == CLAP_EVENT_PARAM_VALUE) {
        const clap_event_param_value_t *q = (const clap_event_param_value_t *)e; set_param(m, q->param_id, q->value, live);
    }
}

/* what was turned in the window reaches the sound here, and the host is told so that it can record it */
static void take_edits(Mu *m, const clap_output_events_t *out) {
    uint32_t w = __atomic_load_n(&m->ew, __ATOMIC_ACQUIRE);
    while (m->er != w) {
        int k = m->edit[m->er & 255].kind; clap_id id = m->edit[m->er & 255].id; double v = m->edit[m->er & 255].v; __atomic_store_n(&m->er, m->er + 1, __ATOMIC_RELEASE);
        if (k == 1) { set_param(m, id, v, true); clap_event_param_value_t e = { { sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, CLAP_EVENT_PARAM_VALUE, 0 }, id, NULL, -1, -1, -1, -1, m->v[id] }; if (out) out->try_push(out, &e.header); }
        else { clap_event_param_gesture_t e = { { sizeof e, 0, CLAP_CORE_EVENT_SPACE_ID, (uint16_t)(k ? CLAP_EVENT_PARAM_GESTURE_END : CLAP_EVENT_PARAM_GESTURE_BEGIN), 0 }, id }; if (out) out->try_push(out, &e.header); }
    }
}
static bool pl_init(const clap_plugin_t *p) {
    SELF; m->hp = (const clap_host_params_t *)m->host->get_extension(m->host, CLAP_EXT_PARAMS);
    m->mem = (char *)calloc(1, MU_STATE_BYTES); return m->mem != NULL;
}
#ifdef _WIN32
static void gui_destroy(const clap_plugin_t *p);
#endif
static void pl_destroy(const clap_plugin_t *p) { SELF;
#ifdef _WIN32
    gui_destroy(p);
#endif
    free(m->mem); free(m->in); free(m->out); free(m); }
static void engine_reset(Mu *m) {
    engine_start(m);
    if (m->resample) { rs_init(m->in, m->rate, FS); rs_init(m->out, FS, m->rate); }
    memset(m->fifo, 0, sizeof m->fifo); m->fr = 0; m->fw = 4;
}
static bool pl_activate(const clap_plugin_t *p, double sr, uint32_t a, uint32_t b) {
    SELF; (void)a; (void)b; if (!(sr > FS / 60 && sr < FS * 60)) return false; m->rate = sr; m->resample = fabs(sr - FS) > 0.5;
    if (m->resample && !m->in) { m->in = (Rs *)malloc(sizeof(Rs)); m->out = (Rs *)malloc(sizeof(Rs)); if (!m->in || !m->out) return false; }
    engine_reset(m); return true;
}
static void pl_deactivate(const clap_plugin_t *p) { (void)p; }
static bool pl_start(const clap_plugin_t *p) { (void)p; return true; }
static void pl_stop(const clap_plugin_t *p) { (void)p; }
static void pl_reset(const clap_plugin_t *p) { SELF; engine_reset(m); }

static clap_process_status pl_process(const clap_plugin_t *p, const clap_process_t *q) {
    SELF; bind(m); take_edits(m, q->out_events);
    uint32_t n = q->frames_count, ne = q->in_events ? q->in_events->size(q->in_events) : 0, ei = 0, i = 0;
    const clap_audio_buffer_t *ib = q->audio_inputs_count ? &q->audio_inputs[0] : NULL; clap_audio_buffer_t *ob = q->audio_outputs_count ? &q->audio_outputs[0] : NULL;
    if (!n) for (; ei < ne; ei++) event(m, q->in_events->get(q->in_events, ei), true);
    while (i < n) {
        uint32_t end = n;
        for (; ei < ne; ei++) { const clap_event_header_t *e = q->in_events->get(q->in_events, ei); if (e->time > i) { if (e->time < end) end = e->time; break; } event(m, e, true); }
        while (i < end) {
            float a[64], b[64]; uint32_t c = end - i < 64 ? end - i : 64;
            for (uint32_t k = 0; k < c; k++) {
                float s = 0; if (ib) { for (uint32_t ch = 0; ch < ib->channel_count; ch++) s += ib->data32[ch][i + k]; if (ib->channel_count) s /= (float)ib->channel_count; }
                a[k] = s == s ? s : 0;
            }
            if (!m->resample) mu_process(a, b, (int)c);
            else for (uint32_t k = 0; k < c; k++) {
                float x[RS_MAX], y[RS_MAX], z[RS_MAX]; int nx = rs_push(m->in, a[k], x);
                mu_process(x, y, nx);
                for (int j = 0; j < nx; j++) { int nz = rs_push(m->out, y[j], z); for (int l = 0; l < nz; l++) { m->fifo[m->fw] = z[l]; m->fw = (m->fw + 1) & 255; } }
                if (m->fr != m->fw) { b[k] = m->fifo[m->fr]; m->fr = (m->fr + 1) & 255; } else b[k] = 0;
            }
            if (ob) for (uint32_t ch = 0; ch < ob->channel_count; ch++) for (uint32_t k = 0; k < c; k++) ob->data32[ch][i + k] = b[k];
            for (uint32_t k = 0; k < c; k++) m->scope[(m->sw + k) & 4095] = b[k];
            m->sw += c; i += c;
        }
    }
    for (; ei < ne; ei++) event(m, q->in_events->get(q->in_events, ei), true);
    return CLAP_PROCESS_CONTINUE;
}

/* ---------- audio ports, latency, tail ---------- */
static uint32_t ap_count(const clap_plugin_t *p, bool in) { (void)p; (void)in; return 1; }
static bool ap_get(const clap_plugin_t *p, uint32_t i, bool in, clap_audio_port_info_t *o) {
    (void)p; if (i) return false; memset(o, 0, sizeof *o); o->id = 0; snprintf(o->name, sizeof o->name, "%s", in ? "Input" : "Output");
    o->flags = CLAP_AUDIO_PORT_IS_MAIN; o->channel_count = 2; o->port_type = CLAP_PORT_STEREO; o->in_place_pair = 0; return true;
}
static const clap_plugin_audio_ports_t ext_ports = { ap_count, ap_get };
static uint32_t lat_get(const clap_plugin_t *p) { SELF; return m->resample ? (uint32_t)(TAPS / 2 * (1 + m->rate / FS) + 4.5) : 0; }
static const clap_plugin_latency_t ext_lat = { lat_get };
static uint32_t tail_get(const clap_plugin_t *p) { SELF; return (uint32_t)(20 * (m->rate > 0 ? m->rate : 48000)); }
static const clap_plugin_tail_t ext_tail = { tail_get };

/* ---------- parameters ---------- */
static uint32_t pa_count(const clap_plugin_t *p) { (void)p; return P_COUNT; }
static bool pa_info(const clap_plugin_t *p, uint32_t i, clap_param_info_t *o) {
    SELF; if (i >= P_COUNT) return false;
    memset(o, 0, sizeof *o); o->id = i; o->flags = CLAP_PARAM_IS_AUTOMATABLE; o->max_value = 1;
    if (i == P_EFFECT) { o->flags |= CLAP_PARAM_IS_STEPPED | CLAP_PARAM_IS_ENUM; o->max_value = 8; snprintf(o->name, sizeof o->name, "Effect"); }
    else if (i == P_BYPASS) { o->flags |= CLAP_PARAM_IS_STEPPED | CLAP_PARAM_IS_BYPASS; snprintf(o->name, sizeof o->name, "Bypass"); }
    else if (i == P_HOLD) { o->flags |= CLAP_PARAM_IS_STEPPED; snprintf(o->name, sizeof o->name, "Hold (freeze / fast)"); }
    else if (i == P_FW) { o->flags |= CLAP_PARAM_IS_STEPPED | CLAP_PARAM_IS_ENUM; o->max_value = FIRMWARES - 1; snprintf(o->name, sizeof o->name, "Firmware"); }
    else { o->default_value = 0.5; snprintf(o->name, sizeof o->name, "%s", knob_name(m, (int)i - P_KNOB)); }
    return true;
}
static bool pa_value(const clap_plugin_t *p, clap_id id, double *v) { SELF; if (id >= P_COUNT) return false; *v = m->v[id]; return true; }
static bool pa_text(const clap_plugin_t *p, clap_id id, double v, char *s, uint32_t n) {
    SELF; int fx = (int)m->v[P_EFFECT], k = (int)id - P_KNOB;
    if (id >= P_COUNT) return false;
    if (id == P_EFFECT) { int e = (int)(v + 0.5); e = e < 0 ? 0 : e > 8 ? 8 : e; snprintf(s, n, "%s", fw_of(m) ? FX2[fw_of(m) - 1][e] : FXN[e]); }
    else if (id == P_FW) { int e = (int)(v + 0.5); snprintf(s, n, "%s", FWN[e < 0 ? 0 : e >= FIRMWARES ? FIRMWARES - 1 : e]); }
    else if (id == P_BYPASS) snprintf(s, n, "%s", v < 0.5 ? "On" : "Bypassed");
    else if (id == P_HOLD) snprintf(s, n, "%s", v < 0.5 ? "Off" : "Held");
    else if (fw_of(m) == 1 && k == 4) snprintf(s, n, "%s", ZN2[0][fx][zone(v, 8)]);
    else if (fw_of(m) == 2 && k == 4) snprintf(s, n, "%s", ZN2[1][fx][zone(v, 4)]);
    else if (fw_of(m) == 2 && k == 2) { if (v < 0.05) snprintf(s, n, "Follow me"); else snprintf(s, n, "%.0f BPM", 55 + 130 * (v - 0.05) / 0.95); }
    else if (fw_of(m) == 2 && k == 3) snprintf(s, n, "%s", v <= 0.28 ? "Drums" : v <= 0.58 ? "Drums & bass" : "Full band");
    else if (fw_of(m) == 1 && k == 2 && fx == 7) snprintf(s, n, "%.0f BPM", 70 * pow(2, 2.1 * v));
    else if (fw_of(m) == 3 && k == 1 && v < 0.03) snprintf(s, n, "Off");
    else if (fw_of(m) == 3 && k == 2) { if (v < 0.001) snprintf(s, n, "Silent"); else snprintf(s, n, "%+.1f dB", 40 * log10(2 * v)); }
    else if (fw_of(m) == 3 && k == 4 && fx == 6) snprintf(s, n, "%s", v < 0.40 ? "Octave below" : v > 0.52 ? "Octave above" : "Fuzz");
    else if (fw_of(m) == 4 && k == 4) snprintf(s, n, "%s", Z4[zone(v, 4)]);
    else if (fw_of(m) == 5 && k == 4) snprintf(s, n, "%s", Z5[fx][zone(v, 4)]);
    else if (fw_of(m) == 4 && k == 0 && v > 0.955) snprintf(s, n, "For ever");
    else if (fw_of(m) == 4 && k == 2 && v <= 0.02) snprintf(s, n, "Exact loop");
    else if (fw_of(m)) snprintf(s, n, "%.0f %%", v * 100);
    else if (fx == 4 && k == 4) snprintf(s, n, "%s", T_NEB[zone(v, 8)]);
    else if (fx == 4 && k == 0 && v >= 0.955) snprintf(s, n, "Endless");
    else if (fx == 6 && k == 4) snprintf(s, n, "%s", T_DRV[zone(v, 8)]);
    else if (fx == 7 && k == 4) snprintf(s, n, "%s", T_DLY[zone(v, 7)]);
    else if (fx == 8 && k == 4) snprintf(s, n, "%s", T_MOD[zone(v, 8)]);
    else if (fx == 7 && k == 3 && type_of(m) == 4) snprintf(s, n, "%s", T_PAT[zone(v, 5)]);
    else if (fx == 7 && k == 2) snprintf(s, n, "%.0f ms", type_of(m) == 5 ? 80 * pow(2, 4.07 * v) : 40 * pow(2, 6.08 * v));
    else if (fx <= 1 && k == 2) snprintf(s, n, "%.0f ms", v * v * (fx ? 8900 : 6600) / 44.1);
    else snprintf(s, n, "%.0f %%", v * 100);
    return true;
}
static bool pa_parse(const clap_plugin_t *p, clap_id id, const char *t, double *v) {
    if (id >= P_COUNT) return false;
    int steps = id == P_EFFECT ? 9 : id == P_BYPASS || id == P_HOLD ? 2 : id == P_FW ? FIRMWARES : 1000; char b[64];
    for (int i = 0; i < steps; i++) { /* match any text this parameter can show */
        double x = steps <= 9 ? i : (i + 0.5) / 1000.0;
        pa_text(p, id, x, b, sizeof b); if (!strcmp(b, t)) { *v = x; return true; }
    }
    char *e; double x = strtod(t, &e); if (e == t) return false;
    *v = id >= P_KNOB && id < P_HOLD ? x / 100 : x; double hi = id == P_EFFECT ? 8 : id == P_FW ? FIRMWARES - 1 : 1; *v = *v < 0 ? 0 : *v > hi ? hi : *v; return true;
}
static void pa_flush(const clap_plugin_t *p, const clap_input_events_t *in, const clap_output_events_t *out) {
    SELF; bind(m); take_edits(m, out); uint32_t n = in ? in->size(in) : 0; for (uint32_t i = 0; i < n; i++) event(m, in->get(in, i), true);
}
static const clap_plugin_params_t ext_params = { pa_count, pa_info, pa_value, pa_text, pa_parse, pa_flush };
static void pl_main(const clap_plugin_t *p) {
    SELF; int e = face(m); if (e == m->shown) return;
    m->shown = e; if (m->hp && m->hp->rescan) m->hp->rescan(m->host, CLAP_PARAM_RESCAN_INFO | CLAP_PARAM_RESCAN_TEXT);
}

/* ---------- state ---------- */
static bool st_save(const clap_plugin_t *p, const clap_ostream_t *s) { /* the firmware first; a held switch is not a setting */
    SELF; char b[8 + (P_HOLD + 1) * sizeof(double)]; memcpy(b, "MUNIV\0\0\2", 8); memcpy(b + 8, &m->v[P_FW], sizeof(double)); memcpy(b + 16, m->v, P_HOLD * sizeof(double));
    for (size_t i = 0; i < sizeof b;) { int64_t r = s->write(s, b + i, sizeof b - i); if (r <= 0) return false; i += (size_t)r; }
    return true;
}
static bool st_load(const clap_plugin_t *p, const clap_istream_t *s) {
    SELF; char b[8 + (P_HOLD + 1) * sizeof(double)]; double v[P_HOLD + 1];
    for (size_t i = 0; i < sizeof b;) { int64_t r = s->read(s, b + i, sizeof b - i); if (r <= 0) return false; i += (size_t)r; }
    if (memcmp(b, "MUNIV\0\0\2", 8)) return false;
    memcpy(v, b + 8, sizeof v); bind(m); set_param(m, P_FW, v[0], true); for (int i = 0; i < P_HOLD; i++) set_param(m, (clap_id)i, v[i + 1], true);
    if (m->hp && m->hp->rescan) m->hp->rescan(m->host, CLAP_PARAM_RESCAN_VALUES | CLAP_PARAM_RESCAN_TEXT);
    return true;
}
static const clap_plugin_state_t ext_state = { st_save, st_load };

#ifdef _WIN32
#include "gui.c"
#endif
static const void *pl_ext(const clap_plugin_t *p, const char *id) {
    (void)p;
#ifdef _WIN32
    if (!strcmp(id, CLAP_EXT_GUI)) return &ext_gui;
#endif
    if (!strcmp(id, CLAP_EXT_AUDIO_PORTS)) return &ext_ports;
    if (!strcmp(id, CLAP_EXT_PARAMS)) return &ext_params;
    if (!strcmp(id, CLAP_EXT_STATE)) return &ext_state;
    if (!strcmp(id, CLAP_EXT_LATENCY)) return &ext_lat;
    if (!strcmp(id, CLAP_EXT_TAIL)) return &ext_tail;
    return NULL;
}
static const char *const FEAT[] = { CLAP_PLUGIN_FEATURE_AUDIO_EFFECT, CLAP_PLUGIN_FEATURE_MULTI_EFFECTS, CLAP_PLUGIN_FEATURE_STEREO, NULL };
static const clap_plugin_descriptor_t DESC = { CLAP_VERSION_INIT, "io.github.mtyas.mini-universe", "Mini Universe", "mtyas", "https://github.com/mtyas/mini-universe-lab", "", "", "1.3.0", "The Mini Universe pedal firmwares in a DAW: same sound code, choose the firmware", FEAT };
static uint32_t f_count(const clap_plugin_factory_t *f) { (void)f; return 1; }
static const clap_plugin_descriptor_t *f_desc(const clap_plugin_factory_t *f, uint32_t i) { (void)f; return i ? NULL : &DESC; }
static const clap_plugin_t *f_create(const clap_plugin_factory_t *f, const clap_host_t *h, const char *id) {
    (void)f; if (!clap_version_is_compatible(h->clap_version) || strcmp(id, DESC.id)) return NULL;
    Mu *m = (Mu *)calloc(1, sizeof *m); if (!m) return NULL;
    m->host = h; for (int i = P_KNOB; i < P_HOLD; i++) m->v[i] = 0.5;
    m->plugin = (clap_plugin_t){ &DESC, m, pl_init, pl_destroy, pl_activate, pl_deactivate, pl_start, pl_stop, pl_reset, pl_process, pl_ext, pl_main };
    return &m->plugin;
}
static const clap_plugin_factory_t FACTORY = { f_count, f_desc, f_create };
static bool e_init(const char *path) { (void)path; return true; }
static void e_deinit(void) {}
static const void *e_factory(const char *id) { return strcmp(id, CLAP_PLUGIN_FACTORY_ID) ? NULL : &FACTORY; }
CLAP_EXPORT const clap_plugin_entry_t clap_entry = { CLAP_VERSION_INIT, e_init, e_deinit, e_factory };
