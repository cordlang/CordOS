#!/usr/bin/env python3
from pathlib import Path
from PIL import Image

for p in ["out/brand_login.rgba", "out/brand_logo.rgba", "out/brand_name.rgba"]:
    b = Path(p).read_bytes()
    nz = sum(1 for x in b if x)
    print(p, "len", len(b), "nonzero", nz, "max", max(b) if b else 0)

for p in ["assets/brand/login.png", "assets/brand/logo.png", "assets/brand/name.png"]:
    im = Image.open(p).convert("RGBA")
    px = list(im.getdata())
    nz = sum(1 for r, g, b, a in px if a > 0)
    print(p, im.size, "opaque_px", nz)

# Rebuild rgba from existing PNGs if gen left blanks
def png_to_rgba(src, dst, size=None):
    im = Image.open(src).convert("RGBA")
    if size and im.size != size:
        im = im.resize(size, Image.Resampling.LANCZOS)
    Path(dst).write_bytes(im.tobytes("raw", "RGBA"))
    print("wrote", dst, im.size, "nonzero", sum(1 for x in Path(dst).read_bytes() if x))

png_to_rgba("assets/brand/logo.png", "out/brand_logo.rgba", (180, 180))
png_to_rgba("assets/brand/login.png", "out/brand_login.rgba", (96, 96))
png_to_rgba("assets/brand/name.png", "out/brand_name.rgba", (320, 84))
