# SPDX-License-Identifier: MIT
"""Fetch what is needed to build but is not ours to put in this repository: python tools/setup.py
Every download is fixed to one version and checked against its SHA-256."""
import hashlib, io, platform, sys, tarfile, urllib.request, zipfile
from pathlib import Path
R = Path(__file__).resolve().parent.parent; V = R / "firmware/vendor"
SDK = "https://gitee.com/Jieli-Tech/fw-AC79_AIoT_SDK/raw/5fa84a9b2f723a5e9337ad79dc2ad741fc98fe2d/cpu/wl82/tools/"
FILES = [("cfg_tool.bin", SDK + "cfg_tool.bin", "276579954f076886a6a7694f65dc71c034a63a2c204b76749065c0ac7b010d1b"),
    ("eq_cfg_hw.bin", SDK + "cfg/eq_cfg_hw.bin", "179ac9f4501d2cf8c3bdbc06fcda1e46228b7ace7e339342c767bb6568de57d8"),
    ("iis.bc", "https://raw.githubusercontent.com/isod89/openpocket/995c84b5df53aace5d83478e66e85b37d0fa4372/firmware/sdk/iis.bc", "c277873db320ce11c57ecde3301e39d330b9738d4c9423fa354fd7df53b40595"),
    ("wl82loader.bin", "https://raw.githubusercontent.com/kagaimiq/jl-uboot-tool/adb3f18889e88ac512ce0a3c4d8cc3d3cb30696a/data/loaderblobs/usb/wl82loader.bin", "d41da6126760c9d66660bcc0cac8d27d221806c5e369a8036921efe68dca5376")]
VER = "pi32v2-llvm-23.1.6-2"; LLVM = "https://github.com/jvitkauskas/pi32v2-llvm/releases/download/pi32v2-23.1.6-2/"
TOOLS = {"windows-x64": "0b101ba4919c418f5708e4784bd6fc0b5c444300148e2c1fa213ddbe0d3a1d98", "linux-x64": "b9aa6878a3e9863d54f7dea96ec5dd2e4f438b02a1503f7b042fa601bb5e4c22", "linux-arm64": "db3ddf80182c281179a9a97eb499828621c2d0e436824557d60e23fb1e89e1a2",
    "macos-arm64": "15fec313f90cfe15d8eb5e897059e2c679c844393c579f8b65b34567f4c2f513", "macos-x64": "1254ade18b3f537009fbcfb35d230bfbf17b4fb48b43e5f56ce3fa8b391798b5"}
CLAP = "e0657772aac32bb40ab383d9bc2e342ee77aab6a"
WRAPPER = "c3a2531a5e66572b4246fc64271e2103d0de37bb" # v0.18.0
VST3 = { # SDK 3.8.0, the one clap-wrapper is written for
    "base": "3d2e82f8e6bff59c1d8b7a27491a29c2286b5206",
    "pluginterfaces": "31d6eeba6daaa3e2a8bfbe3e7a90ca0b7fbfbc1c",
    "public.sdk": "a3911a4615dabbfdfd9d181ee26b05c70c289a95" }
def get(url, sha):
    b = urllib.request.urlopen(urllib.request.Request(url, headers={"User-Agent": "setup"}), timeout=120).read(); h = hashlib.sha256(b).hexdigest()
    if sha and h != sha: sys.exit(f"{url}\nis not the expected file (sha256 {h}). Nothing kept.")
    return b
def main():
    V.mkdir(parents=True, exist_ok=True)
    for n, url, sha in FILES:
        p = V / n
        if not (p.exists() and hashlib.sha256(p.read_bytes()).hexdigest() == sha): p.write_bytes(get(url, sha))
        print("ok", p.relative_to(R))
    s = {"win32": "windows", "darwin": "macos"}.get(sys.platform, "linux") + ("-arm64" if platform.machine().lower() in ("arm64", "aarch64") and sys.platform != "win32" else "-x64"); T = R / "firmware/toolchain"
    if not any(T.glob("pi32v2*/bin")):
        print("downloading the compiler for", s); ext = ".zip" if s.startswith("windows") else ".tar.xz"; b = io.BytesIO(get(LLVM + f"{VER}-{s}{ext}", TOOLS[s])); T.mkdir(exist_ok=True)
        if ext == ".zip": zipfile.ZipFile(b).extractall(T)
        else: tarfile.open(fileobj=b).extractall(T, filter="data")
    print("ok firmware/toolchain")
    git("third_party/clap", "https://github.com/free-audio/clap", CLAP, "include/clap/clap.h")
    if sys.platform == "win32": # for the VST3 version of the plugin; the wrapper and the SDK are both MIT
        git("third_party/clap-wrapper", "https://github.com/free-audio/clap-wrapper", WRAPPER, "src/wrapasvst3.cpp")
        for d, c in VST3.items(): git(f"third_party/vst3sdk/{d}", f"https://github.com/steinbergmedia/vst3_{d.replace('.', '_')}", c, "LICENSE.txt")
def git(to, url, commit, has): # only this one state of the sources; git itself checks the commit id
    import subprocess
    C = R / to; run = lambda *a: subprocess.run(["git", "-C", str(C), *a], check=True, capture_output=True, text=True).stdout.strip()
    if not ((C / has).exists() and (C / ".git").exists() and run("rev-parse", "HEAD") == commit):
        C.mkdir(parents=True, exist_ok=True); run("init", "-q"); run("fetch", "-q", "--depth", "1", url, commit); run("checkout", "-q", "-f", "FETCH_HEAD")
    print("ok", to)
if __name__ == "__main__": main()
