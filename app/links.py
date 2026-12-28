# SPDX-License-Identifier: MIT
"""Finding the pedal, putting it in flash mode, and opening it there, on Windows, macOS and Linux.
USB identities: 4C4A:C755 original firmware, 1209:0001 "MU-EFFECTS" this project's firmware, 4C4A:8057 the chip's own flash mode.
The Bulk-Only transport follows miniuniverse-open's tools/uboot_probe.py (MIT)."""
import ctypes, glob, os, struct, sys, time
from pathlib import Path
import pedal as P
WIN, MAC = sys.platform == "win32", sys.platform == "darwin"
ORIGINAL, CUSTOM, FLASHMODE = (0x4C4A, 0xC755), (0x1209, 0x0001), (0x4C4A, 0x8057)
SYSEX = bytes.fromhex("F02224357DF7")

def usb_ids():
    """(vendor, product) of everything connected; opens nothing."""
    if WIN:
        cm, n = ctypes.WinDLL("cfgmgr32"), ctypes.c_ulong(); flags = 0x100 | 0x1                       # present, by enumerator
        if cm.CM_Get_Device_ID_List_SizeW(ctypes.byref(n), "USB", flags): return []
        b = ctypes.create_unicode_buffer(n.value + 1)
        if cm.CM_Get_Device_ID_ListW("USB", b, n, flags): return []
        import re
        return [(int(m[1], 16), int(m[2], 16)) for m in (re.match(r"USB\\VID_(\w{4})&PID_(\w{4})\\", x.upper()) for x in b[:n.value].split("\0")) if m]
    return [(d.idVendor, d.idProduct) for d in _usb().find(find_all=True, backend=_backend())]
def _usb(): import usb.core; return usb.core
def _backend():
    import libusb_package, usb.backend.libusb1
    return usb.backend.libusb1.get_backend(find_library=libusb_package.find_library)
def state():
    """'flash', 'original', 'custom', 'none' or 'several'. 1209:0001 is a shared test identity, so 'custom' is confirmed before anything is sent."""
    ids = usb_ids(); found = [n for i, n in ((FLASHMODE, "flash"), (ORIGINAL, "original"), (CUSTOM, "custom")) for _ in range(ids.count(i))]
    return found[0] if len(found) == 1 else "several" if found else "none"

# ---------- into flash mode ----------
def enter():
    """Restart the pedal in flash mode. Writes nothing; unplugging undoes it."""
    s = state()
    if s == "flash": return
    if s == "none": raise P.Stop("no pedal found on USB")
    if s == "several": raise P.Stop("more than one pedal is connected: leave only the one to update")
    _console() if s == "custom" else _midi()
    for _ in range(60):
        time.sleep(.25)
        if state() == "flash": time.sleep(1.5); return
    raise P.Stop("the pedal did not restart in flash mode. Unplug it, plug it in again and retry")
def _console():
    import serial, serial.tools.list_ports as L
    ports = [p.device for p in L.comports() if (p.vid, p.pid) == CUSTOM]
    if MAC: ports = [p.replace("/dev/tty.", "/dev/cu.") for p in ports]
    if len(ports) != 1: raise P.Stop(f"{len(ports)} pedal consoles found, need exactly one")
    with serial.Serial(ports[0], 115200, timeout=.5, write_timeout=2) as c:
        c.dtr = True; time.sleep(.3); c.reset_input_buffer(); c.write(b"status\r"); r = c.read(600)
        if b"mode=" not in r or b"effect=" not in r: raise P.Stop("the device on USB 1209:0001 does not answer like the pedal: nothing sent")
        c.write(b"uboot yes\r"); c.flush()
        try: c.read(16)
        except serial.SerialException: pass                                     # it has left already
def _midi(): (_midi_win if WIN else _midi_mac if MAC else _midi_linux)()
def _midi_win():
    import flash_mode as F
    m = [i for i, _, path in F.outs() if "vid_4c4a&pid_c755" in path.lower()]
    if len(m) != 1: raise P.Stop(f"{len(m)} MIDI ports of the pedal found, need exactly one")
    try: F.send(m[0])
    except SystemExit as e: raise P.Stop(str(e))
def _midi_linux():
    m = []
    for c in glob.glob("/sys/class/sound/midiC*D*"):
        d = Path(c).resolve()
        for up in d.parents:
            if (up / "idVendor").exists():
                if ((up / "idVendor").read_text().strip().lower(), (up / "idProduct").read_text().strip().lower()) == ("4c4a", "c755"): m.append("/dev/snd/" + d.name)
                break
    if len(m) != 1: raise P.Stop(f"{len(m)} MIDI ports of the pedal found, need exactly one")
    fd = os.open(m[0], os.O_WRONLY)
    try: os.write(fd, SYSEX); time.sleep(.3)
    finally: os.close(fd)
