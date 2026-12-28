/* SPDX-License-Identifier: MIT
 * I2S through JieLi's own driver. Shims and settings from Muni (https://github.com/bbmusichun/Muni, MIT),
 * reduced to one block in, one block out. */
#pragma once
#include <stdint.h>
#include <stddef.h>
#include "mu_block.h"
struct iis_platform_data {
    uint8_t channel_in, channel_out, port_sel, data_width, mclk_output, slave_mode,
            update_edge, f32e, keep_alive, sel, width_16_to_24;
    uint16_t dump_points_num, sr_points;
};
extern int iis_open(struct iis_platform_data *pd, uint8_t index);
extern int iis_set_sample_rate(int sample_rate, uint8_t index);
extern void iis_channel_on(uint8_t channel, uint8_t index);
extern void iis_set_enc_data_handler(void *priv, void (*cb)(void *, uint8_t *, int, uint8_t), uint8_t index);
extern void iis_set_dec_data_handler(void *priv, void (*cb)(void *, uint8_t *, int, uint8_t), uint8_t index);
extern void iis_irq_handler(uint8_t index);
extern void isr_alnk0(void);
#define IIS_PORTA 0u

/* Runtime shims required by JieLi's Apache-2.0 iis.bc driver. */
static uint8_t g_iis_heap[8192] __attribute__((aligned(8)));
static uint32_t g_iis_heap_used;
void *malloc(unsigned n)
{
    n = (n + 7u) & ~7u;
    if (g_iis_heap_used + n > sizeof g_iis_heap) return 0;
    void *p = &g_iis_heap[g_iis_heap_used];
    g_iis_heap_used += n;
    return p;
}
void free(void *p) { (void)p; }
void *zalloc(unsigned n)
{
    uint8_t *p = (uint8_t *)malloc(n);
    if (p) for (unsigned i = 0; i < n; ++i) p[i] = 0;
    return p;
}
void *os_current_task_rom(void) { return 0; }
void cpu_assert_debug(void) {}
void P33_SYSTEM_RESET(void) { fm1_reboot(); for (;;) {} }
void log_print(int lvl, const char *tag, const char *fmt, ...)
{ (void)lvl; (void)tag; (void)fmt; }
int printf(const char *fmt, ...) { (void)fmt; return 0; }
const uint8_t log_tag_const_d_AUDIO_IIS = 0;
const uint8_t log_tag_const_e_AUDIO_IIS = 0;
const uint8_t log_tag_const_i_AUDIO_IIS = 0;
const uint32_t config_asser = 0;

/* JieLi GPIO number = port*16 + pin. Constrain the SDK shim to port A. */
static int gpio_a_bit(uint32_t gpio, uint32_t *mask)
{
    if ((gpio >> 4) != 0u || (gpio & 15u) > 10u) return -1;
    *mask = 1u << (gpio & 15u);
    return 0;
}
int gpio_direction_input(uint32_t gpio)
{
    uint32_t m; if (gpio_a_bit(gpio, &m)) return -1;
    *(volatile uint32_t *)0x00050008u |= m;
    return 0;
}
int gpio_direction_output(uint32_t gpio, int value)
{
    uint32_t m; if (gpio_a_bit(gpio, &m)) return -1;
    volatile uint32_t *out = (volatile uint32_t *)0x00050000u;
    volatile uint32_t *dir = (volatile uint32_t *)0x00050008u;
    if (value) *out |= m; else *out &= ~m;
    *dir &= ~m;
    return 0;
}
int gpio_set_die(uint32_t gpio, int on)
{
    uint32_t m; if (gpio_a_bit(gpio, &m)) return -1;
    volatile uint32_t *r = (volatile uint32_t *)0x0005000Cu;
    if (on) *r |= m; else *r &= ~m;
    return 0;
}
int gpio_set_pull_up(uint32_t gpio, int on)
{
    uint32_t m; if (gpio_a_bit(gpio, &m)) return -1;
    volatile uint32_t *r = (volatile uint32_t *)0x00050010u;
    if (on) *r |= m; else *r &= ~m;
    return 0;
}
int gpio_set_pull_down(uint32_t gpio, int on)
{
    uint32_t m; if (gpio_a_bit(gpio, &m)) return -1;
    volatile uint32_t *r = (volatile uint32_t *)0x00050014u;
    if (on) *r |= m; else *r &= ~m;
    return 0;
}

