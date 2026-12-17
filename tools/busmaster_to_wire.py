#!/usr/bin/env python3
"""Convert a real BusMaster .log into the team wire format (timestampUs,0xID,dlc,HEXBYTES).

Usage: python tools/busmaster_to_wire.py <busmaster.log> <out.log>
BusMaster line: HH:MM:SS:mmmt Rx 1 0x100 s 5 8B 0A 82 73 02   (last digit = 0.1 ms)
Timestamps become microseconds since the first frame.
"""
import re, sys

LINE = re.compile(r"^(\d+):(\d+):(\d+):(\d+)\s+(?:Rx|Tx)\s+\d+\s+0x([0-9A-Fa-f]+)\s+[sx]\s+(\d+)\s*((?:[0-9A-Fa-f]{2}\s*)*)$")

def convert(src, dst):
    first, n = None, 0
    with open(src) as fi, open(dst, "w", newline="") as fo:
        for raw in fi:
            raw = raw.strip()
            if not raw or raw.startswith("***"):
                continue
            m = LINE.match(raw)
            if not m:
                continue
            h, mi, s, frac, cid, dlc, data = m.groups()
            us = (((int(h) * 60 + int(mi)) * 60 + int(s)) * 1_000_000) + int(frac) * 100
            if first is None:
                first = us
            hexbytes = "".join(data.split()).upper()
            fo.write(f"{us - first},0x{int(cid, 16):X},{int(dlc)},{hexbytes}\n")
            n += 1
    return n

if __name__ == "__main__":
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    print(f"{convert(sys.argv[1], sys.argv[2])} frames -> {sys.argv[2]}")