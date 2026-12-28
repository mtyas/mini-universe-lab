# SPDX-License-Identifier: MIT
"""Masquerade through the real engine: loudness, right notes, no runaways, cost. 'levels' as argument rewrites dsp/mask_levels.h."""
import sys, time
from concurrent.futures import ProcessPoolExecutor
from pathlib import Path
import numpy as np
from test_dsp import Mu, FS, db, rms, R
import test_ear as T
FACE = ["organ", "tape", "pad", "keys", "bells", "lead", "bass", "arp", "cosmos"]
def phrase(quiet=1.):
    r = np.random.default_rng(5); return quiet * np.concatenate([T.strum(c, int(.9 * FS), r) for c in (T.CH["Am"], [52], T.CH["C"], [64], T.CH["G"], [57, 64])])
def setup(u, g, k): u.l.sim_set(1); u.knobs(k); u.l.sim_mode(g); u.run(np.zeros(FS // 2))
def face(g):
    u = Mu(); L = []; bad = []; lv = []; x = phrase(); rng = np.random.default_rng(1)
    for t in range(8):
        k = [.5, 1, .5, .5, (t + .5) / 8]; setup(u, g, k); y = u.run(x); lv.append(db(rms(y)) - db(rms(x))); pk = abs(y).max() / abs(x).max()
        if pk > 3.2: bad.append(f"type {t}: peaks {pk:.1f}x")
        setup(u, g, k); yq = u.run(phrase(.08)); d = db(rms(yq)) - db(rms(x)) + 22
        if abs(d - lv[-1]) > 5: bad.append(f"type {t}: a quiet guitar changes the balance by {d - lv[-1]:+.1f} dB")
        r = []
        for i in range(5): setup(u, g, k); u.run(np.zeros(777 * i + 1)); r.append(db(rms(u.run(x if g == 7 else x[:FS])))) # a pattern needs the whole phrase to be judged
        if max(r) - min(r) > 4: bad.append(f"type {t}: luck changes the level by {max(r) - min(r):.1f} dB")
        for kk in ([1, 1, 1, 1, k[4]], [0, 1, 0, 0, k[4]], [1, 1, 0, 1, k[4]]):
            setup(u, g, kk); z = u.run(np.concatenate([rng.uniform(-.9, .9, FS), x[:FS * 2], np.zeros(FS * 8)]))
            if not np.isfinite(z).all(): bad.append(f"type {t}: broken numbers")
            a, b = rms(z[FS * 4:FS * 5]), rms(z[-FS:])
            if b > 1e-3 and b > (2 if g == 8 else 1.3) * a: bad.append(f"type {t} {kk}: grows")
            if g not in (7, 8) and b > 3e-3: bad.append(f"type {t} {kk}: still sounding, {db(b):.0f} dB")
            if abs(z).max() > 1.01: bad.append("too loud")
    setup(u, g, [.5, 1, .5, .5, .06]); z = u.run(np.concatenate([np.random.default_rng(2).normal(0, 3e-5, FS * 4)])); s = db(rms(z[FS:]))
    if s > -75: bad.append(f"plays by itself on noise: {s:.0f} dB")
    if u.l.sim_ovf(): bad.append("memory")
    return g, lv, u.l.sim_mem() / 1024, bad
if __name__ == "__main__":
    with ProcessPoolExecutor(6) as ex: Q = list(ex.map(face, range(9)))
    u = Mu('mu_time.dll'); ref = {}
    for m, load in ((0, 60.2), (4, 45.), (3, 51.3)): # effects whose load on the pedal is known
        u.l.sim_set(0); u.knobs([.7, .5, .5, .7, .19 if m == 4 else .9]); u.l.sim_mode(m); a = phrase()[:FS]; u.run(a); q = 9
        for _ in range(4): t0 = time.perf_counter(); u.run(a); q = min(q, time.perf_counter() - t0)
        ref[m] = load / q
    c = np.mean(list(ref.values())); print("scatter of the load estimate:", " ".join(f"{v / c:.2f}" for v in ref.values()))
    a = phrase()[FS:3 * FS]
    for g, lv, mem, bad in Q:
        L = []
        for z in range(8):
            setup(u, g, [.7, 1, .6, .7, (z + .5) / 8]); u.run(a); q = 9
            for _ in range(3): t0 = time.perf_counter(); u.run(a); q = min(q, time.perf_counter() - t0)
            L.append(q / 2)
        t, w = max(L), int(np.argmax(L))
        print(f"{FACE[g]:7}", " ".join(f"{v:+5.1f}" for v in lv), f"| about {c * t:3.0f} % of the chip (type {w}) | {mem:.0f} K", *(["\n   FAIL " + b for b in bad]))
    if "levels" in sys.argv:
        import re; p = R / "dsp/mask_levels.h"; s = p.read_text(); old = np.array([[float(v) for v in r.split(",")] for r in re.findall(r"\{([\d.,]+)\}", s)])
        new = old * 10 ** ((-1 - np.array([q[1] for q in Q])) / 20); p.write_text(s[:s.index("= {") + 3] + ",\n".join("{" + ",".join(f"{v:.4g}" for v in r) + "}" for r in new) + "};\n", newline="\n"); print("levels rewritten")
    sys.exit(any(q[3] for q in Q))
