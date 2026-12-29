/* Entry points for the test library */
#include "mu_core.h"
#include "mu_engine.h"
#ifdef _WIN32
#define X(n) __declspec(dllexport)
#else
#define X(n)
#endif
static float buf[2][65536];
X("init") void sim_init(void) { mu_init(); }
X("set") void sim_set(int s) { mu_set(s); mu_init(); }
X("mode") void sim_mode(int m) { mu_mode(m); }
X("knob") void sim_knob(int i, float v) { mu_knob(i, v); }
X("on") void sim_on(int o) { mu_on(o); }
X("in") float *sim_in(void) { return buf[0]; }
X("out") float *sim_out(void) { return buf[1]; }
X("hold") void sim_hold(int on) { mu_hold(on); }
X("tap") void sim_tap(float s) { mu_tap(s); }
X("run") void sim_run(int n) { mu_process(buf[0], buf[1], n); }
X("memory_used") int sim_mem(void) { return mu_memory(); }
X("overflow") int sim_ovf(void) { return mu_overflow; }
X("zone") int sim_zone(void) { return mu_zone; }
extern float ns_info(int what);
extern float te_info(int what);
X("info") float sim_info(int w) { return C_.set == 4 ? te_info(w) : ns_info(w); }