void delay_us(uint32_t us)
{
    while (us > 50000u) { fm1_delay_ms(50u); fm1_wdt_feed(); us -= 50000u; }
    if (us) fm1_delay_us(us);
}
void os_time_dly(int ticks) { if (ticks > 0) delay_us((uint32_t)ticks * 10000u); }
int os_sem_create(void *s, int n) { (void)s; (void)n; return 0; }
int os_sem_pend(void *s, int t) { (void)s; (void)t; return 0; }
int os_sem_post(void *s) { (void)s; return 0; }
int os_sem_set(void *s, int n) { (void)s; (void)n; return 0; }
uint16_t usr_timer_add(void *p, void (*f)(void *), uint32_t ms, uint8_t pri)
{ (void)p; (void)f; (void)ms; (void)pri; return 0; }
void usr_timer_del(uint16_t id) { (void)id; }
int syscfg_read(uint16_t id, void *buf, uint16_t len)
{ (void)id; (void)buf; (void)len; return -1; }
int syscfg_write(uint16_t id, void *buf, uint16_t len)
{ (void)id; (void)buf; return len; }


#define MU_PA9_BIT (1u << 9)            /* amplifier enable, high = on */
static struct iis_platform_data g_iis;
static volatile uint32_t i2s_out, i2s_in; static uint8_t i2s_ready, i2s_amp; static uint32_t i2s_amp_at;
static uint32_t i2s_clock(void) { return fm1_ticks(); }
static void i2s_output(void *p, uint8_t *d, int len, uint8_t ch) { (void)p; (void)ch; if (d && len > 0) { mb_output((int32_t *)(void *)d, len / 8); i2s_out++; } }
static void i2s_input(void *p, uint8_t *d, int len, uint8_t ch) { (void)p; if (d && len > 0 && ch == 1u) { mb_input((const int32_t *)(void *)d, len / 8, i2s_clock); i2s_in++; } }
void fm1_alnk0_irq(void) { iis_irq_handler(0u); }
static void i2s_amp_set(int on) { volatile uint32_t *o = (volatile uint32_t *)0x00050000u; if (on) *o |= MU_PA9_BIT; else *o &= ~MU_PA9_BIT; i2s_amp = (uint8_t)on; }
static int i2s_init(void)
{
    i2s_amp_set(0);
    *(volatile uint32_t *)0x00050008u &= ~MU_PA9_BIT; *(volatile uint32_t *)0x0005000Cu |= MU_PA9_BIT;
    g_iis.channel_in = 1u << 1; g_iis.channel_out = 1u << 0; g_iis.port_sel = IIS_PORTA; g_iis.data_width = 3u; g_iis.mclk_output = 1u;
    g_iis.sr_points = 2u * MB_FRAMES;
    iis_set_enc_data_handler(0, i2s_input, 0); iis_set_dec_data_handler(0, i2s_output, 0);
    if (iis_open(&g_iis, 0u) != 0) return -1;
    if (iis_set_sample_rate(44100, 0u) != 0) return -2;
    fm1_irq_attach(FM1_IRQ_ALNK0, isr_alnk0, 3u);
    iis_channel_on((uint8_t)(g_iis.channel_in | g_iis.channel_out), 0u);
    i2s_amp_at = fm1_ms + 200u; i2s_ready = 1; return 0;
}
/* the amplifier only opens once audio is really running */
static void i2s_poll(uint32_t now) { if (i2s_ready && !i2s_amp && i2s_out >= 3u && i2s_in >= 3u && (int32_t)(now - i2s_amp_at) >= 0) i2s_amp_set(1); }
