# SPDX-License-Identifier: MIT
"""Pack both plugins for Windows: python tools/pack_plugin.py   -> dist/MiniUniversePlugin-windows.zip (after tools/build.py and tools/build_vst3.py)"""
import zipfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent; Z = R / "dist/MiniUniversePlugin-windows.zip"; Z.parent.mkdir(exist_ok=True)
HOW = """Mini Universe, the plugin: the six firmwares for the M-VAVE Mini Universe pedal, to play in your DAW.

CLAP: copy MiniUniverse.clap to    C:\\Program Files\\Common Files\\CLAP
VST3: copy the whole folder MiniUniverse.vst3 to    C:\\Program Files\\Common Files\\VST3
You need only one of them. Then let your DAW look for new plugins.

It is mono, like the pedal. https://github.com/mtyas/mini-universe-lab
Our work is under the MIT licence (LICENSE); parts by others are listed in NOTICE.md.
"""
with zipfile.ZipFile(Z, "w", zipfile.ZIP_DEFLATED) as z:
    z.writestr("README.txt", HOW.replace("\n", "\r\n")); z.write(R / "build/MiniUniverse.clap", "MiniUniverse.clap")
    for p in sorted((R / "build/MiniUniverse.vst3").rglob("*")):
        if p.suffix == ".vst3" and p.is_file(): z.write(p, p.relative_to(R / "build"))
    for p in (R / "LICENSE", R / "NOTICE.md", *(R / f"licenses/{n}-MIT.txt" for n in ("CLAP", "clap-wrapper", "VST3-SDK"))): z.write(p, p.relative_to(R))
    print(Z, *(f"\n  {i.filename} {i.file_size}" for i in z.infolist()))
