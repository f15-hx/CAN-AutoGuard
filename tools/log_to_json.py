#!/usr/bin/env python3
"""
Owner: M1 | Convert CAN logs to JSON (and BusMaster logs to the team wire format)

Accepted input lines (auto-detected per line):
  * team wire format (docs/wire_format.md):   timestampUs,0xID,dlc,HEXDATA
  * BusMaster log format:                     15:30:45:0123 Rx 1 0x100 s 5 00 00 82 00 00
    (time = h:m:s:0.1ms, converted to microseconds relative to the first frame)
Lines starting with '#', '***' or blank lines are skipped.

Output modes:
  default   JSON array of Frame objects (api_contract.md): seq, timestampUs, id, idHex, dlc, data, name
            With --dbc every frame also gets "signals": {name: physical value}.
  --wire    writes the team wire format (use this to turn a BusMaster log into a replay log
            for LogFileSource / mock_server).

Usage (from the repo root):
    python tools/log_to_json.py busmaster/logs/normal_traffic.log
    python tools/log_to_json.py busmaster/logs/normal_traffic.log --dbc busmaster/dbc/vehicle.dbc -o out.json
    python tools/log_to_json.py busmaster_capture.log --wire -o busmaster/logs/normal_traffic.log
"""
import argparse
import json
import os
import re
import sys

BM_RE = re.compile(
    r"^(\d+):(\d+):(\d+):(\d+)\s+(Tx|Rx)\s+\d+\s+(0x[0-9A-Fa-f]+|\d+)\s+[sx]\s+(\d+)\s*((?:[0-9A-Fa-f]{2}\s*)*)$"
)
BO_RE = re.compile(r"^BO_\s+(\d+)\s+(\w+)\s*:\s*(\d+)\s+\w+")
SG_RE = re.compile(
    r'^SG_\s+(\w+)\s*(?:[mM]\d*\s*)?:\s*(\d+)\|(\d+)@([01])([+-])\s*\(\s*([^,\s]+)\s*,\s*([^)\s]+)\s*\)'
    r'\s*\[\s*([^|\s]+)\s*\|\s*([^\]\s]+)\s*\]\s*"([^"]*)"'
)


# ------------------------------------------------------------------ parsing
def parse_line(line):
    """Return (ts_us, id, dlc, hex, direction) or None. direction is None for wire format."""
    line = line.strip()
    if not line or line.startswith("#") or line.startswith("***"):
        return None
    m = BM_RE.match(line)
    if m:
        h, mi, s, frac = (int(m.group(i)) for i in range(1, 5))
        ts = ((h * 60 + mi) * 60 + s) * 1_000_000 + frac * 100
        dlc = min(int(m.group(7)), 8)
        data = "".join(m.group(8).split()).upper()[: dlc * 2]
        return ts, int(m.group(6), 0), dlc, data, m.group(5)
    parts = line.split(",")
    if len(parts) >= 3:
        try:
            ts, cid, dlc = int(parts[0]), int(parts[1], 0), min(int(parts[2]), 8)
        except ValueError:
            return None
        data = "".join(parts[3].split()).upper()[: dlc * 2] if len(parts) > 3 else ""
        return ts, cid, dlc, data, None
    return None


def read_log(path, direction):
    rows = []
    with open(path, encoding="utf-8", errors="replace") as fh:
        for line in fh:
            r = parse_line(line)
            if r:
                rows.append(r)
    # BusMaster logs both Tx and Rx for every frame: keep one copy
    has_dir = any(r[4] for r in rows)
    if has_dir and direction != "both":
        wanted = direction.capitalize()
        picked = [r for r in rows if r[4] == wanted]
        rows = picked or rows          # fall back if that direction does not exist
    if rows and any(r[4] for r in rows):   # BusMaster: make time relative to first frame
        t0 = min(r[0] for r in rows)
        rows = [(r[0] - t0,) + r[1:] for r in rows]
    rows.sort(key=lambda r: r[0])
    return rows


