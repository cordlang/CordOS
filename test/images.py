"""Check boot header placement and the actual RGBA files embedded by assembly."""
from pathlib import Path
from struct import unpack_from

out = Path("out")
for name, bits, magic, limit, align, count in (
    ("cordos32.bin", 1, 0x1BADB002, 8192, 4, 3),
    ("cordos.bin", 2, 0xE85250D6, 32768, 8, 4),
):
    data = (out / name).read_bytes()[:limit]
    if not data.startswith(b"\x7fELF" + bytes([bits])):
        raise ValueError(f"{name} has the wrong ELF class")
    for offset in range(0, len(data) - 4 * count + 1, align):
        words = unpack_from(f"<{count}I", data, offset)
        if words[0] == magic and sum(words) % (1 << 32) == 0:
            break
    else:
        raise ValueError(f"{name} has no aligned Multiboot header with valid checksum")
    print(name, "Multiboot header at", offset)

for size in (24, 48):
    buf = (out / f"icon{size}.rgba").read_bytes()
    stride = size * size * 4
    if len(buf) != 60 * stride:
        raise ValueError(f"wrong icon atlas size at {size}px")
    for i in range(60):
        if not any(buf[i * stride + 3:(i + 1) * stride:4]):
            raise ValueError(f"blank icon {i} at {size}px")
for name in ("logo", "login", "name"):
    if not any((out / f"brand_{name}.rgba").read_bytes()[3::4]):
        raise ValueError(f"blank brand asset {name}")
print("120 icons and 3 brand assets have visible pixels")

mbr = (out / "mbr.bin").read_bytes()
if len(mbr) != 512 or mbr[-2:] != b"\x55\xaa":
    raise ValueError("invalid MBR length or signature")
if (out / "stage2.bin").stat().st_size != 64 * 512:
    raise ValueError("stage2 does not match the MBR sector count")
print("BIOS image sizes and MBR signature OK")
