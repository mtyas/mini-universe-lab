# SPDX-License-Identifier: MIT
"""Build the VST3 version of the plugin: python tools/build_vst3.py   -> build/MiniUniverse.vst3 (a folder)
The CLAP plugin itself, inside clap-wrapper and Steinberg's VST3 SDK (both MIT, fetched by tools/setup.py). Needs no Visual Studio."""
import os, subprocess, sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path
R = Path(__file__).resolve().parent.parent; sys.path.insert(0, str(R / "tools")); from build import PLUGIN_SRC
O = R / "build/vst3"; O.mkdir(parents=True, exist_ok=True); S = R / "third_party/vst3sdk"; W = R / "third_party/clap-wrapper"; P = S / "public.sdk/source"
VST = R / "build/MiniUniverse.vst3/Contents/x86_64-win/MiniUniverse.vst3" # a folder with this shape is what hosts expect
if not (S / "public.sdk/source/main/pluginfactory.cpp").exists() or not W.exists(): sys.exit("run this first: python tools/setup.py")
SDK = [p for d in (S / "base/source", S / "base/thread/source", P / "common", S / "pluginterfaces/base") for p in sorted(d.glob("*.cpp"))]
SDK += [P / f"main/{n}.cpp" for n in ("dllmain", "pluginfactory", "moduleinit")]
SDK += [P / f"vst/{n}.cpp" for n in ("vstinitiids", "vstnoteexpressiontypes", "vstsinglecomponenteffect", "vstaudioeffect", "vstcomponent", "vstcomponentbase", "vstbus", "vstparameters", "utility/stringconvert")]
WR = [W / "src" / n for n in ("clap_proxy.cpp", "wrapasvst3.cpp", "wrapasvst3_entry.cpp", "wrapasvst3_export_entry.cpp", "detail/os/windows.cpp", "detail/clap/fsutil.cpp", "detail/clap/preset_discovery.cpp", "detail/shared/sha1.cpp", "detail/shared/util.cpp", "detail/vst3/parameter.cpp", "detail/vst3/plugview.cpp", "detail/vst3/process.cpp", "detail/vst3/categories.cpp", "detail/vst3/channelmap.cpp")]
Z = [sys.executable, "-m", "ziglang"]; T = ["-target", "x86_64-windows-gnu", "-O2", "-ffunction-sections", "-g0"]
INC = [f"-I{p}" for p in (S, S / "public.sdk", S / "pluginterfaces", W / "include", W / "src", W / "libs/psl", W / "libs/fmt", R / "third_party/clap/include")]
CXX = Z + ["c++"] + T + ["-std=c++17", "-w", "-DRELEASE=1", "-DNDEBUG", "-DWIN=1", '-DCLAP_WRAPPER_VERSION="0.18.0"', "-DCLAP_WRAPPER_BUILD_FOR_VST3=1", "-DCLAP_SUPPORTS_ALL_NOTE_EXPRESSIONS=0", "-DUNICODE", "-D_UNICODE"] + INC
CC = Z + ["cc"] + T + ["-DMU_ALL", f"-I{R / 'third_party/clap/include'}"]
def one(p):
    p = Path(p); o = O / ("_".join(p.relative_to(R).with_suffix("").parts[-4:]) + ".o"); lib = "third_party" in p.parts
    if lib and o.exists() and o.stat().st_mtime > p.stat().st_mtime: return o, "" # pinned sources never change
    r = subprocess.run([str(x) for x in (CXX if p.suffix == ".cpp" else CC) + ["-c", p, "-o", o]], capture_output=True, text=True); return o, r.stderr if r.returncode else ""
if __name__ == "__main__":
    with ThreadPoolExecutor(max(2, (os.cpu_count() or 4) // 2)) as ex: Q = list(ex.map(one, SDK + WR + PLUGIN_SRC))
    bad = [(o.name, e) for o, e in Q if e]
    for n, e in bad: print("FAIL", n, "\n" + e[:1800])
    if bad: sys.exit(1)
    out = VST; out.parent.mkdir(parents=True, exist_ok=True); rsp = O / "objects.rsp"; rsp.write_text("\n".join(f'"{o.as_posix()}"' for o, _ in Q))
    r = subprocess.run([str(x) for x in Z + ["c++", "-target", "x86_64-windows-gnu", "-shared", "-s", "-o", out, f"@{rsp}", "-lole32", "-loleaut32", "-lshell32", "-lgdi32", "-luser32", "-luuid"]], capture_output=True, text=True)
    print(r.stderr[:5000]); sys.exit(r.returncode or print("built", out.relative_to(R), out.stat().st_size))
