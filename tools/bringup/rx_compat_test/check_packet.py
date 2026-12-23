#!/usr/bin/env python3
"""Check rx_compat_test CDC log lines against the old receiver's packet format.

Usage: python3 check_packet.py [logfile]      (reads stdin when no file is given)
       cat /dev/ttyACM0 | python3 check_packet.py   (pio device monitor cannot be piped)
Verifies for every "TX ..." line: the 8-byte pkt hex has the right idTag and CRC-8 for TX_ID,
and spd/trn/btn/seq in the line equal the bytes. Exit code 1 on any mismatch.
"""
import re
import sys

TX_ID = 0x5EED1234  # keep equal to link_compat.h and the receiver build


def xorshift32(x):
    x ^= (x << 13) & 0xFFFFFFFF
    x ^= x >> 17
    x ^= (x << 5) & 0xFFFFFFFF
    return x & 0xFFFFFFFF


def derive(id_):
    a = (id_ ^ 0xA5C35A3C) or 1
    addr = []
    for _ in range(5):
        a = xorshift32(a)
        b = (a >> 8) & 0xFF
        if b in (0x00, 0x55, 0xAA, 0xFF):
            b ^= 0x3C
        addr.append(b)
    a = xorshift32(a)
    tag = (a >> 16) & 0xFFFF or 0x5A5A
    a = xorshift32(a)
    return bytes(addr), tag, a & 0xFF


def crc8(data, init):
    crc = init
    for d in data:
        crc ^= d
        for _ in range(8):
            crc = ((crc << 1) ^ 0x07) & 0xFF if crc & 0x80 else (crc << 1) & 0xFF
    return crc


def s8(v):
    return v - 256 if v > 127 else v


LINK_RE = re.compile(r"LINK id=(\w+) addr=([0-9A-F]{10}) tag=([0-9A-F]{4}) key=([0-9A-F]{2})")
TX_RE = re.compile(r"TX seq=(\d+) spd=(-?\d+) trn=(-?\d+) btn=(\d) (SAFE|LIVE) pkt=([0-9A-F]{16})")


def main():
    addr, tag, key = derive(TX_ID)
    src = open(sys.argv[1]) if len(sys.argv) > 1 else sys.stdin
    n = bad = 0
    for line in src:
        m = LINK_RE.search(line)
        if m:
            ok = (m.group(2) == addr.hex().upper() and int(m.group(3), 16) == tag and int(m.group(4), 16) == key)
            print("LINK line %s" % ("OK" if ok else "MISMATCH (TX_ID differs from this script)"))
            bad += not ok
        m = TX_RE.search(line)
        if not m:
            continue
        n += 1
        p = bytes.fromhex(m.group(6))
        errs = []
        if int.from_bytes(p[0:2], "little") != tag:
            errs.append("idTag")
        if p[2] != int(m.group(1)):
            errs.append("seq")
        if p[3] != 0:
            errs.append("hopIdx")
        if s8(p[4]) != int(m.group(2)) or s8(p[5]) != int(m.group(3)):
            errs.append("speed/turn")
        if p[6] != int(m.group(4)):
            errs.append("flags")
        if abs(s8(p[4])) > 100 or abs(s8(p[5])) > 100:
            errs.append("range")
        if crc8(p[:7], key) != p[7]:
            errs.append("crc8")
        if errs:
            bad += 1
            print("BAD:", ",".join(errs), line.strip())
    print("checked %d packet lines, %d problems" % (n, bad))
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