def _midi_mac():
    cm = ctypes.CDLL("/System/Library/Frameworks/CoreMIDI.framework/CoreMIDI"); cf = ctypes.CDLL("/System/Library/Frameworks/CoreFoundation.framework/CoreFoundation")
    u, v = ctypes.c_uint32, ctypes.c_void_p
    cf.CFStringCreateWithCString.restype = v; cf.CFStringCreateWithCString.argtypes = [v, ctypes.c_char_p, u]
    text = lambda s: v(cf.CFStringCreateWithCString(None, s.encode(), 0x08000100))
    cm.MIDIGetNumberOfDestinations.restype = ctypes.c_ulong; cm.MIDIGetDestination.restype = u; cm.MIDIGetDestination.argtypes = [ctypes.c_ulong]
    cm.MIDIEndpointGetEntity.argtypes = [u, ctypes.POINTER(u)]; cm.MIDIEntityGetDevice.argtypes = [u, ctypes.POINTER(u)]
    cm.MIDIObjectGetIntegerProperty.argtypes = [u, v, ctypes.POINTER(ctypes.c_int32)]
    cm.MIDIClientCreate.argtypes = [v, v, v, ctypes.POINTER(u)]; cm.MIDIOutputPortCreate.argtypes = [u, v, ctypes.POINTER(u)]
    cm.MIDIPacketListInit.restype = v; cm.MIDIPacketListInit.argtypes = [v]
    cm.MIDIPacketListAdd.restype = v; cm.MIDIPacketListAdd.argtypes = [v, ctypes.c_ulong, v, ctypes.c_uint64, ctypes.c_ulong, ctypes.c_char_p]
    cm.MIDISend.argtypes = [u, u, v]; m = []
    for i in range(cm.MIDIGetNumberOfDestinations()):
        end, ent, dev, x = cm.MIDIGetDestination(i), u(), u(), ctypes.c_int32()
        if cm.MIDIEndpointGetEntity(end, ctypes.byref(ent)) or cm.MIDIEntityGetDevice(ent, ctypes.byref(dev)): continue
        if cm.MIDIObjectGetIntegerProperty(dev, text("USBVendorProduct"), ctypes.byref(x)) == 0 and x.value & 0xFFFFFFFF == 0x4C4AC755: m.append(end)
    if len(m) != 1: raise P.Stop(f"{len(m)} MIDI ports of the pedal found, need exactly one")
    client, port = u(), u(); b = ctypes.create_string_buffer(512)
    if cm.MIDIClientCreate(text("mini-universe"), None, None, ctypes.byref(client)) or cm.MIDIOutputPortCreate(client, text("out"), ctypes.byref(port)): raise P.Stop("macOS refused the MIDI connection")
    k = cm.MIDIPacketListInit(b); cm.MIDIPacketListAdd(b, 512, k, 0, len(SYSEX), SYSEX)
    if cm.MIDISend(port, m[0], b): raise P.Stop("the MIDI message could not be sent")
    time.sleep(.5)

# ---------- the flash-mode disk ----------
def status_of(raw, tag):
    if len(raw) != 13: raise P.ScsiError("no status after the command")
    sig, t, _, st = struct.unpack("<4sIIB", raw)
    if sig != b"USBS" or t != tag: raise P.ScsiError("bad status after the command")
    return st
class UsbDisk:
    """Same interface as pedal.Disk (execute, close), spoken over libusb. Needs root: the system's disk driver must let go first."""
    def __init__(self, dev, io=None):
        self.dev, self.tag, self.lost = dev, 0, False
        if io: self.out, self.inn = io; return
        import usb.core, usb.util
        try:
            cfg = dev.get_active_configuration()
            i = usb.util.find_descriptor(cfg, custom_match=lambda x: (x.bInterfaceClass, x.bInterfaceSubClass, x.bInterfaceProtocol) == (8, 6, 0x50))
            if i is None: raise P.Stop("flash mode found, but not its disk interface")
            try:
                if dev.is_kernel_driver_active(i.bInterfaceNumber): dev.detach_kernel_driver(i.bInterfaceNumber)
            except NotImplementedError: pass
            usb.util.claim_interface(dev, i.bInterfaceNumber)
            ends = [e for e in i if e.bmAttributes & 3 == 2]
            self.out = next(e.bEndpointAddress for e in ends if not e.bEndpointAddress & 0x80); self.inn = next(e.bEndpointAddress for e in ends if e.bEndpointAddress & 0x80)
        except usb.core.USBError as e: raise P.Stop(f"cannot open the pedal: {e}" + (" (needs administrator rights)" if e.errno in (1, 13) else ""))
    def _move(self, end, x, t):
        import usb.core
        try: return self.dev.write(end, x, t) if isinstance(x, bytes) else bytes(self.dev.read(end, x, t))
        except usb.core.USBError as e:
            if e.errno == 32:
                try: self.dev.clear_halt(end)
                except usb.core.USBError: pass
            if e.errno == 19: raise P.Stop("the pedal was disconnected")
            raise P.ScsiError(f"USB: {e}")
    def execute(self, cdb, out=None, n=0, timeout=5):
        self.tag += 1; t = timeout * 1000; ln = len(out) if out is not None else n; data, bad = b"", None
        self._move(self.out, struct.pack("<4sIIBBB16s", b"USBC", self.tag, ln, 0x80 if out is None and n else 0, 0, 16, bytes(cdb)), t)
        try:
            if out is not None: self._move(self.out, bytes(out), t)
            elif n: data = self._move(self.inn, n, t)
        except P.ScsiError as e: bad = e
        st = status_of(self._move(self.inn, 13, t), self.tag)
        if bad or st: raise P.ScsiError(str(bad or f"command status {st}"))
        return data
    def close(self):
        import usb.util
        usb.util.dispose_resources(self.dev)
def open_disk():
    if WIN:
        d = P.disks()
        if len(d) != 1: raise P.Stop(f"{len(d)} pedals in flash mode found, need exactly one")
        return P.Disk(d[0]["DeviceID"])
    d = list(_usb().find(find_all=True, idVendor=FLASHMODE[0], idProduct=FLASHMODE[1], backend=_backend()))
    if len(d) != 1: raise P.Stop(f"{len(d)} pedals in flash mode found, need exactly one")
    return UsbDisk(d[0])
