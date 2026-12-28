# SPDX-License-Identifier: MIT
"""Compute the single-cycle waves of Masquerade and Night Shift: python tools/make_waves.py -> dsp/waves.h
Each wave comes in five sizes with fewer and fewer harmonics, so that high notes do not alias. No samples of real instruments."""
import numpy as np
from pathlib import Path
rng = np.random.default_rng(11); n = np.arange(1, 97.)
def bumps(*fs, base=200.): return sum(g * np.exp(-((n * base - f) / w) ** 2) for f, w, g in fs)
def bars(*d):                          # drawbars 16 5-1/3 8 4 2-2/3 2 1-3/5 1-1/3 1, written one octave down
    a = np.zeros(96)
    for h, v in zip((1, 3, 2, 4, 6, 8, 10, 12, 16), d): a[h - 1] += 10 ** ((v - 8) * 3 / 20) if v else 0
    return a
rough = lambda s: np.exp(rng.normal(0, s, 96))
W = {
 "sine": (n == 1) * 1., "saw": 1 / n, "square": (n % 2) / n, "pulse": abs(np.sin(np.pi * n * .22)) / n, "tri": (n % 2) / n ** 2,
 "o_jazz": bars(8, 8, 8, 0, 0, 0, 0, 0, 0), "o_full": bars(8, 8, 8, 8, 8, 8, 8, 8, 8), "o_soul": bars(8, 6, 8, 8, 0, 0, 0, 0, 4), "o_combo": bars(6, 0, 8, 7, 0, 6, 0, 0, 5) + .12 * (n % 4 == 2) / n,
 "o_flute": bars(5, 0, 8, 3, 1, 2, 0, 0, 0), "o_pipe": bars(7, 3, 8, 8, 6, 7, 3, 5, 6) + .1 / n * (n % 2 == 0), "reed": rough(.25) / n ** .8 * (1 + 2 * np.exp(-((n - 5) / 3) ** 2)) * np.exp(-n / 26),
 "violin": rough(.35) / n ** .95 * (1 + bumps((900, 300, .7), (2900, 900, 1.6))), "cello": rough(.3) / n ** 1.05 * (1 + bumps((330, 160, .8), (1100, 400, .9))), "flute": np.exp(-(n - 1) * 1.25) + .32 * (n == 2) + .08 * (n == 3) + .004 / n,
 "glottis": 1 / n ** 1.25 * np.exp(-n / 60), "brass": n ** .35 * np.exp(-n / 7.5) + .1 / n, "tine": (n == 1) + .12 * (n == 2) + .05 * (n == 3) + .02 * (n == 7), "reedep": np.where(n % 2, 1 / n ** 1.6, .45 / n ** 1.5) * np.exp(-n / 18),
 "clav": abs(np.sin(np.pi * n * .11)) / n ** .75 * np.exp(-n / 40), "harpsi": abs(np.sin(np.pi * n * .13)) / n ** .45 * np.exp(-n / 34), "oboe": n ** .5 * np.exp(-((n - 3.5) / 3.6) ** 2) + .15 / n * np.exp(-n / 30), "hollow": (n % 2) / n ** 1.35 + .06 * ((n + 1) % 2) / n ** 1.2,
 "glass": (n == 1) + .3 * (n == 3) + .22 * (n == 6) + .13 * (n == 11) + .08 * (n == 17),
}
H = ["/* Made by tools/make_waves.py: do not edit. */", "#include <stdint.h>", "enum { " + ", ".join("W_" + k.upper() for k in W) + ", W_COUNT };", "#define WV_LEN 1984   /* 1024 + 512 + 256 + 128 + 64 samples: 96, 48, 24, 12, 6 harmonics */", "static const int16_t wv[W_COUNT][WV_LEN + 5] = {"]
for k, a in W.items():
    a = np.asarray(a, float); ph = rng.uniform(0, 2 * np.pi, 96) if k not in ("sine", "saw", "square", "pulse", "tri", "tine") else np.zeros(96); row = []; ref = None
    for l in range(5):
        L, top = 1024 >> l, 96 >> l; t = np.arange(L + 1) / L; m = np.arange(1, 97) <= top; fade = np.where(n > .7 * top, .5 + .5 * np.cos(np.pi * (n - .7 * top) / (.3 * top + 1)), 1.) if top > 6 else 1.
        y = ((a * m * fade)[:, None] * np.sin(2 * np.pi * n[:, None] * t + ph[:, None])).sum(0)
        if ref is None: ref = 9000 / np.sqrt(np.mean(y[:-1] ** 2)); ref = min(ref, 32000 / abs(y).max())
        row += list(np.clip(np.round(y * ref), -32767, 32767).astype(int))
    H.append("/* " + k + " */ {" + ",".join(map(str, row)) + "},")
Path(__file__).resolve().parent.parent.joinpath("dsp/waves.h").write_text("\n".join(H) + "\n};\n", newline="\n"); print(len(W), "waves,", len(W) * 1989 * 2 // 1024, "KB")
