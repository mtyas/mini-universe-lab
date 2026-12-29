# SPDX-License-Identifier: MIT
"""Every test that needs no pedal: python tools/test_all.py   (a few at a time; the outputs of failures are shown)"""
import subprocess, sys, time
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
R = Path(__file__).resolve().parent.parent; B = R / "build"; B.mkdir(exist_ok=True); PY = sys.executable; WIN = sys.platform == "win32"
def run(*a):
    r = subprocess.run([str(x) for x in a], capture_output=True, text=True, cwd=R, encoding="utf8", errors="replace"); return r.returncode, r.stdout + r.stderr
DSP = [R / "dsp" / f"{n}.c" for n in ("mu_core", "fx_reverb", "fx_nebula", "fx_other", "mu_engine")]
def c_test(n, *more):
    exe = B / f"{n}.exe"; c, o = run(PY, "-m", "ziglang", "cc", "-O2", "-DMU_SINGLE", "-o", exe, R / "firmware" / f"{n}.c", *more, *([] if WIN else ["-lm"])); return (c, o) if c else run(exe)
J = {n: (lambda p=p: run(PY, p)) for n, p in {"app": "app/test_app.py", "flash tool": "firmware/test_pedal.py", "light": "firmware/test_light.py", "sound": "tools/test_dsp.py", "character": "tools/check_character.py", "nebula": "tools/test_nebula.py", "footswitch sound": "tools/test_switch.py", "hearing": "tools/test_ear.py"}.items()}
J.update({"audio blocks": lambda: c_test("test_block", *DSP), "footswitch": lambda: c_test("test_switch_fw"), "selector": lambda: c_test("test_rotary")})
if WIN: J.update({"plugin": lambda: run(B / "test_host.exe", B / "MiniUniverse.clap"), "window": lambda: run(B / "test_gui.exe", B / "MiniUniverse.clap", B / "gui"), "vst3": lambda: run(PY, "tools/test_vst3.py")})
def timed(n): t = time.time(); c, o = J[n](); return n, c, o, time.time() - t
for p in ("tools/build.py", "tools/build_vst3.py")[:1 + WIN]:
    c, o = run(PY, p)
    if c: sys.exit(o)
bad = 0
with ThreadPoolExecutor(3) as ex:
    for n, c, o, t in ex.map(timed, J): bad += c != 0; print(f"{'FAIL' if c else 'ok  '} {n} ({t:.0f} s)" + ("\n" + o[-3000:] if c else ""), flush=True)
for n, p in (("masquerade", "tools/test_masks.py"), ("night shift", "tools/test_night.py"), ("furnace", "tools/test_furnace.py"), ("terrarium", "tools/test_terra.py"), ("matter", "tools/test_matter.py")): # these use every core and time themselves
    c, o = run(PY, p); bad += c != 0; print("FAIL" if c else "ok  ", n + ("\n" + o[-3000:] if c else ""), flush=True)
with ThreadPoolExecutor(3) as ex:
    F = ("fx", "masquerade", "night", "furnace", "terrarium", "matter")
    for n, (c, o) in zip(F, ex.map(lambda n: run(PY, "firmware/build_fw.py", n), F)): bad += c != 0; print("FAIL" if c else "ok  ", "firmware", n, "\n" + o[-900:])
sys.exit(bad != 0)
