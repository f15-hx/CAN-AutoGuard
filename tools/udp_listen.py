#!/usr/bin/env python3
"""Prints every frame ForwarderNode sends to UDP 127.0.0.1:9000.
Run:  python tools/udp_listen.py      (stop with Ctrl+C)
Packet: <I timestamp_ms, I id, B dlc, B flags, B channel, B reserved, 8s data>
"""
import socket, struct

sock = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
sock.bind(("127.0.0.1", 9000))
print("listening on 127.0.0.1:9000 ...")
count = 0
while True:
    pkt, _ = sock.recvfrom(64)
    if len(pkt) != 20:
        print("bad packet length", len(pkt)); continue
    ts, fid, dlc, flags, ch, _r, data = struct.unpack("<IIBBBB8s", pkt)
    count += 1
    print(f"{count:6d}  t={ts:10d}  id=0x{fid:03X}  dlc={dlc}  data={data[:dlc].hex(' ')}")