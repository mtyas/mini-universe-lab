"""Input level with the light dark: pass-through mode only blips it for 60 ms each second, and readings touching a blip are marked.
python quiet_log.py SECONDS out.csv    (time, peak, 1 = clean). Puts the pedal back to its effects at the end."""
import re, sys, time
from console import Console
c = Console(); T = float(sys.argv[1]); R = []; prev = None
print(c.ask("mode thru", .3).strip())
try:
    t0 = time.time()
    while time.time() - t0 < T:
        r = c.ask("status", .15); m = re.search(r"ms=(\d+) mode=(\w+)", r); p = re.search(r"in_peak=(\d+)", r)
        if not (m and p): continue
        ms = int(m[1])
        if prev is not None and m[2] == "thru":
            blip = (prev - 5) // 1000 != ms // 1000 or (prev - 5) % 1000 < 70 or ms % 1000 < 70
            R.append((time.time() - t0, int(p[1]), int(not blip)))
        prev = ms
finally:
    print(c.ask("mode fx", .3).strip())
open(sys.argv[2], "w").write("".join(f"{t:.2f},{v},{k}\n" for t, v, k in R))
print(len(R), "readings,", sum(k for *_, k in R), "clean")
