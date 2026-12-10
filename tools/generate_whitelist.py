#!/usr/bin/env python3
"""
Owner: M3 | Build whitelist.json from the DBC

Reads busmaster/dbc/vehicle.dbc (BO_ lines + BA_ "GenMsgCycleTime") and writes
backend/config/whitelist.json in the format of docs/api_contract.md:

    { "ids": [ { "id": 256, "idHex": "0x100", "name": "EngineData", "dlc": 5, "periodMs": 20 } ] }

periodMs is null for event-driven messages (cycle time 0 or missing).

Usage (from the repo root):
    python tools/generate_whitelist.py
    python tools/generate_whitelist.py --dbc busmaster/dbc/vehicle.dbc --out backend/config/whitelist.json
    python tools/generate_whitelist.py --print          # show result, do not write
"""
import argparse
import json
import os
import re
import sys

BO_RE = re.compile(r"^BO_\s+(\d+)\s+(\w+)\s*:\s*(\d+)\s+\w+")
BA_RE = re.compile(r'^BA_\s+"GenMsgCycleTime"\s+BO_\s+(\d+)\s+(\d+)\s*;')


def parse_dbc(path):
    messages, cycles = {}, {}
    with open(path, encoding="utf-8", errors="replace") as fh:
        for raw in fh:
            line = raw.strip()
            m = BO_RE.match(line)
            if m:
                cid = int(m.group(1))
                if cid & 0x80000000:                 # DBC marks extended IDs with bit 31
                    cid &= 0x1FFFFFFF
                messages[cid] = {"name": m.group(2), "dlc": int(m.group(3))}
                continue
            m = BA_RE.match(line)
            if m:
                cycles[int(m.group(1))] = int(m.group(2))
    return messages, cycles


def build_whitelist(messages, cycles):
    items = []
    for cid in sorted(messages):
        msg = messages[cid]
        period = cycles.get(cid, 0)
        items.append({
            "id": cid,
            "idHex": f"0x{cid:X}",
            "name": msg["name"],
            "dlc": msg["dlc"],
            "periodMs": period if period > 0 else None,
        })
    return {"ids": items}


def main():
    here = os.path.dirname(os.path.abspath(__file__))
    root = os.path.dirname(here)
    ap = argparse.ArgumentParser(description="Build whitelist.json from vehicle.dbc")
    ap.add_argument("--dbc", default=os.path.join(root, "busmaster", "dbc", "vehicle.dbc"))
    ap.add_argument("--out", default=os.path.join(root, "backend", "config", "whitelist.json"))
    ap.add_argument("--print", action="store_true", help="print only, do not write the file")
    args = ap.parse_args()

    if not os.path.exists(args.dbc):
        sys.exit(f"DBC not found: {args.dbc}")
    messages, cycles = parse_dbc(args.dbc)
    if not messages:
        sys.exit(f"no BO_ messages found in {args.dbc}")

    result = build_whitelist(messages, cycles)
    text = json.dumps(result, indent=2) + "\n"
    if args.print:
        print(text, end="")
        return
    os.makedirs(os.path.dirname(os.path.abspath(args.out)), exist_ok=True)
    with open(args.out, "w", encoding="utf-8") as fh:
        fh.write(text)
    print(f"wrote {len(result['ids'])} messages to {args.out}")
    for e in result["ids"]:
        print(f"  {e['idHex']:>6}  {e['name']:<14} dlc={e['dlc']}  periodMs={e['periodMs']}")


if __name__ == "__main__":
    main()