"""Build the test library and the CLAP plugin."""
import subprocess, sys, pathlib
R = pathlib.Path(__file__).resolve().parent.parent
B = R / "build"; B.mkdir(exist_ok=True)
SRC = [str(R / "dsp" / f) for f in ("mu_core.c", "fx_reverb.c", "fx_nebula.c", "fx_other.c", "mu_engine.c", "ear.c", "synth.c", "fx_masks.c", "fx_night.c", "fx_furnace.c", "fx_terra.c", "fx_matter.c", "exports.c")]
PLUGIN_SRC = [str(R / "plugin" / "mu_clap.c")] + SRC[:-1]
def main():
    CC = [sys.executable, "-m", "ziglang", "cc", "-O2", "-ffreestanding", "-fno-math-errno", "-Wall", "-Wextra", "-Wdouble-promotion", "-DMU_SINGLE", "-DMU_ALL"]
    jobs = [subprocess.Popen(CC + ["-fno-vectorize", "-fno-slp-vectorize", "-shared", "-o", str(B / "mu_time.dll")] + SRC), subprocess.Popen(CC + ["-shared", "-o", str(B / "mu.dll")] + SRC)]
    INC = "-I" + str(R / "third_party" / "clap" / "include")
    HOST = [sys.executable, "-m", "ziglang", "cc", "-O2", "-Wall", "-target", "x86_64-windows-gnu", "-DMU_ALL", INC]
    jobs += [subprocess.Popen(HOST + ["-shared", "-s", "-o", str(B / "MiniUniverse.clap")] + PLUGIN_SRC + ["-lgdi32", "-luser32"]),
             subprocess.Popen(HOST + ["-o", str(B / "test_host.exe"), str(R / "plugin" / "test_host.c"), "-lgdi32", "-luser32"]),
             subprocess.Popen(HOST + ["-o", str(B / "test_gui.exe"), str(R / "plugin" / "test_gui.c"), "-lgdi32", "-luser32"])]
    return max(j.wait() for j in jobs)
if __name__ == "__main__": sys.exit(main())
