# SPDX-License-Identifier: MIT
"""Guided load test: turn the selector through all nine effects. Writes nothing to flash; ends in pass-through."""
import re, sys, time
from pathlib import Path
import console
FX = ["plate", "hall", "room", "spring", "nebula", "wow", "drive", "delay", "modulation"]
limit = float(sys.argv[1]) if len(sys.argv) > 1 else 240
NEED = 10; c = console.Console(); c.ask("mode fx"); got, cur, since, t0, log, lastpots = {}, None, 0, time.time(), [], None
print("Turn the selector to each position in turn and wait for 'ok, next'. Turning PARAM 3 meanwhile also tests the types.\n", flush=True)
try:
    while time.time() - t0 < limit and len([1 for v in got.values() if v["n"] >= NEED]) < 9:
        s = c.ask("status", .45); log.append(s)
        g = lambda k: re.search(re.escape(k) + r"([^\s]+)", s)
        if not g("effect=") or not g("max%="): continue
        e = g("effect=")[1]
        if g(" mode=")[1] != "fx": print("  too heavy: the pedal gave up on", cur, flush=True); got.setdefault(cur, dict(n=0, a=0, m=0, l=0, p="", tr=0))["tr"] = 1; c.ask("mode fx"); since = time.time(); continue
        late = int(g("late=")[1])
        if e != cur: cur, since, l0 = e, time.time(), late; print(f"{e} ...", flush=True); continue
        if time.time() - since < 1.5: l0 = late; continue          # changing over clears memory; not what is measured here
        v = got.setdefault(e, dict(n=0, a=0, m=0, l=0, p="", tr=0)); v["n"] += 1; v["a"] = max(v["a"], float(g("load%=")[1])); v["l"] += late - l0; l0 = late
        if float(g("max%=")[1]) > v["m"]: v["m"], v["p"] = float(g("max%=")[1]), g("pots=")[1]
        if v["n"] == NEED: print(f"   ok, next ({sum(x['n'] >= NEED for x in got.values())} of 9)", flush=True)
finally: c.ask("mode thru"); end = c.ask("status", .6) + c.ask("crash")
print("\neffect      average%  worst block%  late blocks  knobs at worst")
for e in FX:
    if e in got: v = got[e]; print(f"{e:11} {v['a']:7.1f}  {v['m']:11.1f}  {v['l']:11}  {v['p']}{'  GAVE UP' if v['tr'] else ''}")
    else: print(f"{e:11} not measured")
print("\n" + end.strip()); Path(__file__).with_name("measure.log").write_text("\n".join(log), encoding="utf8")
