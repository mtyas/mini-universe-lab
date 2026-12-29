# SPDX-License-Identifier: MIT
"""Terrarium through the real engine: does it catch phrases, repeat them in time, forget, stay in bounds, stay silent on hiss, and what does it cost?"""
import ctypes, sys, time
from concurrent.futures import ProcessPoolExecutor
import numpy as np
from test_dsp import Mu, FS, db, rms
import test_ear as T
NAMES = ["garden", "canon", "flock", "tides", "hive", "fossil", "roots", "weather", "seance"]
def line(ms, ioi, tail, seed=3, amp=1.): # single notes, each cut by the next, then a hand on the strings
    r = np.random.default_rng(seed); x = np.zeros(int((len(ms) * ioi + tail) * FS)); n = int(ioi * FS)
    for i, m in enumerate(ms): s = T.string(m, n, 1., r); s[-300:] *= np.linspace(1, 0, 300); x[i * n:i * n + n] += s
    return amp * (x + r.normal(0, 1e-4, len(x)))
def setup(u, g, k): u.l.sim_set(4); u.knobs(k); u.l.sim_mode(g); u.run(np.zeros(FS // 2))
def env(y): return np.sqrt(np.convolve(y * y, np.ones(441) / 441, "same"))[::147]
def make(i):
    r=np.random.default_rng(i); n=r.integers(3,9); base=r.uniform(.16,.5); t=np.cumsum(r.choice([1,1,1,2,.5] if base>.3 else [1,1,2],n)*base); t-=t[0]; x=np.zeros(int((t[-1]+3)*FS))
    for j in range(n):
        d=int(((t[j+1]-t[j]) if j<n-1 else .7)*FS); a=int(t[j]*FS); s=T.string(int(r.integers(43,74)),d,r.uniform(.45,1),r) if r.random()<.7 else T.strum(list(T.CH.values())[r.integers(len(T.CH))],d,r)
        s=s.copy(); k=min(300,d); s[-k:]*=np.linspace(1,0,k); x[a:a+d]+=s[:d]
    return t,x+r.normal(0,1e-4,len(x))
def notes(seeds): # random phrases: are the notes found?
    u = Mu(); u.l.sim_info.restype = ctypes.c_float; hit=miss=extra=0; e=[]
    for i in seeds:
        t,x=make(i); setup(u,0,[1,1,0,.6,0]); u.run(x[:int((t[-1]+1.9)*FS)]); n=int(u.l.sim_info(1)); q=[u.l.sim_info(10+j)/FS for j in range(n)]
        m=[min(abs(v-w) for w in q) if q else 9 for v in t]; hit+=sum(v<.03 for v in m); miss+=sum(v>=.03 for v in m); extra+=max(0,n-sum(v<.03 for v in m))
    return hit,miss,extra
def one(g):
    u = Mu(); bad = []; out = []
    x = line([52, 55, 57, 62], .4, 12); x[:int(1.6 * FS)] *= np.tile(np.exp(-np.arange(int(.4 * FS)) / 4000), 4); setup(u, g, [1, 1, 0, .6, 0]); y = u.run(x); P = int(1.6 * FS)
    if g in (0, 5): # an exact loop: each pass is the phrase again, at the same place in time
        a = env(y[2 * P:3 * P]); b = env(y[4 * P:5 * P]); c = np.corrcoef(a, b)[0, 1]; d = env(x[:P]); q = [np.corrcoef(d, np.roll(env(y[2 * P:3 * P]), s))[0, 1] for s in range(-60, 61)]; s = int(np.argmax(q)) - 60
        out.append(f"pass to pass {c:.2f}, like the phrase {max(q):.2f}, off by {s * 147 / FS * 1000:.0f} ms, level {db(rms(y[2 * P:3 * P]) / rms(x[:P])):+.1f} dB")
        if g == 0 and (c < .95 or max(q) < .8 or abs(s) > 6): bad.append("not the same loop")
        if g == 0:
            S = lambda v: abs(np.fft.rfft(v * np.hanning(len(v)))); n = int(.4 * FS); al = []
            for i, f0 in enumerate((164.8, 196, 220, 293.7)): p, q_ = S(x[i * n + 2000:i * n + 14000]), S(y[2 * P + i * n + 2000:2 * P + i * n + 14000]); d_ = (np.argmax(p) - np.argmax(q_)) * FS / 12000 / f0; al.append(abs(d_ - round(d_))) # another overtone may be the strongest
            if max(al) > .05: bad.append(f"wrong notes {al}")
    ph = np.concatenate([line([52, 55, 57, 62], .3, .9, 1), line([64, 62, 57, 59, 55], .25, .9, 2), line([45, 57, 60], .5, 1.2, 4)]); lv = []
    for z in range(4):
        for m in (.1, .9):
            k = [.8, 1, m, .6, (z + .5) / 4]; setup(u, g, k); y = u.run(np.concatenate([ph, np.zeros(6 * FS)])); w = y[2 * FS:]; lv.append(db(rms(w) / rms(ph)))
            if abs(y).max() > 3.2 * abs(ph).max(): bad.append(f"peaks {abs(y).max() / abs(ph).max():.1f}x")
            setup(u, g, k); yq = u.run(.08 * np.concatenate([ph, np.zeros(6 * FS)])); q = db(rms(yq[2 * FS:]) / rms(.08 * ph))
            if abs(q - lv[-1]) > 5: bad.append(f"a quiet guitar changes the balance by {q - lv[-1]:+.1f} dB")
    if max(lv) > 4 or min(lv) < -14: bad.append(f"loudness {min(lv):.1f} .. {max(lv):.1f}")
    ends = []
    for a in (0, .5, .9, 1): setup(u, g, [a, 1, .3, .6, .4]); y = env(u.run(np.concatenate([line([52, 55, 57, 62], .3, 0), np.zeros(58 * FS)]))); n = np.flatnonzero(y > .02 * y.max()); ends.append(n[-1] * 147 / FS)
    if not (ends[0] < 16 and ends[3] > 50 and ends[0] <= ends[1] + 1 <= ends[2] + 2): bad.append(f"life {ends}")
    r = np.random.default_rng(1)
    for kk in ([1, 1, 1, 1, .9], [1, 1, .5, 0, .6], [0, 1, 1, 1, .4]):
        setup(u, g, kk); z = u.run(np.concatenate([r.uniform(-.9, .9, 2 * FS), T.strum(T.CH["G"], 3 * FS, r), np.zeros(20 * FS)]))
        if not np.isfinite(z).all(): bad.append("broken numbers")
        if abs(z).max() > 1.01: bad.append("too loud")
        a, b = rms(z[8 * FS:14 * FS]), rms(z[-6 * FS:])
        if b > 2.5 * a and b > 1e-3: bad.append(f"grows {db(a):.0f} -> {db(b):.0f}")
    setup(u, g, [1, 1, .5, .6, .4]); s = db(rms(u.run(r.normal(0, 3e-5, 6 * FS))))
    if s > -75: bad.append(f"plays hiss {s:.0f}")
    if u.l.sim_ovf(): bad.append("memory")
    return g, out, lv, ends, u.l.sim_mem() / 1024, bad, ph
if __name__ == "__main__":
    with ProcessPoolExecutor(6) as ex: Q = list(ex.map(one, range(9))); N = np.sum(list(ex.map(notes, [range(i, i + 20) for i in range(0, 120, 20)])), 0)
    print("random phrases: %d notes found, %d missed, %d too many" % tuple(N))
    u = Mu("mu_time.dll"); a = T.strum(T.CH["Am"], FS, np.random.default_rng(3)); c = []
    def cost(x): return min((lambda t0: (u.run(x), time.perf_counter() - t0)[1])(time.perf_counter()) for _ in range(4)) / len(x)
    for m, load in ((0, 60.2), (4, 45.), (3, 51.3)): u.l.sim_set(0); u.knobs([.7, .5, .5, .7, .19 if m == 4 else .9]); u.l.sim_mode(m); u.run(a); c.append(load / cost(a))
    for g, out, lv, ends, mem, bad, ph in Q:
        setup(u, g, [1, 1, .9, .7, .9]); u.run(ph); u.run(ph); q = np.mean(c) * max(cost(p) for p in np.array_split(ph, 6))
        print(f"{NAMES[g]:8} level {min(lv):+.1f} .. {max(lv):+.1f} dB | life 0/.5/.9/1 lasts {' '.join(f'{e:.0f}' for e in ends)} s | {mem:.0f} K | about {q:.0f} % of the chip", *out, *(["\n   FAIL " + b for b in dict.fromkeys(bad)]))
    sys.exit(int(any(q[5] for q in Q) or N[1] + N[2] > .07 * N[0]))
