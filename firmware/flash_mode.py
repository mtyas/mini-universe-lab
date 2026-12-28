# SPDX-License-Identifier: MIT
"""Restart the pedal in USB flash mode by its MIDI command F0 22 24 35 7D F7. Writes nothing to flash; unplugging undoes it.
  python flash_mode.py            list MIDI outputs only
  python flash_mode.py --send ID  send to that output, only if it is a JieLi USB device (VID 4C4A)"""
import ctypes, sys, time
from ctypes import wintypes as W
mm = ctypes.WinDLL("winmm"); KEY = bytes.fromhex("F0222435 7DF7")
class Caps(ctypes.Structure): _fields_ = [("mid", W.WORD), ("pid", W.WORD), ("ver", W.DWORD), ("name", W.WCHAR * 32), ("tech", W.WORD), ("voices", W.WORD), ("notes", W.WORD), ("mask", W.WORD), ("support", W.DWORD)]
class Hdr(ctypes.Structure): _fields_ = [("data", ctypes.c_char_p), ("len", W.DWORD), ("rec", W.DWORD), ("user", ctypes.c_size_t), ("flags", W.DWORD), ("next", ctypes.c_void_p), ("res", ctypes.c_size_t), ("off", W.DWORD), ("res2", ctypes.c_size_t * 8)]
def path(i):                                                   # DRV_QUERYDEVICEINTERFACE(SIZE)
    n = W.ULONG(); mm.midiOutMessage(ctypes.c_void_p(i), 0x80D, ctypes.byref(n), None)
    b = ctypes.create_unicode_buffer(n.value // 2 + 1); mm.midiOutMessage(ctypes.c_void_p(i), 0x80C, b, n.value); return b.value
mm.midiOutOpen.argtypes = [ctypes.c_void_p, W.UINT, ctypes.c_void_p, ctypes.c_void_p, W.DWORD]
mm.midiOutMessage.argtypes = [ctypes.c_void_p, W.UINT, ctypes.c_void_p, ctypes.c_void_p]
def outs():
    for i in range(mm.midiOutGetNumDevs()):
        c = Caps(); mm.midiOutGetDevCapsW(ctypes.c_size_t(i), ctypes.byref(c), ctypes.sizeof(c)); yield i, c.name, path(i)
def send(i):
    h = ctypes.c_void_p(); r = mm.midiOutOpen(ctypes.byref(h), i, None, None, 0)
    if r: sys.exit(f"cannot open the port (error {r}); is another music program using it?")
    x = Hdr(); x.data, x.len = KEY, len(KEY); r = mm.midiOutPrepareHeader(h, ctypes.byref(x), ctypes.sizeof(x)) or mm.midiOutLongMsg(h, ctypes.byref(x), ctypes.sizeof(x))
    t = time.time()
    while not r and not x.flags & 1 and time.time() - t < 2: time.sleep(.01)
    print("send result", r, "finished", bool(x.flags & 1)); mm.midiOutReset(h); mm.midiOutUnprepareHeader(h, ctypes.byref(x), ctypes.sizeof(x)); mm.midiOutClose(h)
if __name__ == "__main__":
    o = list(outs())
    for i in o: print(*i, sep=" | ")
    if len(sys.argv) == 3 and sys.argv[1] == "--send":
        i = int(sys.argv[2]); m = [x for x in o if x[0] == i]
        if not m or "vid_4c4a&pid_c755" not in m[0][2].lower(): sys.exit("refused: that output is not the pedal")
        send(i)
