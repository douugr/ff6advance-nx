#!/usr/bin/env python3
"""loader.py ROM OUT [LAYOUT_IN LAYOUT_OUT]: the ROM the C code is generated from.

GetDlgPtr (C0/D6BC) only knows banks CD and CE. This version takes the bank
from a word table at FC:0000 instead, which qol_lang.c fills in memory (same
bytes there: keep LOADER in both files equal). tools/lang/regen.sh runs this
and the generator; the player's ROM stays the original one. With LAYOUT_IN and
LAYOUT_OUT it also writes the matching disassembly layout.
"""
import hashlib, json, sys
AT, OLD = 0xD6BC, bytes.fromhex(
    "a9cd85cbc220a5d00aaabf02e6cc85c9a5d0cf00e6cc90057be220e6cb7be220a9018d680560")
LOADER = bytes.fromhex("c220a5d00aaabf02e6cc85c9bf0000fce22085cb7be220a9018d680560").ljust(len(OLD), b"\xea")

if __name__ == "__main__":
    rom = bytearray(open(sys.argv[1], "rb").read())
    assert rom[AT:AT + len(OLD)] == OLD, "not the v1.8 Regular ROM"
    assert set(rom[0x3C0000:0x3F0000]) == {0xFF}
    rom[AT:AT + len(OLD)] = LOADER
    open(sys.argv[2], "wb").write(rom)
    if len(sys.argv) > 4:
        layout = json.load(open(sys.argv[3]))
        layout["rom_sha256"] = hashlib.sha256(rom).hexdigest()
        lo, hi = 0xC00000 + AT, 0xC00000 + AT + len(OLD)
        keep = [i for i in layout["instructions"] if not lo <= int(i[0], 16) < hi]
        at = lo
        for size in (2, 2, 1, 1, 4, 2, 4, 2, 2, 1, 2, 2, 3, 1):
            keep.append([f"0x{at:06X}", size]); at += size
        layout["instructions"] = sorted(keep, key=lambda i: int(i[0], 16))
        json.dump(layout, open(sys.argv[4], "w"))
