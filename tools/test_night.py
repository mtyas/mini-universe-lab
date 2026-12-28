# SPDX-License-Identifier: MIT
"""Night Shift: does the band find the tempo, stay on the beat and take the right root? And levels, runaways, cost."""
import ctypes, sys, time
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from test_dsp import Mu, FS, db, rms
import test_ear as T
NAMES = ["rock", "funk", "jazz", "hiphop", "house", "electro", "latin", "dub", "dream"]
PAT = {"quarters": [(0, 1), (1, .8), (2, .9), (3, .8)], "eighths": [(i / 2, 1 if i % 2 == 0 else .6) for i in range(8)], "D DU UDU": [(0, 1), (1, .9), (1.5, .6), (2.5, .6), (3, .9), (3.5, .6)], "ballad": [(0, 1), (1.5, .6), (2, .85), (3, .7), (3.5, .5)]}
def playing(bpm, pat, bars, rng, amp=1.):
    b = 60 / bpm * FS; y = np.zeros(int(bars * 4 * b) + FS); seq = ["Am", "C", "G", "D"]; hits = []
    for i in range(bars):
        for at, v in PAT[pat]:
            p = int((i * 4 + at) * b + rng.normal(0, .009) * FS); p = max(p, 0); c = T.CH[seq[i % 4]]; s = T.strum(c, min(int(1.1 * b * 1.5), len(y) - p), rng) * v; e = p + len(s); f = min(200, p)
            y[p - f:p] *= np.linspace(1, .15, f) if f else 1; y[p:] *= 0; y[p:e] += s
    return y * amp
def setup(u, g, k): u.l.sim_info.restype = ctypes.c_float; u.l.sim_set(2); u.knobs(k); u.l.sim_mode(g); u.run(np.zeros(FS // 2))
def follow(a):
    bpm, pat, seed = a; u = Mu(); rng = np.random.default_rng(seed); setup(u, 0, [.5, 1, 0, 1, .1]); x = playing(bpm, pat, 10, rng); b = 60 / bpm * FS; began = None; err = []; tb = []
    for i in range(0, len(x) - FS - 2048, 2048):
        u.run(x[i:i + 2048])
        if u.l.sim_info(1) > 0:
            began = began or i / FS
            if i > 7 * FS: tb.append(u.l.sim_info(0)); r = tb[-1] / bpm; m = 2 if r > 1.5 else .5 if r < .7 else 1; e = (u.l.sim_info(2) - (i + 2048) / b * m) % 1; err.append((e if e < .5 else e - 1) * 60 / tb[-1] * 1000)
    return bpm, pat, began, float(np.median(tb)) if tb else 0, float(np.median(np.abs(err))) if err else 999, float(np.median(err)) if err else 0
def sound(g):
    u = Mu(); bad = []; lv = []; x = playing(100, "D DU UDU", 5, np.random.default_rng(3))
    for t in range(4):
        z = (t + .5) / 4; setup(u, g, [.6, 1, .37, 1, z]); y = u.run(x); lv.append(db(rms(y[FS:-FS])) - db(rms(x[FS:-FS])))
        setup(u, g, [1, 1, 1, 1, z]); y = u.run(np.concatenate([np.random.default_rng(1).uniform(-.9, .9, 2 * FS), x[:4 * FS], np.zeros(9 * FS)]))
        if not np.isfinite(y).all(): bad.append("broken numbers")
        if rms(y[-FS:]) > 4e-3: bad.append(f"does not stop: {db(rms(y[-FS:])):.0f} dB")
        if abs(y).max() > 1.01: bad.append("too loud")
    if u.l.sim_ovf(): bad.append("memory")
    return g, lv, u.l.sim_mem() / 1024, bad
if __name__ == "__main__":
    with ProcessPoolExecutor(7) as ex:
        F = list(ex.map(follow, [(b, p, i) for i, b in enumerate((72, 84, 96, 108, 120, 138, 160)) for p in PAT])); Q = list(ex.map(sound, range(9)))
    good = 0
    for b, p, st, got, e, sg in F:
        r = got / b; same = min(abs(r - 1), abs(r - 2) / 2, abs(r - .5) * 2) < .015; good += same and e < 35; print(f"{b:4} {p:9} starts after {st if st is not None else -1:4.1f} s, plays {got:6.1f} ({'same' if abs(r - 1) < .02 else 'double' if abs(r - 2) < .04 else 'half' if abs(r - .5) < .02 else 'WRONG'}), off the beat by {e:3.0f} ms ({sg:+.0f})")
    print(f"follows {good} of {len(F)}"); u = Mu("mu_time.dll"); x = playing(100, "D DU UDU", 3, np.random.default_rng(3)); a = x[:FS]; u.l.sim_set(0); u.knobs([.7, .5, .5, .7, .9]); u.l.sim_mode(0); u.run(a); q = min((lambda t0: (u.run(a), time.perf_counter() - t0)[1])(time.perf_counter()) for _ in range(4)); c = 60.2 / q
    for g, lv, mem, bad in Q:
        setup(u, g, [.9, 1, .4, 1, .6]); u.run(x[:3 * FS]); q = min((lambda t0: (u.run(a), time.perf_counter() - t0)[1])(time.perf_counter()) for _ in range(3)); print(f"{NAMES[g]:8}", " ".join(f"{v:+5.1f}" for v in lv), f"dB | about {c * q:3.0f} % of the chip | {mem:.0f} K", *(["\n   FAIL " + b for b in sorted(set(bad))]))
    sys.exit(good < .8 * len(F) or any(q[3] for q in Q))