# ------------------------------------------------------------------ DBC decoding
def load_dbc(path):
    msgs, current = {}, None
    with open(path, encoding="utf-8", errors="replace") as fh:
        for raw in fh:
            line = raw.strip()
            m = BO_RE.match(line)
            if m:
                cid = int(m.group(1)) & 0x1FFFFFFF
                current = {"name": m.group(2), "dlc": int(m.group(3)), "signals": []}
                msgs[cid] = current
                continue
            m = SG_RE.match(line)
            if m and current is not None:
                try:
                    current["signals"].append({
                        "name": m.group(1), "start": int(m.group(2)), "length": int(m.group(3)),
                        "little": m.group(4) == "1", "signed": m.group(5) == "-",
                        "factor": float(m.group(6)), "offset": float(m.group(7)),
                    })
                except ValueError:
                    pass
            elif line.startswith("BO_"):
                current = None
    return msgs


def raw_signal(data, start, length, little):
    """Same bit numbering as CanFrame::getSignalRaw (DBC convention)."""
    value = 0
    if little:
        for i in range(length):
            pos = start + i
            byte, bit = pos // 8, pos % 8
            if byte >= 8:
                break
            value |= ((data[byte] >> bit) & 1) << i
    else:
        byte, bit = start // 8, start % 8
        for _ in range(length):
            if byte >= 8:
                break
            value = (value << 1) | ((data[byte] >> bit) & 1)
            if bit == 0:
                bit, byte = 7, byte + 1
            else:
                bit -= 1
    return value


def decode(msg, hexdata, dlc):
    data = list(bytes.fromhex(hexdata.ljust(16, "0")[:16]))
    out = {}
    for s in msg["signals"]:
        if s["little"] and s["start"] + s["length"] > dlc * 8:
            continue                                   # signal does not fit in the payload
        raw = raw_signal(data, s["start"], s["length"], s["little"])
        if s["signed"] and 0 < s["length"] < 64 and (raw >> (s["length"] - 1)) & 1:
            raw -= 1 << s["length"]
        value = raw * s["factor"] + s["offset"]
        out[s["name"]] = round(value, 6)
    return out


# ------------------------------------------------------------------ main
def main():
    ap = argparse.ArgumentParser(description="Convert CAN logs to JSON or to the team wire format")
    ap.add_argument("input", help="log file (wire format or BusMaster format)")
    ap.add_argument("-o", "--out", help="output file (default: input name with .json / .wire.log)")
    ap.add_argument("--dbc", help="DBC file: adds frame names and decoded signals")
    ap.add_argument("--wire", action="store_true", help="write the team wire format instead of JSON")
    ap.add_argument("--dir", choices=["rx", "tx", "both"], default="rx",
                    help="BusMaster logs only: which direction to keep (default rx)")
    ap.add_argument("--pretty", action="store_true", help="indent the JSON output")
    args = ap.parse_args()

    if not os.path.exists(args.input):
        sys.exit(f"input not found: {args.input}")
    rows = read_log(args.input, args.dir)
    if not rows:
        sys.exit("no frames found in the input file")

    base = os.path.splitext(args.input)[0]
    out_path = args.out or (base + (".wire.log" if args.wire else ".json"))

    if args.wire:
        with open(out_path, "w", newline="") as fh:
            for ts, cid, dlc, data, _d in rows:
                fh.write(f"{ts},0x{cid:X},{dlc},{data}\n")
        print(f"wrote {len(rows)} frames (wire format) to {out_path}")
        return

    dbc = load_dbc(args.dbc) if args.dbc else {}
    frames = []
    for seq, (ts, cid, dlc, data, _d) in enumerate(rows, 1):
        msg = dbc.get(cid)
        f = {"seq": seq, "timestampUs": ts, "id": cid, "idHex": f"0x{cid:X}",
             "dlc": dlc, "data": data, "name": msg["name"] if msg else None}
        if args.dbc:
            f["signals"] = decode(msg, data, dlc) if msg else {}
        frames.append(f)

    with open(out_path, "w", encoding="utf-8") as fh:
        json.dump(frames, fh, indent=2 if args.pretty else None)
        fh.write("\n")
    print(f"wrote {len(frames)} frames (JSON) to {out_path}")


if __name__ == "__main__":
    main()