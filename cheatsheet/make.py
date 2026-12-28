"""8 cm sticker for a 384-dot (48 mm, 203 dpi) thermal printer: 384 x 640 dots, pure black and white."""
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont
W, H = 384, 640; im = Image.new("1", (W, H), 1); d = ImageDraw.Draw(im); d.fontmode = "1"
def F(size, wght=600, wdth=80):
    f = ImageFont.truetype("C:/Windows/Fonts/bahnschrift.ttf", size); f.set_variation_by_axes([wght, wdth]); return f
B, N, S = F(20, 700, 95), F(17, 600, 90), F(16, 600, 98)
def t(x, y, s, f, a="la", fill=0): d.text((x, y), s, font=f, anchor=a, fill=fill)
L, R = 6, W - 6; CX = [L + (R - L) * (2 * i + 1) // 10 for i in range(5)]
# header: title and the knobs as they sit on the pedal
d.rectangle((0, 0, W, 78), fill=0)
t(L + 4, 8, "MINI", F(28, 700, 100), fill=1); t(L + 4, 36, "UNIVERSE", F(28, 700, 100), fill=1)
for x, y, c in ((222, 22, "A"), (330, 22, "B"), (200, 57, "C"), (276, 57, "D"), (352, 57, "E")):
    d.ellipse((x - 16, y - 16, x + 16, y + 16), fill=1); t(x, y + 1, c, F(24, 700, 100), "mm")
y = 83
for x, c in zip(CX, "ABCDE"): d.ellipse((x - 9, y, x + 9, y + 18), fill=0); t(x, y + 10, c, F(17, 700, 100), "mm", 1)
y += 22
ROWS = [("PLATE", "Decay Mix Pre-delay Tone Movement", []), ("HALL", "Decay Mix Pre-delay Tone Movement", []), ("ROOM", "Decay Mix Distance Tone Size", []),
 ("SPRING", "Decay Mix Tension Tone Drip", []), ("NEBULA", "Sustain Mix Motion Colour WORLD", ["E = Strings, Organ, Stars, Rewind, Abyss,", "Wormhole, Shatter, Aurora. A full = endless"]),
 ("WOW & FLUTTER", "Wow Tape_drive Flutter Tone Random", []),
 ("DRIVE", "Drive Blend Level Tone TYPE", ["E = Tape, Tube, Overdrive, Transistor,", "Distortion, Fuzz, Octave fuzz, Wavefolder"]),
 ("DELAY", "Repeats Mix Time D* TYPE", ["E = Digital (tone), Tape (age), BBD (grit),", "Modulated (movement), Multitap (pattern),", "Reverse (tone), Ambient (smear)"]),
 ("MODULATION", "Depth Mix Rate D* TYPE", ["E = Chorus (feedback), Ensemble (shimmer),", "Flanger (feedback), Phaser (feedback),", "Vibrato (drift), Tremolo (shape),", "Rotary (horn drive), Ring mod (tone)"])]
for i, (name, knobs, extra) in enumerate(ROWS, 1):
    d.line((0, y, W, y)); y += 2
    d.rectangle((0, y + 1, 20, y + 17), fill=0); t(10, y + 10, str(i), F(18, 700, 100), "mm", 1); t(26, y + 9, name, B, "lm")
    y += 18
    for x, k in zip(CX, knobs.split()): t(x, y + 8, k.replace("_", " "), N, "mm")
    y += 17
    for e in extra: t(L + (0 if e[2] == "=" else 22), y + 7, e, S, "lm"); y += 15
    y += 1
d.rectangle((0, y, W, H), fill=0); print("free for footer", H - y)
m = (y + H) // 2; t(W // 2, m - 8, "* D does what is in brackets", S, "mm", 1); t(W // 2, m + 8, "Light on = effect running", S, "mm", 1)
im.save(Path(__file__).with_name("mini-universe-sticker.png"), dpi=(203.2, 203.2)); im.convert("L").resize((W * 2, H * 2), 0).save(Path(__file__).parent.parent / "build" / "sticker_x2.png")
