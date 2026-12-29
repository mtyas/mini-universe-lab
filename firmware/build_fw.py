"""Build the pedal firmware: python firmware/build_fw.py [thru|fx|masquerade|night|furnace|terrarium|matter]   -> build/fw/mu_<mode>.bin and a size report.
Only builds; firmware/pedal.py is the only thing that talks to the pedal."""
import re, subprocess, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent; F, O = R / "firmware", R / "build" / "fw"; O.mkdir(parents=True, exist_ok=True)
SETS = {"fx": 0, "masquerade": 1, "night": 2, "furnace": 3, "terrarium": 4, "matter": 5}
mode = sys.argv[1] if len(sys.argv) > 1 else "thru"; assert mode == "thru" or mode in SETS; S = f"-DMU_SET={SETS.get(mode, 0)}"
T = next((F / "toolchain").glob("pi32v2*/bin"), None); E = ".exe" if sys.platform == "win32" else ""
if not T or not (F / "vendor/iis.bc").exists(): sys.exit("run this first: python tools/setup.py")
X = lambda n: str(T / (("clang" if n == "clang" else f"llvm-{n}") + E))
def run(*a): 
    r = subprocess.run([str(x) for x in a], capture_output=True, text=True)
    if r.returncode or r.stderr.strip(): print(r.stderr.strip()[:6000])
    if r.returncode: sys.exit(f"failed: {a[0]} {a[-1]}")
    return r.stdout
CPU = ["-target", "pi32v2", "-mcpu=ac791n"]; C = CPU + ["-ffreestanding", "-fno-builtin", "-ffunction-sections", "-Wall", "-Wno-unused-function"]
INC = [f"-I{F / d}" for d in ("board", "bsp/chip", "bsp/boards/fm1", ".")]
objs = []
def obj(src, *opt, name=None):
    o = O / mode / f"{name or Path(src).stem}.o"; o.parent.mkdir(exist_ok=True); run(X("clang"), *opt, "-c", src, "-o", o); objs.append(o); return o
for s in ("crt0.S", "fm1_vec.S", "fm1_isr.S"): obj(F / "bsp/chip" / s, *CPU)
obj(F / "vendor/iis.bc", *CPU, "-Os", "-x", "ir")
DSP = {0: ("mu_core", "fx_reverb", "fx_nebula", "fx_other", "mu_engine"), 1: ("mu_core", "ear", "synth", "fx_masks", "mu_engine"), 2: ("mu_core", "ear", "synth", "fx_night", "mu_engine"), 3: ("mu_core", "fx_furnace", "mu_engine"), 4: ("mu_core", "fx_terra", "mu_engine"), 5: ("mu_core", "ear", "fx_matter", "mu_engine")}[SETS.get(mode, 0)]
for s in DSP: obj(R / "dsp" / f"{s}.c", *C, "-O2", "-fno-math-errno", "-DMU_SINGLE", "-DMU_PEDAL", S, name=s if S.endswith("0") else f"{s}{S[-1]}")
obj(F / "mu_fw.c", *C, "-Os", "-DMU_SINGLE", "-DMU_PEDAL", S, f"-DMU_BOOT_MODE={'MB_THRU' if mode == 'thru' else 'MB_FX'}", *INC, name=f"mu_fw_{mode}")
elf = O / f"mu_{mode}.elf"
run(X("clang"), *CPU, "-nostartfiles", "-nolibc", "-T", F / "app.ld", *objs, "-o", elf)
sym = {n: int(a, 16) for a, n in re.findall(r"^([0-9a-f]+)\s+\w\s+(\S+)$", run(X("nm"), elf), re.M)}
def need(ok, m):
    if not ok: sys.exit("refused: " + m)
app = b""
for sec, at in ((".text", "_start"), (".ram_text", "_rt_load"), (".data", "_data_load")):
    p = O / mode / f"sec{sec}.bin"; p.unlink(missing_ok=True); run(X("objcopy"), "-O", "binary", "-j", sec, elf, p); b = p.read_bytes() if p.exists() else b""
    if b: gap = sym[at] - 0x02000120 - len(app); need(gap >= 0, f"{sec} overlaps"); app += b"\xff" * gap + b
app += b"\xff" * (-len(app) % 4)
raw = O / f"mu_{mode}.raw"; raw.write_bytes(app)
need(sym["_start"] == 0x02000120, "entry point is not first"); need(sym["_pool_end"] <= 0x01C74000, "DSP memory runs into the stacks")
print(f"flash {len(app)} of {0x8DFBC}, RAM {sym['_bss_end'] - 0x01C08000} of {96 * 1024}, DSP memory {sym['_pool_end'] - sym['_pool_start']} of {0x54000}")
# known chip problem: 64-bit multiplies in the same function as 16-bit loads can corrupt registers (felucca-bsp docs/CPU.md)
fn, hits = "", {}
for l in run(X("objdump"), "-d", elf).splitlines():
    m = re.match(r"^[0-9a-f]+ <(.+)>:", l)
    if m: fn = m[1]; hits[fn] = [0, 0]; continue
    if fn: hits[fn][0] += bool(re.search(r"\br\d+_r\d+ \+?-?= r\d+ \* r\d+", l)); hits[fn][1] += bool(re.search(r"= h\[", l))
risky = {f: h for f, h in hits.items() if h[0] and h[1]}; print("64-bit multiply beside 16-bit load:", risky or "none")
need(not {f: h for f, h in hits.items() if h[0] and h[1]}, "64-bit multiply beside 16-bit load")
print(run(sys.executable, F / "mkapparea.py", raw, O / f"mu_{mode}.bin", "--product", f"MU-FX-{mode.upper()}").strip())
