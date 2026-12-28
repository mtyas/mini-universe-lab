# SPDX-License-Identifier: MIT
"""Talk to the pedal's USB console: python console.py "status" ["mode fx" ...] [--wait SECONDS]. Only opens our own firmware's port (USB 1209:0001)."""
import ctypes, json, re, subprocess, sys, time
from ctypes import wintypes as W
k = ctypes.WinDLL("kernel32", use_last_error=True)
k.CreateFileW.restype = W.HANDLE; k.CreateFileW.argtypes = [W.LPCWSTR, W.DWORD, W.DWORD, ctypes.c_void_p, W.DWORD, W.DWORD, W.HANDLE]
for f in ("ReadFile", "WriteFile"): getattr(k, f).argtypes = [W.HANDLE, ctypes.c_void_p, W.DWORD, ctypes.POINTER(W.DWORD), ctypes.c_void_p]
k.SetCommTimeouts.argtypes = [W.HANDLE, ctypes.c_void_p]; k.EscapeCommFunction.argtypes = [W.HANDLE, W.DWORD]; k.CloseHandle.argtypes = [W.HANDLE]
def port():
    r = subprocess.run(["powershell", "-NoProfile", "-Command", "Get-CimInstance Win32_PnPEntity -Filter \"PNPClass='Ports'\" | Select-Object Name,DeviceID | ConvertTo-Json -Compress"], capture_output=True, text=True).stdout
    d = json.loads(r or "[]"); d = d if isinstance(d, list) else [d]
    p = [re.search(r"\((COM\d+)\)", x["Name"])[1] for x in d if "VID_1209&PID_0001" in x["DeviceID"].upper()]
    if len(p) != 1: sys.exit(f"{len(p)} pedal consoles found")
    return p[0]
class Console:
    def __init__(s):
        s.h = k.CreateFileW("\\\\.\\" + port(), 0xC0000000, 0, None, 3, 0, None)
        if s.h == W.HANDLE(-1).value: sys.exit("cannot open the console: " + ctypes.FormatError(ctypes.get_last_error()))
        k.SetCommTimeouts(s.h, (W.DWORD * 5)(20, 0, 100, 0, 500)); k.EscapeCommFunction(s.h, 5); time.sleep(.2); s.read(.2)
    def read(s, secs):
        out, end, b, n = b"", time.time() + secs, ctypes.create_string_buffer(4096), W.DWORD()
        while time.time() < end:
            if not k.ReadFile(s.h, b, 4096, ctypes.byref(n), None): break
            out += b.raw[:n.value]
        return out.decode("ascii", "replace")
    def ask(s, cmd, secs=.4):
        d, n = cmd.encode() + b"\r", W.DWORD(); k.WriteFile(s.h, d, len(d), ctypes.byref(n), None); return s.read(secs)
if __name__ == "__main__":
    a = sys.argv[1:]; w = float(a.pop(a.index("--wait") + 1)) if "--wait" in a else .4; c = Console()
    for x in a:
        if x != "--wait": print(">", x); print(c.ask(x, w).strip())
