# SPDX-License-Identifier: MIT
"""The app against a pretend pedal. Touches no USB device."""
import json, struct, sys, tempfile, types
from pathlib import Path
R = Path(__file__).resolve().parent.parent; sys.path[:0] = [str(R / "app"), str(R / "firmware")]
import pedal as P, sim_chip, jobs, links, shelf
from sim_chip import LOADER, Sim, rnd
P.LOADER_SHA = P.sha(LOADER); P.time.sleep = lambda s: None; bad = 0; T = Path(tempfile.mkdtemp())
def check(name, ok): global bad; print("ok  " if ok else "FAIL", name); bad += not ok
def stops(f):
    try: f()
    except (P.Stop, P.ScsiError) as e: return str(e) or "stopped"
quiet = lambda *a: None; real = jobs.run
jobs.run = lambda d, h, f, l, img=None, say=quiet: real(d, h, f, l, img, say)
FW = (R / "library/mini-universe-lab-1.0/firmware.bin").read_bytes()
# firmware files
check("the shipped firmware is accepted", jobs.load(R / "library/mini-universe-lab-1.0/firmware.bin") == ("firmware", FW))
for at in (0, 40, 0x200, 0x9000, 0x9D000): b = bytearray(FW); b[at] ^= 4; check(f"one wrong bit at {at:#x} is refused", stops(lambda: jobs.firmware(bytes(b))))
for n, b in (("empty", b""), ("cut short", FW[:-4096]), ("too long", FW + bytes(8192)), ("random", rnd.randbytes(len(FW))), ("odd size", FW[:-1])): check(f"{n} file refused", stops(lambda: jobs.firmware(b)))
(T / "blank.bin").write_bytes(b"\xff" * P.FLASH); check("a blank backup is refused", stops(lambda: jobs.load(T / "blank.bin")))
# back up, write, go back
seen = []; s = Sim(); before = bytes(s.flash); path = jobs.run(s, LOADER, T / "b", "original", FW, lambda t, part=None: seen.append((t, part)))
check("install: backed up first, firmware in place, nothing else touched", path.read_bytes() == before and s.flash[P.LO:P.LO + len(FW)] == FW and s.flash[:P.LO] == before[:P.LO] and s.flash[P.LO + len(FW):] == before[P.LO + len(FW):])
parts = [p for _, p in seen if p is not None]; check("progress only goes forward, 0 to 1", parts == sorted(parts) and parts[0] == 0 and parts[-1] == 1)
kind, img = jobs.load(path); P.time.strftime = lambda f, *_: "later"; jobs.run(s, LOADER, T / "b", "custom", img, quiet); check("the backup puts everything back", kind == "backup" and bytes(s.flash) == before)
s = Sim(); s.touched.clear(); P.time.strftime = lambda f, *_: "only"; jobs.run(s, LOADER, T / "b", "pedal"); check("back up only: writes nothing", not s.touched)
for k, v in (("key", 1), ("fid", 0x856013)): s = Sim(**{k: v}); check(f"wrong chip ({k}) refused before any write", stops(lambda: jobs.run(s, LOADER, T / "c", "x", FW)) and not s.touched)
s = Sim(flaky=.01); check("unsteady reading: no backup, so no write", stops(lambda: jobs.run(s, LOADER, T / "d", "x", FW)) and not s.touched)
s = Sim(stuck=0xA000); check("a failed write is reported", "0xa000" in (stops(lambda: jobs.run(s, LOADER, T / "e", "x", FW)) or ""))
check("flashing messages go back to normal afterwards", not hasattr(P, "print"))
# USB transport (macOS and Linux): a pretend disk that speaks Bulk-Only
usb = types.ModuleType("usb"); usb.core = types.ModuleType("usb.core"); usb.util = types.ModuleType("usb.util"); usb.util.dispose_resources = lambda d: None
class USBError(IOError):
    def __init__(s, t, errno): super().__init__(errno, t)
usb.core.USBError = USBError; keep = {k: sys.modules.get(k) for k in ("usb", "usb.core", "usb.util")}; sys.modules.update({"usb": usb, "usb.core": usb.core, "usb.util": usb.util})
class Usb:
    def __init__(s, chip): s.chip, s.c, s.data, s.st, s.stall, s.halts = chip, None, None, 0, False, 0
    def go(s, out=None):
        try: s.data = s.chip.execute(s.c[6], out, s.n, 5) if s.n or out is not None else s.chip.execute(s.c[6]); s.st = 0
        except P.ScsiError: s.st, s.data, s.stall = 1, b"", bool(s.n)
    def write(s, end, x, t):
        assert end == 2
        if s.c is None:
            s.c = struct.unpack("<4sIIBBB16s", x); assert s.c[0] == b"USBC" and s.c[5] == 16; s.n = s.c[2] if s.c[3] & 0x80 else 0
            if s.c[3] & 0x80 or not s.c[2]: s.go()
        else: assert len(x) == s.c[2]; s.go(x)
        return len(x)
    def read(s, end, n, t):
        assert end == 0x81
        if s.stall: s.stall = False; s.n = 0; raise USBError("pipe", 32)
        if s.n: s.n = 0; return s.data[:n]
        tag, s.c = s.c[1], None; return struct.pack("<4sIIB", b"USBS", tag, 0, s.st)
    def clear_halt(s, end): s.halts += 1
