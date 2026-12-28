# SPDX-License-Identifier: MIT
"""A pretend pedal in flash mode, for the tests: NOR flash rules, wrong devices, flaky reads, failed writes."""
import random, struct
import pedal as P
rnd = random.Random(1); LOADER = rnd.randbytes(24064)
class Sim:
    def __init__(s, key=P.KEY, fid=0x856014, flaky=0, stuck=None, drop=0, hole=None):
        s.drop, s.hole = drop, hole
        s.flash = bytearray(rnd.randbytes(P.FLASH)); s.ram = {}; s.run = False; s.key, s.fid, s.flaky, s.stuck, s.touched = key, fid, flaky, stuck, set()
    def execute(s, cdb, out=None, n=0, timeout=0):
        op, = struct.unpack(">H", cdb[:2]); ad = struct.unpack(">I", cdb[2:6])[0]; ans = lambda b: (op.to_bytes(2, "big") + b).ljust(16, b"\0")
        assert len(cdb) == 16
        if op in (0xFB06, 0xFB04): assert struct.unpack(">H", cdb[6:8])[0] == len(out) and int.from_bytes(cdb[9:11], "little") == P.crc16(out)
        if op == 0xFB06: s.ram[ad] = out; return b""
        if op == 0xFB08: s.run = b"".join(s.ram[k] for k in sorted(s.ram)) == LOADER and min(s.ram) == P.LOADER_AT; raise P.ScsiError("answer lost")
        if s.run and op in (0xFD05, 0xFB01, 0xFB04) and (rnd.random() < s.drop or op == 0xFD05 and ad == s.hole): raise P.ScsiError("not functioning")
        if not s.run: raise P.ScsiError("no loader")
        if op == 0xFC09: k = P.cipher(s.key.to_bytes(2, "little")); return ans(b"\0" * 4 + bytes([k[1], k[0]]))
        if op == 0xFC0A: return ans(b"\0\0" + s.fid.to_bytes(4, "little"))
        if op == 0xFD05:
            d = bytearray(s.flash[ad:ad + n])
            if s.flaky and rnd.random() < s.flaky: d[3] ^= 1
            return bytes(d)
        if op == 0xFB01: s.flash[ad:ad + 4096] = b"\xff" * 4096; s.touched.add(ad); return ans(b"")
        if op == 0xFB04:
            for i, b in enumerate(out): s.flash[ad + i] &= b if ad // 4096 * 4096 != s.stuck else 0
            s.touched.add(ad // 4096 * 4096); return b""
        raise AssertionError(hex(op))
