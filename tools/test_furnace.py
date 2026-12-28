# SPDX-License-Identifier: MIT
"""Furnace through the real engine: loudness, folded overtones, the gate, touch, quiet guitars, cost. 'levels' rewrites dsp/furnace_levels.h."""
import re, sys, time
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from test_dsp import Mu, FS, db, rms, R
from test_masks import phrase
NAMES = ["velvet", "tape", "iron", "edge", "stack", "fuzz", "octave", "origami", "wreck"]; DR = (0, .25, .5, .75, 1); EE = (0, .5, 1)
def setup(u, g, k): u.l.sim_set(3); u.knobs(k); u.l.sim_mode(g); u.run(np.zeros(FS // 4))
def spec(y): return abs(np.fft.rfft(y * np.blackman(len(y))))
def one(g):
    u = Mu(); bad = []; L = []; x = phrase(); warm = x[:FS]; lv = np.zeros((3, 5))
    for i, e in enumerate(EE):
        for j, d in enumerate(DR): setup(u, g, [d, 0, .5, .5, e]); u.run(warm); lv[i, j] = db(rms(u.run(x))) - db(rms(x))
    N = 65536; f = round(3517 * N / FS); t = np.arange(3 * N) / N; al = []
    for e in EE: # a high note: whatever is not one of its overtones is dirt from the calculation
        setup(u, g, [.7, 0, .5, .5, e]); Y = spec(u.run(.3 * np.sin(2 * np.pi * f * t))[-N:]); keep = np.zeros(len(Y), bool); keep[:300] = 1
        for h in np.arange(0, 7, .5 if g == 6 and e == 0 else 1): keep[max(0, int(h * f) - 8):int(h * f) + 9] = 1 # below the note is the point there
        if g == 7 and e > 0: continue # moves on purpose: the still setting shows how clean it is
        al.append(db(Y[~keep].max() / Y.max()))
    if g < 8 and max(al) > -50: bad.append(f"dirt from the calculation {max(al):.0f} dB")
    f = round(196 * N / FS); hs = []
    for d, a in ((.15, .3), (.6, .3), (1, .3)):
        setup(u, g, [d, 0, .5, .5, .5]); Y = spec(u.run(a * np.sin(2 * np.pi * f * t))[-N:]); p = [Y[h * f - 5:h * f + 6].max() for h in range(1, 13)]; hs.append(100 * np.sqrt(sum(v * v for v in p[1:])) / p[0])
    r = np.random.default_rng(4); hiss = r.normal(0, .007, 3 * FS) * abs(x).max() # -43 dB below the loudest stroke, as on the pedal
    setup(u, g, [.8, 0, .5, .5, .5]); u.run(warm); op = rms(u.run(hiss)[FS:]); gs = []
    for kg in (.3, .6, .9): setup(u, g, [.8, kg, .5, .5, .5]); u.run(warm); gs.append(db(rms(u.run(hiss)[FS:]) / op))
    if gs[1] > -60: bad.append(f"gate at 60 % leaves the hiss at {gs[1]:.0f} dB")
    # a long fading chord through the gate at 60 %: it may close once, not flutter
    import test_ear as T
    s = T.strum(T.CH["Em7"] if "Em7" in T.CH else [40, 47, 52], 5 * FS, np.random.default_rng(2)) * np.exp(-np.arange(5 * FS) / FS / .8); s = s / abs(s).max() * abs(x).max() + r.normal(0, .004, 5 * FS) * abs(x).max()
    setup(u, g, [.8, 0, .5, .5, .5]); u.run(warm); a = u.run(s); setup(u, g, [.8, .6, .5, .5, .5]); u.run(warm); b = u.run(s)
    q = lambda y: np.sqrt(np.convolve(y ** 2, np.ones(800) / 800, "same"))[::200]
    ga = q(b) / (q(a) + 1e-9); fl = int(((ga[1:] > .5) & (ga[:-1] <= .5)).sum())
    if g < 8 and fl > 2: bad.append(f"gate flutters: opens {fl} times on one chord")
    # chopped strokes: how fast it goes silent at 90 %
    st = np.concatenate([warm[:FS // 5], np.zeros(FS // 2)]); setup(u, g, [.8, .9, .5, .5, .5]); u.run(warm); y = u.run(st); e = q(y); i0 = FS // 5 // 200; z = np.nonzero(e[i0:] < .01 * e[:i0].max())[0]; chop = z[0] * 200 / FS * 1000 if len(z) else 999
    if chop > 60: bad.append(f"slow to close: {chop:.0f} ms")
    qd = []
    for a in (1, .08): setup(u, g, [.5, 0, .5, .5, .5]); u.run(a * warm); qd.append(db(rms(u.run(a * x))) - db(rms(a * x)))
    if abs(qd[0] - qd[1]) > 1.5: bad.append(f"a quiet guitar changes the balance by {qd[1] - qd[0]:+.1f} dB")
    to = []
    for a in (1, .25): setup(u, g, [.35, 0, .5, .5, .5]); u.run(warm); Y = spec(u.run(a * .3 * np.sin(2 * np.pi * f * t[:N])) if False else u.run(a * .4 * np.sin(2 * np.pi * f * t[:N]))); p = [Y[h * f - 5:h * f + 6].max() for h in range(1, 13)]; to.append(100 * np.sqrt(sum(v * v for v in p[1:])) / p[0])
    for kk in ([1, 0, 1, 1, 0], [1, 0, 1, 1, 1], [1, 1, 1, 0, .5], [0, 0, 1, 1, 1]):
        setup(u, g, kk); y = u.run(np.concatenate([r.uniform(-.9, .9, FS), x[:FS], np.zeros(3 * FS)]))
        if not np.isfinite(y).all(): bad.append("broken numbers")
        if abs(y).max() > 1.01: bad.append("too loud")
        if rms(y[-FS:]) > 1e-3: bad.append(f"sounds by itself: {db(rms(y[-FS:])):.0f} dB")
    return g, lv, al, hs, gs, chop, to, bad
if __name__ == "__main__":
    with ProcessPoolExecutor(5) as ex: Q = list(ex.map(one, range(9)))
    if "levels" in sys.argv:
        p = R / "dsp/furnace_levels.h"; s = p.read_text(); old = np.array([[float(v) for v in m.split(",")] for m in re.findall(r"\{([-\d.,e]+)\}", s)]).reshape(9, 3, 5); new = old - np.array([q[1] for q in Q])
        p.write_text(s[:s.index("= {") + 3] + "\n" + ",\n".join("{" + ", ".join("{" + ",".join(f"{v:.2f}" for v in r) + "}" for r in b) + "}" for b in new) + "};\n", newline="\n"); print("levels rewritten"); sys.exit()
    u = Mu("mu_time.dll"); a = phrase()[:FS]; c = []
    def cost(): u.run(a); return min((lambda t0: (u.run(a), time.perf_counter() - t0)[1])(time.perf_counter()) for _ in range(4))
    for m, load in ((0, 60.2), (4, 45.), (3, 51.3)): u.l.sim_set(0); u.knobs([.7, .5, .5, .7, .19 if m == 4 else .9]); u.l.sim_mode(m); c.append(load / cost())
    for g, lv, al, hs, gs, chop, to, bad in Q:
        setup(u, g, [.8, .5, .5, .5, .5]); q = np.mean(c) * cost()
        if abs(lv).max() > 1.5: bad.append(f"loudness off by {abs(lv).max():.1f} dB")
        print(f"{NAMES[g]:8} level {lv.min():+.1f}..{lv.max():+.1f} dB | overtones at drive .15/.6/1: {hs[0]:.0f}/{hs[1]:.0f}/{hs[2]:.0f} % | soft vs hard touch {to[1]:.0f}/{to[0]:.0f} % | dirt {' '.join(f'{v:.0f}' for v in al)} dB | gate .3/.6/.9 on hiss {gs[0]:.0f}/{gs[1]:.0f}/{gs[2]:.0f} dB, chop {chop:.0f} ms | about {q:.0f} % of the chip", *(["\n   FAIL " + b for b in sorted(set(bad))]))
    sys.exit(any(q[-1] for q in Q))
