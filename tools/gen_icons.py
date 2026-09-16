#!/usr/bin/env python3
"""Build CordOS icons from Solar (Iconify) — one family, four styles.

48px app icons: flat colored CIRCLE + white glyph (no sheen).
24px chrome / battery: white glyph, tinted at draw time.
Power uses a danger plate; batteries stay plain glyphs.
"""
from __future__ import annotations

import io
import urllib.request
from pathlib import Path

from PIL import Image, ImageDraw

try:
    import cairosvg
except ImportError:
    cairosvg = None

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "assets" / "icons"
STYLE_DIR = OUT_DIR / "iconsax"  # keep path for Settings previews
VENDOR = OUT_DIR / "vendor" / "solar"
KBUILD = ROOT / "out"

SIZE = 48
SIZE_SM = 24
ICONIFY = "https://api.iconify.design"

# Enum order must match src/include/ui/draw.h
PACK = (
    "files",
    "terminal",
    "settings",
    "about",
    "power",
    "launcher",
    "logout",
    "bat_low",
    "bat_half",
    "bat_full",
    "bat_charge",
    "activity",
    "camera",
    "wallpaper",
    "eye",
)

SOLAR_NAME = {
    "files": "folder-with-files",
    "terminal": "code-square",
    "settings": "settings",
    "about": "info-circle",
    "power": "power",
    "launcher": "widget-4",
    "logout": "logout-2",
    "bat_low": "battery-low",
    "bat_half": "battery-half",
    "bat_full": "battery-full",
    "bat_charge": "battery-charge",
    "activity": "chart",
    "camera": "camera",
    "wallpaper": "gallery",
    "eye": "eye",
}

PLATE_COLOR = {
    "files": (245, 186, 74),
    "terminal": (42, 50, 62),
    "settings": (122, 138, 152),
    "about": (62, 186, 168),
    "power": (232, 92, 78),
    "launcher": (92, 142, 232),
    "logout": (154, 162, 174),
    "activity": (75, 154, 255),
    "camera": (168, 120, 210),
    "wallpaper": (90, 168, 140),
    "eye": (122, 138, 152),
}

PLAIN48 = {"bat_low", "bat_half", "bat_full", "bat_charge"}

# UI order: Linear, Bold, Broken, Bulk
STYLES = (
    ("linear", "linear"),
    ("bold", "bold"),
    ("broken", "broken"),
    ("bulk", "bold-duotone"),
)


def raster_svg_bytes(data: bytes, px: int) -> Image.Image:
    if cairosvg is None:
        raise RuntimeError("cairosvg is required")
    png = cairosvg.svg2png(bytestring=data, output_width=px, output_height=px)
    return Image.open(io.BytesIO(png)).convert("RGBA")


def fetch_solar(icon: str, suffix: str) -> bytes:
    VENDOR.mkdir(parents=True, exist_ok=True)
    path = VENDOR / f"{icon}-{suffix}.svg"
    if path.exists() and path.stat().st_size > 80:
        return path.read_bytes()
    url = f"{ICONIFY}/solar:{icon}-{suffix}.svg?height=256"
    req = urllib.request.Request(url, headers={"User-Agent": "CordOS-icon-gen/3.0"})
    with urllib.request.urlopen(req, timeout=30) as resp:
        data = resp.read()
    if b"<svg" not in data[:80]:
        raise RuntimeError(f"not svg: {url} -> {data[:80]!r}")
    path.write_bytes(data)
    return data


def is_bg(r: int, g: int, b: int, a: int) -> bool:
    if a < 10:
        return True
    if r >= 236 and g >= 236 and b >= 236:
        return True
    return False


