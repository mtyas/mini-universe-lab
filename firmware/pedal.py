# SPDX-License-Identifier: MIT
"""Mini Universe flash access on Windows, through the chip's own USB flash mode ("WL82 UBOOT1.00" disk).
Protocol and safety checks follow Muni's tools/uboot_flash.py (MIT); the disk access is new.

  find               list flash-mode disks; opens nothing
  backup FILE        read the whole 1 MiB twice, compare, save. Never erases or writes flash
  check IMAGE        check an image file; touches no device
  write IMAGE --backup FILE --confirm SHA256-of-image
                     write the application area only, each sector read back and compared
Only [0x4000, 0xA3000) can ever be erased or written. There is no option to widen that or skip a check."""
import argparse, ctypes, hashlib, json, struct, subprocess, sys, time
from ctypes import wintypes as W
from pathlib import Path

HERE = Path(__file__).resolve().parent
LOADER_AT, LOADER_SHA = 0x1C02000, "d41da6126760c9d66660bcc0cac8d27d221806c5e369a8036921efe68dca5376"
SECTOR, IO, FLASH = 0x1000, 512, 1 << 20
LO, HI, KEY = 0x4000, 0xA3000, 0x980F
MAGIC = bytes.fromhex("c3cfc0e8ced2b0aec4e3a3acd3f1c1d6")

class Stop(Exception): pass
class ScsiError(Exception): pass

def crc16(data, crc=0):
    for b in data:
        crc ^= b << 8
        for _ in range(8): crc = ((crc << 1) ^ 0x1021 if crc & 0x8000 else crc << 1) & 0xFFFF
    return crc
def cipher(data):
    crc, out = crc16(b"\xff\xff", 0xFFFF), bytearray(data)
    for i in range(len(out)):
        crc = crc16(MAGIC[i % 16:i % 16 + 1], crc); out[i] ^= crc & 0xFF
    return bytes(out)
def sha(b): return hashlib.sha256(b).hexdigest()

class SPTD(ctypes.Structure):
    _fields_ = [("Length", W.USHORT), ("ScsiStatus", ctypes.c_ubyte), ("PathId", ctypes.c_ubyte), ("TargetId", ctypes.c_ubyte), ("Lun", ctypes.c_ubyte),
                ("CdbLength", ctypes.c_ubyte), ("SenseInfoLength", ctypes.c_ubyte), ("DataIn", ctypes.c_ubyte), ("DataTransferLength", W.ULONG),
                ("TimeOutValue", W.ULONG), ("DataBuffer", ctypes.c_void_p), ("SenseInfoOffset", W.ULONG), ("Cdb", ctypes.c_ubyte * 16)]
class SPTDS(ctypes.Structure): _fields_ = [("s", SPTD), ("sense", ctypes.c_ubyte * 32)]

class Disk:
    def __init__(self, path):
        self.k = ctypes.WinDLL("kernel32", use_last_error=True)
        self.k.CreateFileW.restype = W.HANDLE
        self.k.CreateFileW.argtypes = [W.LPCWSTR, W.DWORD, W.DWORD, ctypes.c_void_p, W.DWORD, W.DWORD, W.HANDLE]
        self.k.DeviceIoControl.argtypes = [W.HANDLE, W.DWORD, ctypes.c_void_p, W.DWORD, ctypes.c_void_p, W.DWORD, ctypes.POINTER(W.DWORD), ctypes.c_void_p]
        self.k.CloseHandle.argtypes = [W.HANDLE]
        self.h = self.k.CreateFileW(path, 0xC0000000, 3, None, 3, 0, None)
        if self.h == W.HANDLE(-1).value:
            e = ctypes.get_last_error()
            raise Stop(f"cannot open {path}: {ctypes.FormatError(e)}" + (" (needs an administrator window)" if e == 5 else ""))
    def execute(self, cdb, out=None, n=0, timeout=5):
        ln = len(out) if out is not None else n
        raw = ctypes.create_string_buffer(ln + 64)                       # page-safe aligned buffer
        buf = (ctypes.addressof(raw) + 63) & ~63
        if out is not None: ctypes.memmove(buf, bytes(out), ln)
        p = SPTDS(); s = p.s
        s.Length, s.CdbLength, s.SenseInfoLength, s.SenseInfoOffset = ctypes.sizeof(SPTD), 16, 32, SPTDS.sense.offset
        s.DataIn, s.DataTransferLength, s.TimeOutValue, s.DataBuffer = (0 if out is not None else 1 if n else 2), ln, timeout, (buf if ln else None)
        s.Cdb[:] = cdb
        got = W.DWORD()
        if not self.k.DeviceIoControl(self.h, 0x4D014, ctypes.byref(p), ctypes.sizeof(p), ctypes.byref(p), ctypes.sizeof(p), ctypes.byref(got), None):
            raise ScsiError(ctypes.FormatError(ctypes.get_last_error()))
        if s.ScsiStatus: raise ScsiError(f"SCSI status {s.ScsiStatus:#x}, sense {bytes(p.sense[:18]).hex()}")
        return ctypes.string_at(buf, s.DataTransferLength) if n else b""
    def close(self): self.k.CloseHandle(self.h)

