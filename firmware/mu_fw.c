/* SPDX-License-Identifier: MIT
 * Mini Universe effects firmware. Boot, guard and console code from miniuniverse-open / Muni (MIT).
 *
 * Rotary = effect, five pots = Decay, Mix, Param 1..3, footswitch = on/off, LED = on.
 * Holding the footswitch freezes reverbs, speeds up modulation and starts tap tempo on the delay (mu_switch.h).
 * Holding it while plugging in, 3 s, then letting go (or "uboot yes" on the USB console) enters the chip's flash mode.
 * Two starts in a row that do not survive 6 s also end there, so a bad build can always be replaced. */
#include <stdint.h>
#define FELUCCA_CDC 1
#define FELUCCA_OTA 0
#define FELUCCA_USB_MANUFACTURER "Homebrew"
#define FELUCCA_USB_PRODUCT "MU-EFFECTS"
#ifndef MU_BOOT_MODE
#define MU_BOOT_MODE MB_THRU            /* first images start as a plain wire */
#endif
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "fm1_timer.h"
#include "fm1_adc.h"
#include "libc.c"
#include "usb.c"
#include "mu_pins.h"
#include "mu_controls.h"
#include "mu_switch.h"

extern uint32_t _data_start[], _data_end[], _data_load[], _bss_start[], _bss_end[];
extern uint32_t _rt_start[], _rt_end[], _rt_load[];

static struct { uint32_t magic, pending, failed; } guard __attribute__((section(".noinit")));

/* mkapparea.py patches this exact 32-byte field with the packaged identity. */
static const volatile char OP_PRODUCT[32] __attribute__((used, aligned(4))) = "OP-PRODUCT:MU-EFFECTS";
static volatile uint32_t fs_presses;            /* does the footswitch reach the chip at all? */
static volatile uint32_t fs_edge[2];           /* [0] pressed, [1] released, in ms */
void fm1_timer5_irq(void)                       /* 10 kHz: ADC scan, ms, USB at 2 kHz */
{
    static uint32_t sub, last, acc;
    uint32_t t = fm1_ticks();
    fm1_timer5_ack();
    acc += t - last;
    last = t;
    while (acc >= 1000u * FM1_TICKS_PER_US) {
        acc -= 1000u * FM1_TICKS_PER_US;
        fm1_ms++;
    }
    mu_adc_tick(fm1_ms);
    mu_led_pwm_isr();
    {   /* when the footswitch contact last changed, to a tenth of the 10 ms scan: tap tempo needs it */
        static uint8_t was = 1; uint8_t fs = (uint8_t)((MU_PC_IN >> MU_FS_PORTBIT) & 1u);
        if (fs != was) { was = fs; if (fm1_ms - fs_edge[fs] > 25u) { fs_edge[fs] = fm1_ms; if (!fs) fs_presses++; } }
    }
    if (++sub == 5u) {
        sub = 0;
        usb_poll();
    }
}
extern void isr_timer5(void);
#include "mu_i2s.h"

static void fm1_fault(const fm1_crash_t *c)
{
    (void)c;
    for (int i = 0; i < 6; i++) {
        fm1_wdt_feed();
        fm1_delay_ms(1000);
    }
    fm1_reboot();
}

