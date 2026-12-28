# SPDX-License-Identifier: MIT
"""Folded overtones: Furnace beside the Drive of firmware 1, same notes, same settings."""
import numpy as np, test_furnace as F
from test_dsp import Mu, FS, db
N = 65536; u = Mu()
def dirt(f0):
    f = round(f0 * N / FS); t = np.arange(3 * N) / N; Y = F.spec(u.run(.3 * np.sin(2 * np.pi * f * t))[-N:]); keep = np.zeros(len(Y), bool); keep[:300] = 1
    for h in np.arange(0, FS / 2 / f0 + 1): keep[max(0, int(h * f) - 8):int(h * f) + 9] = 1
    return round(db(Y[~keep].max() / Y.max()))
for f0 in (220, 880, 3517):
    a = []; b = []
    for i in range(8): u.l.sim_set(0); u.knobs([.7, 1, .5, .9, (i + .5) / 8]); u.l.sim_mode(6); u.run(np.zeros(9000)); a.append(dirt(f0))
    for g in range(8): F.setup(u, g, [.7, 0, .5, .9, {6: 1, 7: 0}.get(g, .5)]); b.append(dirt(f0))
    print(f0, "Hz\n  Drive   ", dict(zip("tape tube over trans dist fuzz oct fold".split(), a)), "\n  Furnace ", dict(zip(F.NAMES, b)))
