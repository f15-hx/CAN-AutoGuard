# Frame formats between BusMaster and the backend

Two formats are used. Both carry the same information: when, which ID, how many bytes, which bytes.

## 1. Live: UDP packet (ForwarderNode -> UdpSource)

`busmaster/nodes/ForwarderNode.cpp` sends **one UDP packet per CAN frame** to `127.0.0.1:9000`
(the port is `udpPort` in `backend/config/config.json`). Each packet is exactly **20 bytes, little-endian**:

| Offset | Size | Field | Notes |
|---|---|---|---|
| 0 | 4 | `timestamp_ms` | `GetTickCount()` in BusMaster. The backend ignores it and stamps frames on arrival |
| 4 | 4 | `id` | CAN ID, e.g. `0x200` |
| 8 | 1 | `dlc` | 0 to 8 |
| 9 | 1 | `flags` | bit 0 = extended ID, bit 1 = RTR |
| 10 | 1 | `channel` | always 1 |
| 11 | 1 | reserved | 0 |
| 12 | 8 | `data` | unused bytes are 0 |

`backend/src/UdpSource.cpp` reads this layout. `tools/udp_listen.py` is a minimal reader.

## 2. Files: team log format (LogFileSource)

One frame per line, comma separated, no header:

```
timestampUs,0xID,dlc,HEXBYTES
1310,0x200,4,70170000
```

`timestampUs` is microseconds since the first frame. `HEXBYTES` has no spaces; its length is `2 * dlc`.
`backend/src/LogFileSource.cpp` reads this format. `tools/generate_attack_logs.py` writes it.

### Converting a real BusMaster capture

BusMaster logs look like `12:00:00:0006 Rx 1 0x200 s 4 70 17 00 00` (the last digit of the time is 0.1 ms).
Convert them before replaying:

```
python tools/busmaster_to_wire.py C:\BMTest\attack_spoof.log busmaster\logs\attack_spoof.log
```

## Message layout (from `busmaster/dbc/vehicle.dbc`)

| ID | Message | DLC | Cycle | Counter byte |
|---|---|---|---|---|
| 0x100 | EngineData | 5 | 20 ms | 4 |
| 0x200 | VehicleSpeed | 4 | 20 ms | 2 |
| 0x300 | BrakeStatus | 3 | 50 ms | 2 |
| 0x400 | DoorStatus | 2 | 500 ms | none |

Signals are little-endian; see `docs/dbc_notes.md` for scaling and ranges.