s = Sim(); before = bytes(s.flash); u = Usb(s); P.time.strftime = lambda f, *_: "usb"; path = jobs.run(links.UsbDisk(u, (2, 0x81)), LOADER, T / "u", "original", FW)
check("plain USB: backup and write are right", path.read_bytes() == before and s.flash[P.LO:P.LO + len(FW)] == FW and s.flash[:P.LO] == before[:P.LO]); check("plain USB: refused commands are cleared", u.halts > 0)
class Gone(Usb):
    def read(s, *a): raise USBError("no device", 19)
check("plain USB: unplugging is reported", "disconnected" in (stops(lambda: jobs.run(links.UsbDisk(Gone(Sim()), (2, 0x81)), LOADER, T / "g", "x")) or ""))
for m in (b"USBS" + bytes(9), b"XXXX" + bytes(9), b""): check("plain USB: a bad status is an error", stops(lambda: links.status_of(m, 7)))
for k, v in keep.items(): sys.modules.pop(k) if v is None else sys.modules.__setitem__(k, v)
# the helper process's side
s = Sim(); s.close = lambda: None; links.state = lambda: "flash"; links.open_disk = lambda: s; (T / "loader").write_bytes(LOADER); P.time.strftime = lambda f, *_: "job"
def helper(**k):
    (T / "log").write_text(""); (T / "job.json").write_text(json.dumps({"loader": str(T / "loader"), "folder": str(T / "h"), "label": "x", "log": str(T / "log"), **k})); c = jobs.helper_main(T / "job.json"); return c, json.loads((T / "log").read_text("utf8").splitlines()[-1])
fw = str(R / "library/mini-universe-lab-1.0/firmware.bin"); c, e = helper(image=fw, sha256=P.sha(FW)); check("helper: installs and reports the backup", c == 0 and e["end"] and Path(e["text"]).exists())
s.touched.clear(); c, e = helper(image=fw, sha256="0" * 64); check("helper: a swapped firmware file is refused", c == 1 and not e["end"] and not s.touched)
# the library
sh = shelf.Shelf(R / "library", T / "own", T / "b"); SHIPPED = len(sh.list()); check("library lists the shipped firmware, the one proven on a pedal first", SHIPPED >= 6 and sh.list()[0]["id"] == "mini-universe-lab-1.0" and sh.list()[0]["sha256"] == P.sha(FW)); check("the others say that they are untried", all(shelf.untried(e) for e in sh.list()[1:]))
for e in sh.list(): check(f"{e['id']} has its manual and cheat sheet", all((e["folder"] / n).exists() for n in ("manual.md", "cheatsheet.png")))
for e in sh.list(): b = (e["folder"] / "firmware.bin").read_bytes(); jobs.firmware(b); check(f"library: {e['id']} matches its checksum", P.sha(b) == e["sha256"])
new = {"id": "other-2.0", "name": "Other", "version": "2.0", "date": "2099-01-01", "sha256": P.sha(FW)}
def web(entry, body=FW):
    def get(n, most):
        if n == "index.json": return json.dumps({"format": 1, "firmware": [entry, {**entry, "id": "../evil"}, {"id": "x"}]}).encode()
        if n.endswith("firmware.bin"): return body
        if n.endswith("manual.md"): return b"# Other"
        raise OSError("404")
    return get
check("online: new firmware found, odd entries ignored", sh.look_online(web(new)) == 1 and len(sh.list()) == SHIPPED + 1 and sh.list()[0]["folder"] is None)
check("online: a wrong checksum is refused", stops(lambda: sh.download(new, web(new, FW[:-1] + b"x"))) and sh.list()[0]["folder"] is None)
sh.download(new, web(new)); check("online: downloaded with its manual", (sh.list()[0]["folder"] / "manual.md").read_text() == "# Other")
sh.remove("other-2.0"); check("removed again", not (T / "own/other-2.0").exists()); check("shipped firmware cannot be removed", stops(lambda: sh.remove("mini-universe-lab-1.0")))
check("a newer library format is refused", stops(lambda: shelf.entries({"format": 2}))); (T / "junk.bin").write_bytes(b"x" * 4096); check("adding junk is refused", stops(lambda: sh.add_file(T / "junk.bin")))
check("adding a known firmware finds it", sh.add_file(fw) == "mini-universe-lab-1.0"); check("backups are listed", len(sh.saved()) >= 3)
print(bad, "failures"); sys.exit(bad != 0)