class Pedal:
    def __init__(self, dev): self.dev, self.ready = dev, False
    def cmd(self, op, args, out=None, n=0, timeout=5): return self.dev.execute((op.to_bytes(2, "big") + args).ljust(16, b"\xff"), out, n, timeout)
    def ask(self, op, args, timeout=5):
        d = self.cmd(op, args, None, 16, timeout)
        if len(d) != 16 or int.from_bytes(d[:2], "big") != op: raise ScsiError(f"command {op:04x}: bad answer {d.hex()}")
        return d[2:]
    def push(self, op, addr, data): self.cmd(op, struct.pack(">IHB", addr, len(data), 0) + crc16(data).to_bytes(2, "little"), out=data)
    def start(self, loader):
        if sha(loader) != LOADER_SHA: raise Stop("wrong loader file")
        try: key = self.key()                                           # still running from an earlier try?
        except ScsiError: key = None
        for o in range(0, len(loader) if key is None else 0, IO): self.push(0xFB06, LOADER_AT + o, loader[o:o + IO])   # RAM only
        for _ in range(3):
            if key is not None: break
            try: self.ask(0xFB08, struct.pack(">IH", LOADER_AT, 1))
            except ScsiError: pass                                                                # answer may be lost; the key proves it runs
            try: key = self.key()
            except ScsiError: pass
        if key is None: raise Stop("the loader did not start; power-cycle and try again")
        fid = int.from_bytes(self.ask(0xFC0A, b"")[2:6], "little")
        print(f"loader runs: chip key {key:#06x}, flash id {fid:#08x}", flush=True)
        if key != KEY: raise Stop(f"chip key is not {KEY:#06x}: this is not the expected pedal")
        if fid & 0xFF != 0x14: raise Stop("flash id is not the 1 MiB part; power-cycle and try again")
        self.ready = True
    def read(self, addr, n=IO):
        for i in range(6):                                              # reading again is harmless; backup() still compares two full readings
            try:
                d = self.cmd(0xFD05, struct.pack(">IH", addr, n), None, n)
                if len(d) == n: return d
                e = "short answer"
            except ScsiError as x: e = str(x).strip()
            print(f"  read at {addr:#x} failed ({e}), try {i + 1} of 6", flush=True); time.sleep(.3 * (i + 1))
        raise Stop(f"flash cannot be read at {addr:#x}: {e}")
    def key(self):
        a = self.ask(0xFC09, struct.pack(">I", 0xAC6900)); k = cipher(bytes([a[5], a[4]])); return k[0] | k[1] << 8
    def dump(self):
        out = bytearray()
        for a in range(0, FLASH, IO):
            out += self.read(a)
            if a % 0x20000 == 0: print(f"  {a // 1024} KiB", flush=True)
        return bytes(out)
    def write_sector(self, addr, data):
        if not self.ready or addr % SECTOR or len(data) != SECTOR or addr < LO or addr + SECTOR > HI: raise Stop(f"refused: sector {addr:#x}")
        for _ in range(3):
            try:
                self.ask(0xFB01, struct.pack(">I", addr), 10)
                for o in range(0, SECTOR, IO): self.push(0xFB04, addr + o, data[o:o + IO])
            except ScsiError as e: print(f"  sector {addr:#x}: {str(e).strip()}, starting this sector again", flush=True); time.sleep(.5); continue
            if b"".join(self.read(addr + o) for o in range(0, SECTOR, IO)) == data: return
        raise Stop(f"sector {addr:#x} reads back differently after 3 tries. Leave the pedal powered and connected")

