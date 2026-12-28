# SPDX-License-Identifier: MIT
"""What the app does to a pedal: always a full backup first, then the write, then a check of every byte.
The protocol and every safety check are firmware/pedal.py; nothing here can widen what it allows."""
import hashlib, json, os, re, struct, time, urllib.request
from pathlib import Path
import pedal as P
LOADER_URL = "https://raw.githubusercontent.com/kagaimiq/jl-uboot-tool/adb3f18889e88ac512ce0a3c4d8cc3d3cb30696a/data/loaderblobs/usb/wl82loader.bin"

def loader(folder):
    """The small helper that runs in the pedal's RAM. Fetched once from its own project, never accepted unless its checksum matches."""
    f = Path(folder) / "wl82loader.bin"
    if f.exists() and P.sha(f.read_bytes()) == P.LOADER_SHA: return f
    try: b = urllib.request.urlopen(LOADER_URL, timeout=30).read(1 << 20)
    except OSError as e: raise P.Stop(f"could not download the flashing helper ({e}). The first use needs an internet connection")
    if P.sha(b) != P.LOADER_SHA: raise P.Stop("the downloaded flashing helper is not the expected file: not used")
    f.parent.mkdir(parents=True, exist_ok=True); f.write_bytes(b); return f

def decode(area):
    out = bytearray(area)
    for o in range(0, len(out), 32):
        k = (P.KEY ^ (o >> 2)) & 0xFFFF
        for i in range(o, min(o + 32, len(out))): out[i] ^= k & 255; k = ((k << 1) ^ (0x1021 if k & 0x8000 else 0)) & 0xFFFF
    return bytes(out)
def firmware(data):
    """Refuse anything that is not a complete, undamaged Mini Universe application image."""
    if not data or len(data) % P.SECTOR or P.LO + len(data) > P.HI: raise P.Stop("this file is not a Mini Universe firmware (wrong size)")
    d = decode(data)
    def record(o, name):
        r = d[o:o + 32]; crc, body, off, size = struct.unpack("<HHII", r[:12])
        if r[16:].split(b"\0")[0] != name or P.crc16(r[2:]) != crc: raise P.Stop("this file is not a Mini Universe firmware, or it is damaged")
        return body, off, size
    body, off, size = record(0, b"app_area_head")
    if off != 0x2000120 or not 0x120 < size <= len(d) or P.crc16(d[32:size]) != body: raise P.Stop("this firmware file is damaged")
    body, off, size = record(32, b"app.bin")
    if off != 0x120 or off + size > len(d) or P.crc16(d[off:off + size]) != body: raise P.Stop("this firmware file is damaged")
    return data
def from_backup(data):
    if not P.plausible(data): raise P.Stop("this file is not a full backup of a pedal")
    return data[P.LO:P.HI]
def load(path):
    """-> (kind, the bytes to write). A 1 MiB file is a backup, anything else must be a firmware."""
    b = Path(path).read_bytes()
    return ("backup", from_backup(b)) if len(b) == P.FLASH else ("firmware", firmware(b))

def run(dev, helper, folder, label, img=None, say=print):
    """Back up, then write img if given. Returns the backup's path. say(text, part) with part 0..1 or None."""
    spans = [(0, .18), (.18, .36), (.36, .5), (.85, 1)] if img is not None else [(0, .5), (.5, 1)]; at = [-1]     # each full reading's share of the bar
    def hear(*a, **k):
        t = " ".join(str(x) for x in a).strip(); m = re.fullmatch(r"(\d+) KiB", t); w = re.match(r"(\d+)/(\d+) written", t)
        if m:
            k_ = int(m[1]) / 1024
            if k_ == 0: at[0] = min(at[0] + 1, len(spans) - 1)
            a_, b_ = spans[at[0]]; say(None, a_ + (b_ - a_) * k_)
        elif w: say(t, .5 + .35 * int(w[1]) / int(w[2]))
        else: say(t, None)
    old = getattr(P, "print", None); P.print = hear
    try:
        p = P.Pedal(dev); p.start(helper)
        name = f"mini-universe-{label}-{time.strftime('%Y%m%d-%H%M%S')}.bin"; path = Path(folder) / name
        say("Backing up the whole pedal (read twice and compared)", 0); P.backup(p, path)
        if img is not None: say("Writing", None); P.write(p, img, path.read_bytes())
        say("Finished", 1); return path
    finally:
        if old is None: del P.print
        else: P.print = old

def helper_main(jobfile):
    """The part that runs with administrator rights. Reports into a log file the window reads."""
    import links
    job = json.loads(Path(jobfile).read_text("utf8")); log = open(job["log"], "a", encoding="utf8")
    def say(text, part=None): log.write(json.dumps({"text": text, "part": part}) + "\n"); log.flush()
    def end(ok, text): log.write(json.dumps({"end": ok, "text": text}) + "\n"); log.flush()
    try:
        img = None
        if job.get("image"):
            img = load(job["image"])[1]
            if hashlib.sha256(img).hexdigest() != job["sha256"]: raise P.Stop("the firmware file changed after you chose it")
        if links.state() != "flash": say("Restarting the pedal in flash mode"); links.enter()
        dev = links.open_disk()
        try: path = run(dev, Path(job["loader"]).read_bytes(), job["folder"], job["label"], img, say)
        finally: dev.close()
        if job.get("uid") is not None and os.name == "posix" and os.geteuid() == 0:
            for f in (path, path.parent): os.chown(f, job["uid"], job["gid"])
        end(True, str(path)); return 0
    except (P.Stop, P.ScsiError, OSError) as e: end(False, str(e)); return 1
    except Exception as e: end(False, f"unexpected problem: {type(e).__name__}: {e}"); return 1
