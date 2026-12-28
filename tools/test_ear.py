# SPDX-License-Identifier: MIT
"""How well does the ear hear? Plays it modelled strings (random pick position, stiffness, pick noise, uneven strums) and compares."""
import ctypes, subprocess, sys
from pathlib import Path
import numpy as np
R = Path(__file__).resolve().parent.parent; FS = 44100; rng = np.random.default_rng(7)
def build(name="ear.dll", extra=()):
    o = R / "build" / name; subprocess.run([sys.executable, "-m", "ziglang", "cc", "-O2", "-Wall", "-shared", "-o", str(o), str(R / "tools/ear_test.c"), str(R / "dsp/ear.c"), *extra], check=True); return ctypes.CDLL(str(o))
def hz(m): return 440 * 2 ** ((m - 69) / 12)
def string(m, n, amp=1., rng=rng):
    f = hz(m) * 2 ** (rng.normal(0, 3) / 1200); t = np.arange(n) / FS; B = 10 ** rng.uniform(-4.6, -3.7); pos = rng.uniform(.08, .28); pick = rng.uniform(.03, .2); br = rng.uniform(1.1, 1.9); y = np.zeros(n)
    for h in range(1, int(min(40, 9000 / f)) + 1):
        a = np.sin(np.pi * h * pos) * (.25 + abs(np.sin(np.pi * h * pick))) / h ** br; y += a * np.exp(-t * (.5 + .25 * h + f * h / 2500)) * np.sin(2 * np.pi * f * h * np.sqrt(1 + B * h * h) * t + rng.uniform(0, 6.28))
    y /= np.sqrt(np.mean(y[:4000] ** 2)) + 1e-9; y[:400] += .5 * rng.normal(size=400) * np.exp(-np.arange(400) / 90); return .06 * amp * y * np.minimum(1, np.arange(n) / 40)
def strum(ms, n, rng=rng, spread=None):
    y = np.zeros(n + 4000); d = 0
    for m in ms: y[d:d + n] += string(m, n, rng.uniform(.6, 1), rng); d += int(rng.uniform(.003, .012) * FS)
    return y[:n] + rng.normal(0, 2e-4, n)
class Hear:
    def __init__(s, l=None): s.l = l or build()
    def __call__(s, x):
        x = np.ascontiguousarray(x, np.float32); o = np.zeros((len(x) // 128 + 2, 25), np.float32); s.l.start(); n = s.l.run(x.ctypes.data_as(ctypes.POINTER(ctypes.c_float)), len(x), o.ctypes.data_as(ctypes.POINTER(ctypes.c_float))); return o[:n, 0], o[:n, 1:].reshape(n, 6, 4)
CH = {"E": [40, 47, 52, 56, 59, 64], "Am": [45, 52, 57, 60, 64], "G": [43, 47, 50, 55, 59, 67], "C": [48, 52, 55, 60, 64], "D": [50, 57, 62, 66], "Em7": [40, 47, 50, 55, 59, 64], "A5": [45, 52, 57], "Fmaj7": [53, 57, 60, 64], "Bm": [47, 54, 59, 62, 66], "Dsus": [50, 57, 62, 67], "G7hi": [59, 62, 65, 67], "third": [57, 61], "low3": [40, 43]}
def main():
    h = Hear(); bad = 0; late = []; off = []; right = extra = 0; N = 0; wrongs = {}
    for m in range(40, 81):
        for _ in range(4):
            x = np.concatenate([np.zeros(4410), string(m, 33075) + rng.normal(0, 2e-4, 33075)]); _, o = h(x); N += 1
            t = np.arange(len(o)) * 128 / FS * 1000 - 100; ok = (o[:, :, 2] > 0) & (abs(12 * np.log2(np.maximum(o[:, :, 0], 1) / hz(m))) < .5); w = np.flatnonzero(ok.any(1))
            if len(w): late.append((m, t[w[0]])); right += ok[len(o) // 2:].any(1).mean(); off += list(1200 * np.log2(o[len(o) // 2, ok[len(o) // 2], 0] / hz(m)))
            e = ((o[:, :, 2] > 0) & ~ok).sum(1).mean(); extra += e
            if e > .15: wrongs[m] = wrongs.get(m, 0) + 1
    late = np.array(late); print(f"single notes: right {100 * right / N:.1f} % of the time, wrong extra notes {extra / N:.3f}, tuning error {np.std(off):.1f} cents"); print("  heard after ms:", ", ".join(f"{a}: {np.median(late[abs(late[:, 0] - a) < 2.5, 1]):.0f} (worst {late[abs(late[:, 0] - a) < 2.5, 1].max():.0f})" for a in (42, 47, 52, 57, 64, 71, 78)), "| extras at", wrongs)
    single = 100 * right / N; Pc = Rc = Pn = Rn = 0; k = 0
    for name, ms in CH.items():
        a = np.zeros(4)
        for _ in range(8):
            _, o = h(np.concatenate([np.zeros(4410), strum(ms, 44100)])); o = o[-225:]; r = np.zeros(4)
            for row in o[::15]:
                g = np.round(69 + 12 * np.log2(row[row[:, 2] > 0, 0] / 440)).astype(int); G, T = set(g), set(ms); gc, tc = {x % 12 for x in G}, {x % 12 for x in T}
                r += [len(gc & tc) / max(1, len(gc)), len(gc & tc) / len(tc), len(G & T) / max(1, len(G)), len(G & T) / len(T)]
            a += r / len(o[::15])
        a /= 8; k += 1; Pc += a[0]; Rc += a[1]; Pn += a[2]; Rn += a[3]; print(f"  {name:6} note names right {100 * a[0]:3.0f} % found {100 * a[1]:3.0f} % | exact notes right {100 * a[2]:3.0f} % found {100 * a[3]:3.0f} %")
    print(f"chords: names right {100 * Pc / k:.0f} % found {100 * Rc / k:.0f} % | exact right {100 * Pn / k:.0f} % found {100 * Rn / k:.0f} %")
    _, o = h(rng.normal(0, 3e-4, FS)); print("silence with hiss:", (o[:, :, 2] > 0).sum(), "notes"); bad += (o[:, :, 2] > 0).sum() > 0
    bad += single < 93 or Pc / k < .9 or Rc / k < .85; print("FAIL" if bad else "ok"); return int(bad)
if __name__ == "__main__": sys.exit(main())
