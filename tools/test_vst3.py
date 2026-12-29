# SPDX-License-Identifier: MIT
"""The VST3 against Steinberg's own validator and against the CLAP: python tools/test_vst3.py   (tools/build.py first)"""
import subprocess, sys
from build_vst3 import *
H = P / "vst/hosting"; V = S / "public.sdk/samples/vst-hosting/validator/source"
HOST = [H / f"{n}.cpp" for n in ("connectionproxy", "eventlist", "hostclasses", "module", "module_win32", "parameterchanges", "pluginterfacesupport", "processdata", "plugprovider")]
VAL = [*sorted(V.glob("*.cpp")), *sorted((H / "test").glob("*.cpp")), *sorted((P / "vst/testsuite").rglob("*.cpp")), P / "vst/utility/testing.cpp", P / "vst/vstpresetfile.cpp", P / "vst/moduleinfo/moduleinfoparser.cpp"]
BASE = [p for p in SDK if p.name not in ("dllmain.cpp", "pluginfactory.cpp")]
def link(out, objs, *more):
    rsp = O / (out + ".rsp"); rsp.write_text("\n".join(f'"{o.as_posix()}"' for o in objs))
    r = subprocess.run([str(x) for x in Z + ["c++", "-target", "x86_64-windows-gnu", "-municode" if out == "validator" else "-s", "-o", O / f"{out}.exe", f"@{rsp}", "-lole32", "-loleaut32", "-lshell32", "-lgdi32", "-luser32", "-luuid", *more]], capture_output=True, text=True)
    if r.returncode: sys.exit(r.stderr[:4000])
if __name__ == "__main__":
    with ThreadPoolExecutor(max(2, (os.cpu_count() or 4) // 2)) as ex: Q = dict(zip([*BASE, *HOST, *VAL, R / "plugin/test_vst3.cpp"], ex.map(one, [*BASE, *HOST, *VAL, R / "plugin/test_vst3.cpp"])))
    for p, (o, e) in Q.items():
        if e: sys.exit(f"{p}\n{e[:3000]}")
    get = lambda L: [Q[p][0] for p in L]; link("validator", get(BASE + HOST + VAL)); link("test_vst3", get(BASE + HOST + [R / "plugin/test_vst3.cpp"]))
    import re; n = re.search(r"#define FIRMWARES (\d+)", (R / "plugin/mu_clap.c").read_text(encoding="utf8"))[1]; vst = R / "build/MiniUniverse.vst3"
    a = subprocess.Popen([str(O / "validator.exe"), str(vst)], stdout=subprocess.PIPE, stderr=subprocess.STDOUT); r = subprocess.run([str(O / "test_vst3.exe"), str(vst), str(R / "build/MiniUniverse.clap"), n], capture_output=True, text=True, errors="replace")
    v = a.communicate(timeout=300)[0].decode("utf8", "replace"); print("\n".join(l for l in v.splitlines() if "[Failed" in l or "Result:" in l or "ERROR" in l) or (v[-1500:] if a.returncode else "")); print(r.stdout); print("validator:", v.count("[Succeeded]"), "passed," , v.count("[Failed"), "failed,", "exit", a.returncode); sys.exit(a.returncode != 0 or "[Failed" in v or r.returncode != 0)
