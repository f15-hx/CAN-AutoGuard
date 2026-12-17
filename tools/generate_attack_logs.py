#!/usr/bin/env python3
"""
Owner: M2 | Generates synthetic CAN logs (normal traffic + each attack) in the team wire format:
    timestampUs,id,dlc,hexbytes          e.g.  1234567,0x200,4,70170000

Updated by M1 so the IDs, cycle times and payload layout match busmaster/dbc/vehicle.dbc
(little-endian signals, DLC per message, rolling counter per message).

Usage:
    python tools/generate_attack_logs.py                 # writes into busmaster/logs/
    python tools/generate_attack_logs.py --out some/dir --seed 7
"""
import argparse, csv, math, os, random

# ---------------- CONFIG (matches vehicle.dbc) ----------------
MESSAGES = {            # id: (name, cycle_us, dlc)
    0x100: ("Engine",   20_000, 5),
    0x200: ("Speed",    20_000, 4),
    0x300: ("Brake",    50_000, 3),
    0x400: ("Door",    500_000, 2),
}
TOTAL_S      = 30          # length of each log
ATTACK_START = 10          # attack window start (seconds)
ATTACK_END   = 20          # attack window end (seconds)
JITTER_US    = 200         # +/- timing jitter on normal frames
BRAKE_PRESS  = (8.5, 9.5)  # brake pressed in this window (seconds) so replay has something to copy
# ----------------------------------------------------------------------------------

def speed_kmh(t_us):
    return 60.0 + 20.0 * math.sin(t_us / 1e6 / 4.0)            # same drive profile as the ECU nodes

def encode(cid, t_us, counter, state):
    """Build the payload exactly as the BusMaster nodes do (see docs/dbc_notes.md)."""
    spd = speed_kmh(t_us)
    if cid == 0x100:                                            # EngineData, DLC 5
        rpm = int(900 + spd * 28)
        return bytes([rpm & 0xFF, rpm >> 8, 130, int((30 + spd / 4) / 0.4) & 0xFF, counter & 0x0F])
    if cid == 0x200:                                            # VehicleSpeed, DLC 4
        raw = int(spd / 0.01)
        return bytes([raw & 0xFF, raw >> 8, counter & 0x0F, 0])
    if cid == 0x300:                                            # BrakeStatus, DLC 3
        pressed = 1 if BRAKE_PRESS[0] * 1e6 <= t_us < BRAKE_PRESS[1] * 1e6 else 0
        p = state.get("p", 0)
        p = min(160, p + 8) if pressed else max(0, p - 8)
        state["p"] = p
        return bytes([pressed, p, counter & 0x0F])
    return bytes([0, 1])                                        # DoorStatus, DLC 2

def line(ts, cid, data):
    return (int(ts), cid, len(data), data)

def normal_traffic(rng, total_us):
    frames = []
    for cid, (name, cycle, dlc) in MESSAGES.items():
        counter, t, state = 0, rng.randint(0, cycle // 10), {}
        while t < total_us:
            frames.append(line(t + rng.randint(-JITTER_US, JITTER_US), cid, encode(cid, t, counter, state)))
            counter = (counter + 1) & 0x0F
            t += cycle
    return frames

def attack_spoof(rng, a0, a1):
    """Fake speed 255 km/h on 0x200 every 10 ms, interleaved with the real frames."""
    out, t, counter = [], a0 + 5_000, 0
    while t < a1:
        raw = 25500                                             # 255.00 km/h (above the 250 limit)
        out.append(line(t, 0x200, bytes([raw & 0xFF, raw >> 8, counter & 0x0F, 0])))
        counter = (counter + 1) & 0x0F
        t += 10_000
    return out, 0x200

def attack_replay(rng, a0, a1, normal):
    """Replay brake frames captured from 2 s before the attack, resent verbatim (old counters/payloads)."""
    window = [f for f in normal if f[1] == 0x300 and a0 - 2_000_000 <= f[0] < a0]
    out, offset = [], 2_000_000
    for ts, cid, dlc, data in window:
        t = ts + offset
        if a0 <= t < a1:
            out.append((t + 3_000, cid, dlc, data))
    return out, 0x300

def attack_flood(rng, a0, a1):
    """Highest-priority ID 0x000 at ~4000 frames/s."""
    out, t = [], a0
    while t < a1:
        out.append(line(t, 0x000, bytes(8)))
        t += 250
    return out, 0x000

def attack_fuzz(rng, a0, a1):
    """Random IDs, random payloads and some invalid lengths at ~200 frames/s."""
    out, t = [], a0
    while t < a1:
        cid = rng.choice([rng.randint(0, 0x7FF), 0x7FF, 0x7DF])
        dlc = rng.choice([8, 8, 8, 4, 2, 1])
        out.append(line(t, cid, bytes(rng.randint(0, 255) for _ in range(dlc))))
        t += 5_000
    return out, 0xFFFF   # 0xFFFF = "many / random IDs"

def write_log(path, frames):
    frames = sorted(frames, key=lambda f: f[0])
    with open(path, "w", newline="") as fh:
        for ts, cid, dlc, data in frames:
            fh.write(f"{max(ts,0)},0x{cid:X},{dlc},{data.hex().upper()}\n")

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--out", default=os.path.join("busmaster", "logs"))
    ap.add_argument("--seed", type=int, default=42)
    args = ap.parse_args()
    os.makedirs(args.out, exist_ok=True)

    total, a0, a1 = TOTAL_S * 1_000_000, ATTACK_START * 1_000_000, ATTACK_END * 1_000_000
    rng = random.Random(args.seed)
    normal = normal_traffic(rng, total)
    write_log(os.path.join(args.out, "normal_traffic.log"), normal)

    events = []
    for name, fn in [("spoof", lambda: attack_spoof(rng, a0, a1)),
                     ("replay", lambda: attack_replay(rng, a0, a1, normal)),
                     ("flood", lambda: attack_flood(rng, a0, a1)),
                     ("fuzz", lambda: attack_fuzz(rng, a0, a1))]:
        extra, target = fn()
        write_log(os.path.join(args.out, f"attack_{name}.log"), normal + extra)
        events.append((name, f"0x{target:X}", min(f[0] for f in extra), max(f[0] for f in extra)))
        print(f"attack_{name}.log: {len(normal)} normal + {len(extra)} attack frames")

    with open(os.path.join(args.out, "attack_events.csv"), "w", newline="") as fh:
        w = csv.writer(fh, lineterminator="\n"); w.writerow(["scenario", "targetId", "startUs", "endUs"]); w.writerows(events)
    print(f"normal_traffic.log: {len(normal)} frames; wrote attack_events.csv to {args.out}")

if __name__ == "__main__":
    main()