static void put(char c)
{
    if (!cdc.dtr || co_w - co_r >= CO_N)
        return;
    cdc_out[co_w % CO_N] = (uint8_t)c;
    RING_PUBLISH();
    co_w++;
}
static void puts_(const char *s) { while (*s) put(*s++); }
static void putu(uint32_t v)
{
    char b[10];
    uint32_t n = 0;
    do { b[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) put(b[--n]);
}
static void putn(const char *k, uint32_t v) { puts_(k); putu(v); }

static uint32_t num(const char **p, int *ok)
{
    const char *s = *p;
    uint32_t v = 0, n = 0;
    while (*s == ' ') s++;
    while (*s >= '0' && *s <= '9') {
        v = v * 10u + (uint32_t)(*s - '0');
        s++;
        n++;
    }
    *ok = n > 0;
    *p = s;
    return v;
}
static int word(const char **p, const char *w)
{
    const char *s = *p;
    while (*s == ' ') s++;
    while (*w && *s == *w) s++, w++;
    if (*w || (*s && *s != ' ')) return 0;
    *p = s;
    return 1;
}

/* stay off the bus long enough for the PC to notice, or it may fail to recognise the flash mode */
static void i2s_amp_set(int on);
static void leave_to_uboot(void) { i2s_amp_set(0); usb_detach(); for (int i = 0; i < 6; i++) { fm1_wdt_feed(); fm1_delay_ms(100); } fm1_enter_uboot(); }

static const char *const FX[9] =
#if !defined MU_SET || MU_SET == 0
    { "plate", "hall", "room", "spring", "nebula", "wow", "drive", "delay", "modulation" };
#elif MU_SET == 1
    { "organ", "tape keys", "strings", "electric keys", "bells", "lead", "bass", "arpeggio", "cosmos" };
#elif MU_SET == 2
    { "rock", "funk", "jazz", "hip-hop", "house", "electro", "latin", "dub", "dream" };
#elif MU_SET == 3
    { "velvet", "tape", "iron", "edge", "stack", "fuzz", "octave", "origami", "wreck" };
#elif MU_SET == 4
    { "garden", "canon", "flock", "tides", "hive", "fossil", "roots", "weather", "seance" };
#else
    { "sitar", "grand", "bowed", "glass", "gong", "pipes", "skin", "ice", "wind" };
#endif
static MuSwitch sw = { .on = 1, .fx = -1 };
static struct { uint8_t active, fx, k[5]; } remote; /* console "test": knobs and selector from the USB side, for measuring */
static int cur_fx(void) { return remote.active ? remote.fx : mu_ctl.rot_pos > 8u ? 0 : mu_ctl.rot_pos; }
static int audio_err = -9;
static void put2(uint32_t v) { putu(v / 100u); put('.'); putu(v / 10u % 10u); putu(v % 10u); }
static uint32_t pct(uint32_t ticks) { return (uint32_t)((float)ticks * (10000.0f / (float)MB_BUDGET)); }
static void send_controls(void) {
    static uint8_t held;
    mu_mode(cur_fx()); mu_on(sw.on);
    for (int i = 0; i < 5; i++) mu_knob(i, remote.active ? (float)remote.k[i] * 0.01f : (float)mu_ctl.pot[i] * (1.0f / 1023.0f));
    if (sw.hold != held) { held = sw.hold; mu_hold(held); }
    if (sw.tempo) { mu_tap((float)sw.tempo * 0.001f); sw.tempo = 0; }
}
static void show(void) {
    putn("ms=", fm1_ms); puts_(mb.mode == MB_FX ? " mode=fx" : " mode=thru"); puts_(" effect="); puts_(FX[cur_fx()]); if (remote.active) puts_("(test)");
    putn(" on=", sw.on); putn(" presses=", fs_presses); putn(" hold=", sw.hold); putn(" tap=", sw.tapping); putn(" beat=", sw.beat); putn(" rot_raw=", (uint32_t)mu_ctl.raw[0]); puts_(" pots=");
    for (int i = 0; i < 5; i++) { putu(mu_ctl.pot[i]); put(i < 4 ? ',' : ' '); }
    putn("\r\n  audio=", audio_err == 0); putn(" amp=", i2s_amp); putn(" in=", i2s_in); putn(" out=", i2s_out);
    puts_(" load%="); put2(pct(mb.load)); puts_(" max%="); put2(pct(mb.load_max)); putn(" late=", mb.late); putn(" tripped=", mb.tripped); putn(" nan=", mb.nans);
    putn(" in_peak=", mb.in_peak); putn(" out_peak=", mb.out_peak); putn(" mem=", (uint32_t)mu_memory()); putn(" crashes=", fm1_crash.magic == FM1_CRASH_MAGIC ? fm1_crash.count : 0u); puts_("\r\n");
    mb.load_max = 0; mb.in_peak = 0; mb.out_peak = 0;
}
static uint32_t show_every;
static void command(char *line) {
    const char *p = line; int ok;
    if (word(&p, "help")) puts_("status | watch SECONDS | mode thru | mode fx | test FX K K K K K (0..8, 0..100) | test off | hold 0/1 | tap MS | crash | reboot | uboot yes\r\n");
    else if (word(&p, "status")) show();
    else if (word(&p, "watch")) { uint32_t n = num(&p, &ok); show_every = ok ? n * 1000u : 0; }
    else if (word(&p, "mode")) {
        if (word(&p, "fx")) { mb.reset = 1; mb.mode = MB_FX; } else if (word(&p, "thru")) mb.mode = MB_THRU; else { puts_("mode thru | mode fx\r\n"); return; }
        puts_("ok\r\n");
    } else if (word(&p, "test")) {
        if (word(&p, "off")) { remote.active = 0; puts_("ok\r\n"); return; }
        uint32_t v[6]; for (int i = 0; i < 6; i++) { v[i] = num(&p, &ok); if (!ok || v[i] > (i ? 100u : 8u)) { puts_("test FX K K K K K\r\n"); return; } }
        for (int i = 0; i < 5; i++) remote.k[i] = (uint8_t)v[i + 1];
        remote.fx = (uint8_t)v[0]; remote.active = 1; puts_("ok\r\n");
    } else if (word(&p, "hold")) { uint32_t v = num(&p, &ok); if (ok) sw.hold = v != 0; puts_("ok\r\n");
    } else if (word(&p, "tap")) { uint32_t v = num(&p, &ok); if (ok && v >= 120u && v < SW_TAPEND) sw.tempo = sw.beat = v; puts_("ok\r\n");
    } else if (word(&p, "crash")) {
        if (fm1_crash.magic != FM1_CRASH_MAGIC) { puts_("none\r\n"); return; }
        putn("count=", fm1_crash.count); putn(" vec=", fm1_crash.vec); putn(" pc=", fm1_crash.pc); putn(" rets=", fm1_crash.rets); putn(" emu=", fm1_crash.emu); putn(" up_ms=", fm1_crash.uptime_ms); puts_("\r\n");
    } else if (word(&p, "uboot")) {
        if (!word(&p, "yes")) { puts_("uboot yes\r\n"); return; }
        puts_("UBOOT\r\n"); fm1_delay_ms(30); i2s_amp_set(0); leave_to_uboot();
    } else if (word(&p, "reboot")) { fm1_delay_ms(30); i2s_amp_set(0); usb_detach(); fm1_reboot(); }
    else if (*line) puts_("unknown; help\r\n");
}
static void app_main(void) {
    char line[64]; uint32_t n = 0, t_scan = 0, t_show = 0, boots_ok = 0, blink = 0; Sense sense = {0};
    mu_ctl_init(FM1_ADC_CON(4, 4)); usb_start();
    mu_init(); mb.mode = MU_BOOT_MODE;
    audio_err = i2s_init();
    fm1_timer5_start(isr_timer5, 4); fm1_irq_enable_all();
    sw_init(&sw, !((MU_PC_IN >> MU_FS_PORTBIT) & 1u), fm1_ms);
    for (;;) {
        uint32_t now = fm1_ms; mu_ev_t ev;
        fm1_wdt_feed(); usb_retry(now); i2s_poll(now);
        if (usb.uboot_req) { usb.uboot_req = 0; i2s_amp_set(0); leave_to_uboot(); }
        if (!boots_ok && now > 6000u) { boots_ok = 1; guard.pending = 0; guard.failed = 0; }
        if (now - t_scan >= 10u) {
            t_scan = now; mu_ctl_scan(now);
            while (mu_ctl_event(&ev)) { if (ev.type == MU_EV_FS_DOWN) sw_press(&sw, fs_edge[0]); else if (ev.type == MU_EV_FS_UP) sw_release(&sw, fs_edge[1]); }
            sw_poll(&sw, now, cur_fx());
            if (sw.uboot) leave_to_uboot();
            if (mb.reset == 2) mb.reset = 0;
            if (!mb.reset) send_controls();
        }
        sw_sense(&sense, now, &mb.play);
        /* lit = effect on (dark in true bypass, told from the input's floor), dark = bypassed; short blips = plain pass-through mode; fast blinking = effect was too slow and gave up */
        if (mb.mode == MB_FX && (sense.phase == SN_SETTLE || sense.phase == SN_FLICKER)) mu_led_set(8u);   /* the test flicker, see sw_sense */
        else if (sense.phase != SN_BEFORE) mu_led_set(mb.mode == MB_FX && sw.on && !sw.ready && !sw.tapping && !sw.hold ? (!sense.off ? sw_blink(&blink, now, (uint32_t)mu_beat_ms()) : 0) : sw.ready || mb.mode == MB_FX ? sw_led(&sw, now) : mb.tripped ? (now / 100u & 1u ? 20u : 0) : now % 1000u < 60u ? 20u : 0);
        while (ci_r != ci_w) {
            char c = (char)cdc_in[ci_r % CI_N]; ci_r++;
            if (c == '\r' || c == '\n') { line[n] = 0; command(line); n = 0; } else if (n < sizeof line - 1u) line[n++] = c;
        }
        if (show_every && now - t_show >= show_every) { t_show = now; show(); }
    }
}

void fm1_cstart(void)
{
    uint32_t *s, *d;
    fm1_time_init();
    fm1_p33_write(0x94u, 0);        /* long-press reset off first: rotary pos1 holds PB1 low */
    fm1_wdt_arm(0x0D);
    if (guard.magic != 0x48575431u || guard.pending > 1u || guard.failed > 1u) {
        guard.magic = 0x48575431u;
        guard.failed = 0;
        guard.pending = 0;
    }
    if (guard.pending)
        guard.failed++;
    guard.pending = 1;
    if (guard.failed >= 2u) {
        guard.failed = 0;
        guard.pending = 0;
        fm1_enter_uboot();
    }
    fm1_irq_init();
    for (d = _bss_start; d < _bss_end; d++)
        *d = 0;
    for (s = _data_load, d = _data_start; d < _data_end; s++, d++)
        *d = *s;
    for (s = _rt_load, d = _rt_start; d < _rt_end; s++, d++)
        *d = *s;
    fm1_guard_enable(FM1_GUARD_STACK | FM1_GUARD_WRITE | FM1_GUARD_BUS | FM1_GUARD_PC);
    app_main();
    for (;;)
        ;
}
