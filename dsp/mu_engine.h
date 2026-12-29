#ifndef MU_ENGINE_H
#define MU_ENGINE_H
#define MU_EFFECTS 9
void mu_init(void);
void mu_set(int s);             /* plugin only (MU_ALL): 0 Lab, 1 Masquerade, 2 Night Shift, 3 Furnace, 4 Terrarium, 5 Matter; then mu_init */
void mu_mode(int m);            /* 0 plate 1 hall 2 room 3 spring 4 nebula 5 wow 6 drive 7 delay 8 modulation */
void mu_knob(int i, float v);   /* 0 DECAY 1 MIX 2..4 PARAM 1..3, all 0..1 */
void mu_on(int on);             /* footswitch: reverbs and delay ring out when switched off */
void mu_hold(int on);           /* footswitch held: reverbs freeze, modulation speeds up; ends by itself when the effect changes */
void mu_tap(float seconds);     /* tapped delay time; turning the TIME knob takes over again */
void mu_process(const float *in, float *out, int n); /* mono, 44.1 kHz */
int  mu_memory(void);
int  mu_beat_ms(void);          /* the delay's time as set, 0 when the effect is not the delay */
#endif
