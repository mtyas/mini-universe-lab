# SPDX-License-Identifier: MIT
"""Matter through the real engine: loudness, tuning to the player, ringing, bounds, silence on hiss, cost. 'levels' rewrites dsp/matter_levels.h"""
import re, sys, time
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from test_dsp import Mu, FS, db, rms, R
from test_masks import phrase
import test_ear as T
NAMES = ["sitar", "grand", "bowed", "glass", "gong", "pipes", "skin", "ice", "wind"]
def setup(u, g, k): u.l.sim_set(5); u.knobs(k); u.l.sim_mode(g); u.run(np.zeros(FS // 2))
def peak(y, lo, hi): # the strongest pitch between two limits, in Hz
    n = 1 << 18; S = abs(np.fft.rfft(y * np.hanning(len(y)), n)); f = np.fft.rfftfreq(n, 1 / FS); b = (f > lo) & (f < hi); return f[b][np.argmax(S[b])]
def one(g):
    u = Mu(); bad = []; lv = []; x = phrase(); out = []; r = np.random.default_rng(1)
    for z in range(4):
        e = (z + .5) / 4; setup(u, g, [.5, 1, .5, .5, e]); y = u.run(np.concatenate([x, np.zeros(FS)])); lv.append(db(rms(y)) - db(rms(x))); pk = abs(y).max() / abs(x).max()
        if pk > 3.5: bad.append(f"{z}: peaks {pk:.1f}x")
        setup(u, g, [.5, 1, .5, .5, e]); q = db(rms(u.run(.08 * np.concatenate([x, np.zeros(FS)])))) - db(.08 * rms(x))
        if abs(q - lv[-1]) > 5: bad.append(f"{z}: a quiet guitar changes the balance by {q - lv[-1]:+.1f} dB")
        fo = []
        for f in (0, 1): setup(u, g, [.5, 1, f, .5, e]); fo.append(db(rms(u.run(x))) - db(rms(x)))
        if max(fo) - lv[-1] > 7 or min(fo) - lv[-1] < -10: bad.append(f"{z}: force changes the loudness {fo[0] - lv[-1]:+.1f} / {fo[1] - lv[-1]:+.1f} dB")
        rg = []
        for a in (0, .5, 1):
            setup(u, g, [a, 1, .5, .5, e]); y = u.run(np.concatenate([x[:FS], np.zeros(14 * FS)])); q = np.sqrt(np.convolve(y ** 2, np.ones(2205) / 2205, "same"))[FS::441]; n = np.flatnonzero(q > .03 * q[:20].max()); rg.append(n[-1] / 100 if len(n) else 0)
        out.append("/".join(f"{v:.1f}" for v in rg))
        if not rg[0] <= rg[1] + .05 <= rg[2] + .1: bad.append(f"{z}: ring {rg}")
        for kk in ([1, 1, 1, 1, e], [1, 1, 0, 0, e], [0, 1, 1, .5, e]):
            setup(u, g, kk); v = u.run(np.concatenate([r.uniform(-.9, .9, FS), x[:2 * FS], np.zeros(14 * FS)]))
            if not np.isfinite(v).all(): bad.append(f"{z}: broken numbers"); break
            a, b = rms(v[4 * FS:6 * FS]), rms(v[-2 * FS:])
            if b > 1.3 * a and b > 1e-3: bad.append(f"{z}: grows {db(a):.0f} -> {db(b):.0f}")
            if abs(v).max() > 1.01: bad.append("too loud")
        setup(u, g, [.5, 1, .5, .5, e]); s = db(rms(u.run(r.normal(0, 3e-5, 4 * FS))))
        if s > -70: bad.append(f"{z}: sounds on hiss {s:.0f} dB")
        if g in (0, 2, 3, 5, 6, 8): # which notes come out when one is played?
            cents = []
            for m in (50, 55, 61):
                setup(u, g, [.7, 1, .3, .5, e]); n = np.concatenate([T.string(m, int(1.5 * FS), 1, np.random.default_rng(m))] * 2); n[-2000:] *= np.linspace(1, 0, 2000); y = u.run(np.concatenate([n, np.zeros(FS)])); f = T.hz(m); p = peak(y[int(2.0 * FS):int(3.6 * FS)], 60, 1400); q = 1200 * np.log2(p / f); q -= 1200 * round(q / 1200); q3 = 1200 * np.log2(p / f / 3); q3 -= 1200 * round(q3 / 1200); cents.append(q if abs(q) < abs(q3) else q3)
            if max(map(abs, cents)) > 25 and not (g == 5 and z in (1, 3)): bad.append(f"{z}: out of tune by {' '.join(f'{c:+.0f}' for c in cents)} cents")
    if u.l.sim_ovf(): bad.append("memory")
    return g, lv, out, u.l.sim_mem() / 1024, bad
if __name__ == "__main__":
    with ProcessPoolExecutor(6) as ex: Q = list(ex.map(one, range(9)))
    if "levels" in sys.argv:
        p = R / "dsp/matter_levels.h"; s = p.read_text(); old = np.array([[float(v) for v in m.split(",")] for m in re.findall(r"\{([\d.,e+-]+)\}", s)]); new = old * 10 ** ((-1 - np.array([q[1] for q in Q])) / 20)
        p.write_text(s[:s.index("= {") + 3] + ",\n".join("{" + ",".join(f"{v:.4g}" for v in r) + "}" for r in new) + "};\n", newline="\n"); print("levels rewritten")
    u = Mu("mu_time.dll"); a = phrase()[:FS]; c = []
    def cost(): u.run(a); return min((lambda t0: (u.run(a), time.perf_counter() - t0)[1])(time.perf_counter()) for _ in range(4))
    for m, load in ((0, 60.2), (4, 45.), (3, 51.3)): u.l.sim_set(0); u.knobs([.7, .5, .5, .7, .19 if m == 4 else .9]); u.l.sim_mode(m); c.append(load / cost())
    for g, lv, out, mem, bad in Q:
        L = []
        for z in range(4): setup(u, g, [.7, 1, .8, .6, (z + .5) / 4]); L.append(np.mean(c) * cost())
        print(f"{NAMES[g]:6} level {' '.join(f'{v:+.1f}' for v in lv)} dB | rings (least/noon/most) {' '.join(out)} s | {mem:.0f} K | about {max(L):.0f} % of the chip", *(["\n   FAIL " + b for b in dict.fromkeys(bad)]))
    sys.exit(int(any(q[4] for q in Q)))
