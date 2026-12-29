# SPDX-License-Identifier: MIT
"""Fill library/ from the built firmwares: firmware.bin, cheatsheet.png (384 dots wide, for a label printer) and index.json.
Run tools/test_all.py first. Names come from the plugin, so both always say the same. 1.0 of the Lab firmware is left as it is.
The manuals are written by hand; this checks that they name every position, knob and choice."""
import hashlib, json, re, sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
R = Path(__file__).resolve().parent.parent; L = R / "library"; C = (R / "plugin/mu_clap.c").read_text("utf8"); W = 384
def table(name):
    """a C table of strings as nested lists"""
    s = C[C.index(name + "["):]; s = s[s.index("= {") + 2:]; s = s[:s.index("};") + 1]; return json.loads(s.replace("{", "[").replace("}", "]"))
FX, KN, ZN, Z4, Z5 = table("FX2"), table("KN2"), table("ZN2"), table("Z4"), table("Z5")
E3 = ["Even - lopsided", "New - worn", "Small - big", "Soft - hard", "Small - big", "Full - dying", "Octave below - fuzz - octave above", "Still - moving", "Little - total"]
T4 = ["Notes swap, turn, stutter, heal", "Three voices, one after another", "Three copies drift apart", "Slow, backwards, swelling", "Restless, an octave up", "Darker, dustier, full of holes", "Notes lead to other notes", "Play hard for a storm", "Answers backwards when you stop"]
UNTRIED = "Not yet tried on a pedal; passes our tests in simulation"
SETS = [("masquerade", "Masquerade", "Your guitar plays organs, strings, keys, bells and synths, chords included", ["8 Arp: A past noon keeps playing", "9 Cosmos: A almost full = endless"]),
    ("night", "Night Shift", "A band that follows your tempo and chords: drums, bass and keys in nine styles", ["Tempo fully left = follows you", "Band: drums / + bass / + keys", "2 s of silence = the band stops"]),
    ("furnace", "Furnace", "Nine kinds of saturation, from velvet tube to wreckage, with an adjustable noise gate", ["Gate fully left = off", "Level noon = as loud as the guitar", "No mix: always the full effect"]),
    ("terrarium", "Terrarium", "A living looper: your phrases repeat, mutate and die", ["Play, then stop: it comes alive", "Life almost full = for ever", "C fully left = an exact loop"]),
    ("matter", "Matter", "Your guitar makes real things ring: strings, metal, glass, pipes, skins, ice and wind", ["Strings, metal, glass, pipes and", "drums tune to the notes you play"])]
def font(n, w): f = ImageFont.truetype("bahnschrift.ttf", n); f.set_variation_by_axes([w, 100]); return f
def sheet(i, title, foot, out):
    im = Image.new("1", (W, 3000), 1); d = ImageDraw.Draw(im); big, mid, sm = font(34, 700), font(20, 700), font(17, 600)
    def mark(x, y, r, t, f, ink): d.ellipse((x - r, y - r, x + r, y + r), fill=ink); d.text((x, y + 1), t, font=f, fill=1 - ink, anchor="mm")
    d.rectangle((0, 0, W, 78), fill=0); a, _, b = title.upper().partition(" ")
    if b: d.text((10, 21), a, font=font(30, 700), fill=1, anchor="lm"); d.text((10, 54), b, font=font(30, 700), fill=1, anchor="lm")
    else: d.text((8, 39), a, font=font(25, 700), fill=1, anchor="lm")
    for t, x, y in (("A", 222, 22), ("B", 330, 22), ("C", 200, 57), ("D", 276, 57), ("E", 352, 57)): mark(x, y, 16, t, mid, 1)
    y = 82; X = (42, 117, 192, 266, 341); same = all(k == KN[i][0] for k in KN[i][1:]) # one row of knob names is enough when they are the same everywhere
    share = [len({k[c] for k in KN[i]}) == 1 for c in range(5)]; many = max(set(k[2] for k in KN[i]), key=[k[2] for k in KN[i]].count)
    for x, t in zip(X, "ABCDE"): mark(x, y + 11, 10, t, sm, 0)
    y += 24; one = same or i in (2, 3)
    def row(k):
        nonlocal y
        for x, t in zip(X, k): d.text((x, y + 9), t, font=sm if d.textlength(t, sm) < 78 else font(14, 600), fill=0, anchor="mm")
        y += 20
    def wrap(t, x0=6):
        nonlocal y
        line = ""
        for w in t.split(" "):
            if d.textlength(line + " " + w, sm) > W - 8 - x0 and line: d.text((x0, y + 9), line, font=sm, fill=0, anchor="lm"); y += 18; line = w; x0 = 26
            else: line = (line + " " + w).strip()
        d.text((x0, y + 9), line, font=sm, fill=0, anchor="lm"); y += 19
    if one: row([KN[i][0][0], KN[i][0][1], many, KN[i][0][3], KN[i][0][4] if share[4] else "see below"])
    if i == 3: wrap("E = " + ", ".join(Z4))
    for p in range(9):
        d.line((0, y + 1, W, y + 1), fill=0); y += 5; d.rectangle((0, y, 20, y + 19), fill=0); d.text((10, y + 10), str(p + 1), font=mid, fill=1, anchor="mm"); d.text((26, y + 10), FX[i][p].upper(), font=mid, fill=0, anchor="lm")
        k = KN[i][p]; more = f"E {k[4]}" if i == 2 else f"C {k[2]}" if i == 3 and k[2] != many else ""
        if more: d.text((W - 6, y + 10), more, font=sm, fill=0, anchor="rm")
        y += 23
        if not one: row(k)
        if i in (0, 1): wrap("E = " + ", ".join(ZN[i][p]))
        elif i == 2: wrap(E3[p])
        elif i == 3: wrap(T4[p])
        elif i == 4: wrap("E = " + ", ".join(Z5[p]))
    y += 2; h = y + 6 + 20 * len(foot); d.rectangle((0, y, W, h), fill=0)
    for t in foot: d.text((W // 2, y + 13), t, font=sm, fill=1, anchor="mm"); y += 20
    im.crop((0, 0, W, h)).save(out, optimize=True)
if __name__ == "__main__":
    old = json.loads((L / "index.json").read_text("utf8"))["firmware"]; new = [e for e in old if e["id"].startswith("mini-universe-lab")]; bad = 0
    for i, (key, name, summary, foot) in enumerate(SETS):
        n = f"{name.lower().replace(' ', '-')}-1.0"; d = L / n; b = (R / f"build/fw/mu_{key}.bin").read_bytes(); (d / "firmware.bin").write_bytes(b); sheet(i, name, foot, d / "cheatsheet.png")
        new.append({"id": n, "name": name, "version": "1.0", "date": "2026-12-29", "summary": summary, "tested": UNTRIED, "sha256": hashlib.sha256(b).hexdigest()})
        m = (d / "manual.md").read_text("utf8"); want = [*FX[i], *(t for k in KN[i] for t in k), *(t for p in (ZN[i] if i < 2 else Z5 if i == 4 else [Z4] if i == 3 else []) for t in p)]
        miss = {t for t in want if t.lower() not in m.lower()}; bad += bool(miss); print(n, Image.open(d / "cheatsheet.png").size, "the manual lacks " + ", ".join(sorted(miss)) if miss else "ok")
    (L / "index.json").write_text(json.dumps({"format": 1, "firmware": new}, indent=2) + "\n", "utf8", newline="\n"); sys.exit(bad)
