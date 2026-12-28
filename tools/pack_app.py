# SPDX-License-Identifier: MIT
"""Pack the app for this system: python tools/pack_app.py NAME   -> dist/out/. The packed app then has to pass its own self-test."""
import shutil, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent; N = "MiniUniverseLibrarian"; D = R / "dist"; O = D / "out"; WIN, MAC = sys.platform == "win32", sys.platform == "darwin"
shutil.rmtree(D, ignore_errors=True); O.mkdir(parents=True); a = lambda p, to: ["--add-data", f"{R / p}:{to}"]
subprocess.run([sys.executable, "-m", "PyInstaller", "--noconfirm", "--clean", "--name", N, "--windowed", "--distpath", str(D), "--workpath", str(R / "build/pack"), "--specpath", str(R / "build/pack"), "--paths", str(R / "app"), "--paths", str(R / "firmware"),
    *a("library", "library"), *a("licenses", "licenses"), *a("LICENSE", "."), *a("NOTICE.md", "."), "--collect-all", "libusb_package", "--hidden-import", "usb.backend.libusb1", "--hidden-import", "flash_mode", str(R / "app/main.py")], check=True)
exe = D / f"{N}.app/Contents/MacOS/{N}" if MAC else D / N / (N + (".exe" if WIN else ""))
r = subprocess.run([str(exe), "--self-test"], capture_output=True, text=True, timeout=120); print("self-test:", r.returncode, r.stdout, r.stderr)
if r.returncode: sys.exit(1)
out = O / f"{N}-{sys.argv[1]}"
if MAC: subprocess.run(["ditto", "-c", "-k", "--keepParent", str(D / f"{N}.app"), f"{out}.zip"], check=True)      # keeps links and rights
else: shutil.make_archive(str(out), "zip" if WIN else "gztar", D, N)
