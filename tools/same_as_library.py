# SPDX-License-Identifier: MIT
"""Do the firmwares just built equal the published ones, byte for byte? (After tools/test_all.py)"""
import json, sys
from pathlib import Path
R = Path(__file__).resolve().parent.parent; KEY = {"mini-universe-lab": "fx", "night-shift": "night"}; bad = 0
for e in json.loads((R / "library/index.json").read_text("utf8"))["firmware"]:
    n = e["id"].rsplit("-", 1)[0]; p = R / f"build/fw/mu_{KEY.get(n, n)}.bin"
    if p.exists(): same = p.read_bytes() == (R / "library" / e["id"] / "firmware.bin").read_bytes(); bad += not same; print("same     " if same else "DIFFERENT", e["id"])
sys.exit(bad != 0)
