#!/usr/bin/env python3
"""2 MiB FAT16 image with hello.txt — QEMU `-device usb-storage` tests."""
from __future__ import annotations

import os
import struct
import sys

BPS = 512
SPC = 4
RESERVED = 1
NFATS = 2
ROOTENT = 512
TOTSEC = 4096  # 2 MiB
FATSZ = 16
MEDIA = 0xF8


def main() -> int:
    path = sys.argv[1] if len(sys.argv) > 1 else "out/usb.img"
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)

    img = bytearray(TOTSEC * BPS)
    payload = b"cordos usb stick\n"
    # Boot sector (FAT16)
    b = bytearray(BPS)
    b[0:3] = b"\xEB\x3C\x90"
    b[3:11] = b"MSDOS5.0"
    struct.pack_into("<H", b, 11, BPS)
    b[13] = SPC
    struct.pack_into("<H", b, 14, RESERVED)
    b[16] = NFATS
    struct.pack_into("<H", b, 17, ROOTENT)
    struct.pack_into("<H", b, 19, TOTSEC)
    b[21] = MEDIA
    struct.pack_into("<H", b, 22, FATSZ)
    struct.pack_into("<H", b, 24, 32)
    struct.pack_into("<H", b, 26, 2)
    b[36] = 0x80
    b[38] = 0x29
    b[39:43] = b"\x31\x32\x33\x34"
    b[43:54] = b"CORDOSUSB  "
    b[54:62] = b"FAT16   "
    b[510] = 0x55
    b[511] = 0xAA
    img[0:BPS] = b

    fat = bytearray(FATSZ * BPS)
    struct.pack_into("<H", fat, 0, 0xFF00 | MEDIA)
    struct.pack_into("<H", fat, 2, 0xFFFF)
    struct.pack_into("<H", fat, 4, 0xFFFF)  # cluster 2 = EOF
    fat1 = RESERVED * BPS
    fat2 = fat1 + FATSZ * BPS
    img[fat1 : fat1 + len(fat)] = fat
    img[fat2 : fat2 + len(fat)] = fat

    root = RESERVED + NFATS * FATSZ
    data = root + (ROOTENT * 32 + BPS - 1) // BPS
    name = b"HELLO   TXT"
    ent = bytearray(32)
    ent[0:11] = name
    ent[11] = 0x20
    struct.pack_into("<H", ent, 26, 2)
    struct.pack_into("<I", ent, 28, len(payload))
    img[root * BPS : root * BPS + 32] = ent

    clus2 = data * BPS
    img[clus2 : clus2 + len(payload)] = payload

    with open(path, "wb") as f:
        f.write(img)

    # Self-check: 0x55AA and the 8.3 name sit where the kernel looks.
    assert img[510] == 0x55 and img[511] == 0xAA
    assert img[root * BPS : root * BPS + 11] == name
    print(f"fat16 {path} {len(img)} bytes  hello.txt @ cluster 2")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
