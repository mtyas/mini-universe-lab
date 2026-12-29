# SPDX-License-Identifier: MIT
"""The firmware library. Each firmware is a folder <id>/ with firmware.bin, manual.md and cheatsheet.png, listed in index.json.
It comes from three places: what the app was shipped with, the project's GitHub page, and files the user added."""
import json, re, shutil, time, urllib.request
from pathlib import Path
import jobs, pedal as P
ONLINE = "https://raw.githubusercontent.com/mtyas/mini-universe-lab/main/library/"
FILES = {"firmware.bin": P.HI - P.LO, "manual.md": 1 << 18, "cheatsheet.png": 1 << 22}      # name: largest size accepted

def entries(index):
    """Only well-formed entries; an id becomes a folder name, so nothing but plain names gets through."""
    if index.get("format") != 1: raise P.Stop("this library needs a newer version of the app")
    out = []
    for e in index.get("firmware", []):
        if all(isinstance(e.get(k), str) for k in ("id", "name", "version", "sha256")) and re.fullmatch(r"[a-z0-9][a-z0-9._-]{0,60}", e["id"]) and ".." not in e["id"] and re.fullmatch(r"[0-9a-f]{64}", e["sha256"]):
            out.append({k: v for k, v in e.items() if isinstance(v, str)})
    return out
def untried(e): return e.get("tested", "").lower().startswith("not yet")
class Shelf:
    def __init__(s, shipped, own, backups):
        s.shipped, s.own, s.backups = Path(shipped), Path(own), Path(backups); s.new = []
    def _read(s, root):
        try: return entries(json.loads((root / "index.json").read_text("utf8")))
        except (OSError, ValueError, AttributeError): return []
    def list(s):
        """Everything installable, newest first, those never tried on a pedal last. 'folder' is where its files are, or None while it is only online."""
        out = {}
        for root in (s.shipped, s.own):
            for e in s._read(root): out.setdefault(e["id"], {**e, "folder": root / e["id"]})
        for e in s.new: out.setdefault(e["id"], {**e, "folder": None})
        return sorted(out.values(), key=lambda e: (not untried(e), e.get("date", ""), e["version"]), reverse=True)
    def look_online(s, get=None):
        """Read the list on GitHub. Returns how many firmwares are new here."""
        s.new = entries(json.loads((get or fetch)("index.json", 1 << 20))); return sum(e["folder"] is None for e in s.list())
    def _add(s, e, files):
        jobs.firmware(files["firmware.bin"]); d = s.own / e["id"]; d.mkdir(parents=True, exist_ok=True)
        for n, b in files.items(): (d / n).write_bytes(b)
        old = [x for x in s._read(s.own) if x["id"] != e["id"]]; keep = {k: v for k, v in e.items() if k != "folder"}
        (s.own / "index.json").write_text(json.dumps({"format": 1, "firmware": old + [keep]}, indent=2), "utf8"); return d
    def download(s, e, get=None):
        files = {}
        for n, most in FILES.items():
            try: files[n] = (get or fetch)(f"{e['id']}/{n}", most)
            except OSError:
                if n == "firmware.bin": raise
        if P.sha(files["firmware.bin"]) != e["sha256"]: raise P.Stop("the downloaded firmware does not match its checksum: not kept")
        return s._add(e, files)
    def add_file(s, path):
        """A firmware file of the user's own; manual.md / cheatsheet.png next to it come along."""
        path = Path(path); b = path.read_bytes(); jobs.firmware(b); h = P.sha(b)
        for e in s.list():
            if e["sha256"] == h and e["folder"]: return e["id"]
        e = {"id": "own-" + h[:12], "name": path.stem, "version": "own file", "date": time.strftime("%Y-%m-%d"), "summary": "Added from this computer", "sha256": h}
        s._add(e, {"firmware.bin": b, **{n: (path.parent / n).read_bytes() for n in ("manual.md", "cheatsheet.png") if (path.parent / n).exists()}}); return e["id"]
    def remove(s, i):
        """Only what the user added or downloaded, never backups."""
        if not any(e["id"] == i for e in s._read(s.own)): raise P.Stop("this one came with the app")
        (s.own / "index.json").write_text(json.dumps({"format": 1, "firmware": [e for e in s._read(s.own) if e["id"] != i]}, indent=2), "utf8"); shutil.rmtree(s.own / i, ignore_errors=True)
    def saved(s): return sorted((f for f in s.backups.glob("*.bin") if f.stat().st_size == P.FLASH), key=lambda f: f.stat().st_mtime, reverse=True)
def fetch(name, most):
    b = urllib.request.urlopen(ONLINE + name, timeout=20).read(most + 1)
    if len(b) > most: raise P.Stop(f"{name}: too large")
    return b
