"""pedal.py against a simulated chip: NOR flash rules, wrong devices, flaky reads, failed writes."""
import random, struct, sys, tempfile
from pathlib import Path
import pedal as P
from sim_chip import LOADER, Sim, rnd
P.LOADER_SHA = P.sha(LOADER)
bad = 0
def check(name, ok): global bad; print("ok  " if ok else "FAIL", name); bad += not ok
def stops(f):
    try: f()
    except P.Stop as e: return str(e)
print_ = print; P.print = lambda *a, **k: None; P.time.sleep = lambda s: None
def ready(**k): s = Sim(**k); p = P.Pedal(s); p.start(LOADER); return s, p
tmp = Path(tempfile.mkdtemp())
s, p = ready(); before = bytes(s.flash); P.backup(p, tmp / "a.bin"); saved = (tmp / "a.bin").read_bytes()
check("backup equals the flash and changes nothing", saved == before == bytes(s.flash) and not s.touched)
check("backup never overwrites a file", stops(lambda: P.backup(p, tmp / "a.bin")))
s2, p2 = ready(flaky=.01); check("unstable readings are not saved", stops(lambda: P.backup(p2, tmp / "b.bin")) and not (tmp / "b.bin").exists())
s2, p2 = ready(); s2.flash[:] = b"\xff" * P.FLASH; check("blank reading is not saved", stops(lambda: P.backup(p2, tmp / "c.bin")))
check("wrong chip key refused", stops(lambda: ready(key=0x1234))); check("wrong flash id refused", stops(lambda: ready(fid=0x856013)))
check("wrong loader refused", stops(lambda: P.Pedal(Sim()).start(LOADER[:-1] + b"x")))
img = bytearray(before[P.LO:P.HI]); img[0x5000:0x9000] = rnd.randbytes(0x4000); img = bytes(img); P.write(p, img, saved)
check("write: image in place, rest untouched, only 4 sectors rewritten", s.flash[P.LO:P.HI] == img and s.flash[:P.LO] == before[:P.LO] and s.flash[P.HI:] == before[P.HI:] and len(s.touched) == 4)
P.write(p, saved[P.LO:P.HI], saved); check("restoring the backup gives the original flash", bytes(s.flash) == before)
other = bytearray(saved); other[5] ^= 1; s.touched.clear()
check("backup from another pedal refused before any write", stops(lambda: P.write(p, img, bytes(other))) and not s.touched)
check("boot area and settings area refused", all(stops(lambda a=a: p.write_sector(a, b"\0" * 4096)) for a in (0, 0x3000, 0xA3000, 0x4001)) and not s.touched)
check("no write without the device checks", stops(lambda: P.Pedal(Sim()).write_sector(0x4000, b"\0" * 4096)))
s3, p3 = ready(stuck=0xA000); b3 = bytes(s3.flash); m = stops(lambda: P.write(p3, rnd.randbytes(0x9F000), b3)); check("a sector that will not take is reported", m and "0xa000" in m)
for n, b in (("long", b"\0" * 0xA0000), ("odd", b"\0" * 5000), ("empty", b"")): (tmp / n).write_bytes(b); check(f"{n} image refused", stops(lambda: P.image(tmp / n)))
s4, p4 = ready(drop=.02); b4 = bytes(s4.flash); P.backup(p4, tmp / "d.bin"); check("backup survives occasional USB errors", (tmp / "d.bin").read_bytes() == b4 and not s4.touched)
s4.drop = .005; P.write(p4, img, b4); check("write survives occasional USB errors", s4.flash[P.LO:P.HI] == img and s4.flash[:P.LO] == b4[:P.LO] and s4.flash[P.HI:] == b4[P.HI:])
s5, p5 = ready(hole=0x9A200); m = stops(lambda: P.backup(p5, tmp / "e.bin")); check("a spot that never reads is named, nothing saved", m and "0x9a200" in m and not (tmp / "e.bin").exists())
s6, p6 = ready(); s6.ram = {}; p7 = P.Pedal(s6); p7.start(LOADER); check("second run finds the helper already running", p7.ready and not s6.ram)
print(bad, "failures"); sys.exit(bad != 0)