def plausible(d):
    """A dump of this pedal: right size, not blank, not one block repeated."""
    return len(d) == FLASH and len({d[i:i + SECTOR] for i in range(0, HI, SECTOR)}) > 60 and d[:32] not in (b"\xff" * 32, b"\0" * 32)
def image(path):
    b = Path(path).read_bytes()
    if not b or len(b) % SECTOR or LO + len(b) > HI: raise Stop(f"{path}: not a whole number of 4 KiB sectors inside the application area")
    return b
def backup(p, path):
    path = Path(path)
    if path.exists(): raise Stop(f"{path} exists already; it is never overwritten")
    print("first reading"); a = p.dump(); print("second reading"); b = p.dump()
    if a != b: raise Stop(f"the two readings differ in {sum(x != y for x, y in zip(a, b))} bytes: nothing saved")
    if not plausible(a): raise Stop("the reading does not look like a pedal's flash: nothing saved")
    path.parent.mkdir(parents=True, exist_ok=True); path.write_bytes(a)
    if path.read_bytes() != a: raise Stop("the saved file differs from what was read")
    print(f"saved {path}, sha256 {sha(a)}")
def write(p, img, saved):
    if not plausible(saved): raise Stop("the backup file is not a full flash backup")
    now = p.dump()
    if now[:LO] != saved[:LO]: raise Stop("the boot area differs from the backup: this backup is not from this pedal")
    todo = [a for a in range(LO, LO + len(img), SECTOR) if now[a:a + SECTOR] != img[a - LO:a - LO + SECTOR]]
    print(f"{len(todo)} of {len(img) // SECTOR} sectors differ and will be written", flush=True)
    for i, a in enumerate(todo):
        p.write_sector(a, img[a - LO:a - LO + SECTOR])
        if i % 16 == 15: print(f"  {i + 1}/{len(todo)} written and verified", flush=True)
    end = p.dump()
    if end[LO:LO + len(img)] != img: raise Stop("final check: the application area is not the image. Leave the pedal powered and connected")
    if end[:LO] != now[:LO] or end[LO + len(img):] != now[LO + len(img):]: raise Stop("final check: something outside the image changed. Leave the pedal powered and connected")
    print("done: every byte checked, nothing outside the image changed")

def disks():
    r = subprocess.run(["powershell", "-NoProfile", "-Command", "Get-CimInstance Win32_DiskDrive | Select-Object DeviceID,Model,PNPDeviceID,Size | ConvertTo-Json -Compress"], capture_output=True, text=True, timeout=60, creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0))
    d = json.loads(r.stdout or "[]"); d = d if isinstance(d, list) else [d]
    return [x for x in d if "UBOOT1.00" in (x["Model"] or "") and "WL8" in (x["Model"] or "")]
def connect():
    d = disks()
    if len(d) != 1: raise Stop(f"{len(d)} flash-mode disks found, need exactly one")
    print("using", d[0]["DeviceID"], d[0]["Model"]); return Pedal(Disk(d[0]["DeviceID"]))

def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="do", required=True); sub.add_parser("find")
    sub.add_parser("backup").add_argument("file"); sub.add_parser("check").add_argument("image")
    w = sub.add_parser("write"); w.add_argument("image"); w.add_argument("--backup", required=True); w.add_argument("--confirm", required=True)
    a = ap.parse_args()
    if a.do == "find":
        for d in disks(): print(d)
        print(f"{len(disks())} found"); return
    if a.do == "check": b = image(a.image); print(f"{len(b)} bytes for [{LO:#x}, {LO + len(b):#x}), sha256 {sha(b)}"); return
    if a.do == "write":
        img, saved = image(a.image), Path(a.backup).read_bytes()
        if a.confirm.lower() != sha(img): raise Stop("--confirm is not this image's sha256")
    p = connect(); p.start((HERE / "vendor" / "wl82loader.bin").read_bytes())
    backup(p, a.file) if a.do == "backup" else write(p, img, saved)
if __name__ == "__main__":
    try: main()
    except (Stop, ScsiError, OSError) as e: sys.exit(f"STOPPED: {e}")
