"""Does the light tell on from bypassed? Uses quiet_raw_6.csv, recorded with the light dark except for short flickers, so it holds
both what the input hears by itself and what it hears of a flicker. (Recordings 1-5 were made with the light dimmed, which leaked
into the input; they say nothing about this method.)"""
import random, subprocess, sys
from pathlib import Path
H = Path(__file__).parent; exe = H.parent / "build/test_light.exe"
subprocess.run([sys.executable, "-m", "ziglang", "cc", "-O1", "-Wall", "-Wextra", "-o", str(exe), str(H / "test_light.c")], check=True)
def light(rows):
    o = subprocess.run([str(exe)], input="\n".join(f"{int(a)} {int(b)}" for a, b in rows), capture_output=True, text=True).stdout.split()
    return [int(x) for x in o[:-1]], int(o[-1])
R = [(float(a), int(b), int(c)) for a, b, c in (l.split(",") for l in (H / "quiet_raw_6.csv").read_text().split())]
near = lambda t, c: min((r for r in R if r[2] == c), key=lambda r: abs(r[0] - t))[1]
fails = 0
def check(ok, text):
    global fails; fails += not ok; print("ok  " if ok else "FAIL", text)
# 1. the recording as it was
L, n = light([(near(i / 20, 1), near(i / 20, 0)) for i in range(3600)])
for a, b, want in ((0, 32, 0), (32, 60, 1), (60, 94.5, 0), (94.5, 141, 1), (141, 180, 0)):
    q = L[int(a * 20):int(b * 20)]; first = q.index(want) / 20 if want in q else 99; wrong = sum(x != want for x in q[int(first * 20):]) / 20
    check(first < 7 and wrong == 0, f"as recorded {a}-{b} s {'on      ' if want else 'bypassed'}: right after {first} s, wrong later for {wrong} s")
# 2. the same readings in random order, 40 long runs
seg = {"bypassed": [(0, 29), (61, 93), (142, 180)], "resting": [(35, 39), (51, 59)], "handling": [(39, 51)], "playing": [(97, 125)]}
pool = {k: [[v for t, v, c in R if c == w and any(a <= t < b for a, b in s)] for w in (1, 0)] for k, s in seg.items()}
def run(rng, kind, sec):
    out = []
    for _ in range(int(sec / .15)): out += [(rng.choice(pool[kind][0]), rng.choice(pool[kind][1]))] * 3
    return out
bad = {}; total = {}; late = {}
for k in range(40):
    rng = random.Random(k); plan = [("resting", 1, 20), ("bypassed", 0, 60), ("resting", 1, 20), ("handling", 1, 20), ("playing", 1, 10), ("bypassed", 0, 60), ("playing", 1, 10), ("resting", 1, 20)]; rows = []; marks = []
    for kind, want, sec in plan: marks.append((len(rows), kind, want)); rows += run(rng, kind, sec)
    L, n = light(rows); prev = None
    for (a, kind, want), b in zip(marks, [m[0] for m in marks[1:]] + [len(rows)]):
        q = L[a:b]; f = q.index(want) if want in q else len(q); bad[kind] = bad.get(kind, 0) + sum(x != want for x in q[f:]); total[kind] = total.get(kind, 0) + len(q)
        if prev is not None and prev != want: late.setdefault(kind, []).append(f / 20)
        prev = want
for k in bad: check(100 * bad[k] / total[k] < 2, f"shuffled, {k}: wrong {100 * bad[k] / total[k]:.2f} % of the time" + (f", right after {sorted(late[k])[len(late[k]) // 2]:.1f} s, at worst {max(late[k]):.1f} s" if k in late else ""))
# 3. notes ringing out: as loud with the flicker as without
rng = random.Random(5)
for half in (.5, 1, 1.5, 2, 3, 5, 8):
    v = [max(400000 * .5 ** (i / 20 / half), 1500) for i in range(1800)]; L, n = light([(x * rng.uniform(.85, 1.15), max(x * rng.uniform(.85, 1.15), 2000)) for x in v])
    check(0 not in L, f"chord halving every {half} s: dark for {L.count(0) / 20} s, {n} test flickers")
L, n = light(run(rng, "resting", 300)); check(0 not in L, f"five minutes on without playing: dark for {L.count(0) / 20} s, {n} test flickers")
print(fails, "failures"); sys.exit(fails > 0)