def to_white_glyph(img: Image.Image) -> Image.Image:
    px = img.load()
    w, h = img.size
    minx, miny, maxx, maxy = w, h, 0, 0
    ink = 0
    for y in range(h):
        for x in range(w):
            r, g, b, a = px[x, y]
            if is_bg(r, g, b, a):
                continue
            ink += 1
            if x < minx:
                minx = x
            if y < miny:
                miny = y
            if x > maxx:
                maxx = x
            if y > maxy:
                maxy = y
    if ink < 8:
        raise RuntimeError(f"empty glyph {img.size} ink={ink}")
    pad = 2
    minx = max(0, minx - pad)
    miny = max(0, miny - pad)
    maxx = min(w - 1, maxx + pad)
    maxy = min(h - 1, maxy + pad)
    crop = img.crop((minx, miny, maxx + 1, maxy + 1))
    cw, ch = crop.size
    side = max(cw, ch)
    square = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    square.paste(crop, ((side - cw) // 2, (side - ch) // 2))
    sp = square.load()
    out = Image.new("RGBA", (side, side), (0, 0, 0, 0))
    op = out.load()
    for y in range(side):
        for x in range(side):
            r, g, b, a = sp[x, y]
            if is_bg(r, g, b, a):
                continue
            luma = (r * 54 + g * 183 + b * 19) >> 8
            alpha = 255 - luma
            if a < 255:
                alpha = (alpha * a) // 255
            if alpha < 8:
                continue
            op[x, y] = (255, 255, 255, alpha)
    return out


def circle_plate(size: int, color) -> Image.Image:
    hi = size * 4
    img = Image.new("RGBA", (hi, hi), (0, 0, 0, 0))
    ImageDraw.Draw(img).ellipse(
        [1, 1, hi - 2, hi - 2], fill=(color[0], color[1], color[2], 255)
    )
    return img.resize((size, size), Image.Resampling.LANCZOS)


def compose_app_icon(glyph: Image.Image, color) -> Image.Image:
    plate = circle_plate(SIZE, color)
    g = glyph.resize((26, 26), Image.Resampling.LANCZOS)
    out = plate.copy()
    ox = (SIZE - 26) // 2
    oy = (SIZE - 26) // 2
    out.alpha_composite(g, (ox, oy))
    return out


def compose_chrome(glyph: Image.Image) -> Image.Image:
    ui = Image.new("RGBA", (SIZE_SM, SIZE_SM), (0, 0, 0, 0))
    g = glyph.resize((20, 20), Image.Resampling.LANCZOS)
    ui.alpha_composite(g, (2, 2))
    return ui


def compose_plain48(glyph: Image.Image) -> Image.Image:
    ui = Image.new("RGBA", (SIZE, SIZE), (0, 0, 0, 0))
    g = glyph.resize((36, 36), Image.Resampling.LANCZOS)
    ui.alpha_composite(g, ((SIZE - 36) // 2, (SIZE - 36) // 2))
    return ui


def rgba_bytes(img: Image.Image) -> bytes:
    return img.convert("RGBA").tobytes()


def main() -> None:
    if cairosvg is None:
        raise SystemExit("cairosvg is required")
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    STYLE_DIR.mkdir(parents=True, exist_ok=True)
    KBUILD.mkdir(parents=True, exist_ok=True)

    blob48 = bytearray()
    blob24 = bytearray()
    preview = Image.new(
        "RGBA",
        (8 + (SIZE + 12) * len(PACK), 8 + (SIZE + 28) * len(STYLES)),
        (16, 18, 22, 255),
    )

    for si, (style_name, solar_sfx) in enumerate(STYLES):
        dest = STYLE_DIR / style_name
        dest.mkdir(parents=True, exist_ok=True)
        for pi, name in enumerate(PACK):
            solar = SOLAR_NAME[name]
            print(f"  fetch {solar}-{solar_sfx}")
            data = fetch_solar(solar, solar_sfx)
            raw = raster_svg_bytes(data, 160)
            glyph = to_white_glyph(raw)
            if name in PLAIN48:
                app = compose_plain48(glyph)
            else:
                color = PLATE_COLOR.get(name, (122, 138, 152))
                app = compose_app_icon(glyph, color)
            chrome = compose_chrome(glyph)
            blob48.extend(rgba_bytes(app))
            blob24.extend(rgba_bytes(chrome))
            glyph.save(dest / f"{name}-glyph.png")
            app.save(dest / f"{name}.png")
            chrome.save(dest / f"{name}-24.png")
            if style_name == "bold":
                app.save(OUT_DIR / f"{name}.png")
                chrome.save(OUT_DIR / f"{name}-24.png")
            preview.paste(app, (8 + pi * (SIZE + 12), 8 + si * (SIZE + 28)), app)
            print(f"  {style_name:8} {name:12} glyph={glyph.size}")

    (KBUILD / "icon48.rgba").write_bytes(bytes(blob48))
    (KBUILD / "icon24.rgba").write_bytes(bytes(blob24))
    preview.save(STYLE_DIR / "preview.png")

    expect48 = len(STYLES) * len(PACK) * SIZE * SIZE * 4
    expect24 = len(STYLES) * len(PACK) * SIZE_SM * SIZE_SM * 4
    if len(blob48) != expect48 or len(blob24) != expect24:
        raise RuntimeError(
            f"blob size {len(blob48)}/{len(blob24)} != {expect48}/{expect24}"
        )

    (OUT_DIR / "README.md").write_text(
        "# CordOS icons\n\n"
        "App icons: Solar (Iconify), flat round plates (no sheen).\n"
        "One family for apps, power, battery, activity, camera, wallpaper, eye.\n"
        "Power is the power mark, not a battery. Battery glyphs are status-only.\n"
        "Four styles in Settings: Linear, Bold, Broken, Bulk.\n",
        encoding="utf-8",
    )
    print(
        "wrote",
        KBUILD / "icon48.rgba",
        len(blob48),
        "and",
        KBUILD / "icon24.rgba",
        len(blob24),
    )
    print("preview", STYLE_DIR / "preview.png")


if __name__ == "__main__":
    main()
