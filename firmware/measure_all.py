"""Measure every effect and type on the pedal over USB, hands off. About a minute. Ends by giving the knobs back."""
import re, sys, time
from console import Console
c = Console()
def ask(x, need="ok"):
    r = c.ask(x, .12)
    for _ in range(8):
        if need in r: break
        r += c.read(.1)
    return r
def st():
    r = ask("status", "crashes="); g = lambda k: float(re.search(rf"\b{k}=(-?[\d.]+)", r)[1]); return dict(avg=float(re.search(r"load%=([\d.]+)", r)[1]), max=float(re.search(r"max%=([\d.]+)", r)[1]), late=int(g("late")), trip=int(g("tripped")), nan=int(g("nan")), crash=int(g("crashes")), fx="mode=fx" in r, name=re.search(r"effect=(\S+)", r)[1], n=int(g("out")), i=int(g("in")))
Z = lambda n: [round(100 * (i + .5) / n) for i in range(n)]
J = [("plate", 0, [70, 50, 50, 70, 90]), ("hall", 1, [70, 50, 50, 70, 90]), ("room", 2, [70, 50, 50, 70, 50]), ("spring", 3, [60, 50, 50, 70, 60])]
J += [(f"nebula {n}", 4, [w, 60, 90, 70, z]) for w in (60, 100) for n, z in zip(("strings", "organ", "stars", "rewind", "abyss", "wormhole", "shatter", "aurora"), Z(8))] + [("wow", 5, [60, 60, 60, 70, 80])]
J += [(f"drive {n}", 6, [70, 100, 40, 60, z]) for n, z in zip(("tape", "tube", "overdrive", "transistor", "distortion", "fuzz", "octave fuzz", "wavefolder"), Z(8))]
J += [(f"delay {n}", 7, [50, 50, 40, 60, z]) for n, z in zip(("digital", "tape", "bbd", "modulated", "multitap", "reverse", "ambient"), Z(7))]
J += [(f"mod {n}", 8, [60, 50, 50, 50, z]) for n, z in zip(("chorus", "ensemble", "flanger", "phaser", "vibrato", "tremolo", "rotary", "ring"), Z(8))]
try:
    a0 = st(); t0 = time.time(); print("start:", a0); print(f"{'':20}switching max | running avg   max | held max | late")
    for n, m, k in J:
        b = st(); ask("test " + " ".join(map(str, [m] + k))); time.sleep(.35); sw = st(); time.sleep(.75); r = st(); h = None
        if m <= 4 or m == 8 and n in ("mod rotary", "mod phaser"): ask("hold 1"); time.sleep(.35); h = st(); ask("hold 0")
        e = h or r
        print(f"{n:20}{sw['max']:8.1f}      | {r['avg']:7.1f} {r['max']:7.1f}  | {h['max'] if h else 0:7.1f}  | {e['late'] - b['late']}" + ("" if r["fx"] else "   GAVE UP"), flush=True)
        if not r["fx"]: ask("mode fx")
    e = st(); print("end:", e, f"block rate {(e['n'] - a0['n']) / (time.time() - t0):.1f}/s (expect {44100 / 32:.1f}); in-out difference {e['i'] - e['n']}")
finally:
    ask("hold 0"); print("knobs given back:", ask("test off").strip().splitlines()[-1]); print(ask("crash", "none").strip().splitlines()[-1])
