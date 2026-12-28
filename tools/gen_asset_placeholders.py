#!/usr/bin/env python3
"""Brand/icon fallbacks when cairosvg is not installed.

Prefer existing assets/brand/*.png (from a prior gen_brand run) so logos
stay visible. Only write transparent zeros if those PNGs are missing.
"""
from __future__ import annotations

from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "out"
ASSETS = ROOT / "assets" / "brand"
BRAND_H = ROOT / "src" / "include" / "ui" / "brand.h"

LOGO_PX = 180
LOGIN_PX = 96
NAME_W = 320
NAME_H = 84
SPLASH_W, SPLASH_H = 1920, 1080


def write_brand_h() -> None:
    BRAND_H.write_text(
        "#ifndef CORDOS_BRAND_H\n"
        "#define CORDOS_BRAND_H\n\n"
        '#include "types.h"\n\n'
        f"#define BRAND_LOGO_W {LOGO_PX}u\n"
        f"#define BRAND_LOGO_H {LOGO_PX}u\n"
        f"#define BRAND_LOGIN_W {LOGIN_PX}u\n"
        f"#define BRAND_LOGIN_H {LOGIN_PX}u\n"
        f"#define BRAND_NAME_W {NAME_W}u\n"
        f"#define BRAND_NAME_H {NAME_H}u\n\n"
        "extern const u8 brand_logo_rgba[];\n"
        "extern const u8 brand_login_rgba[];\n"
        "extern const u8 brand_name_rgba[];\n\n"
        "void draw_boot_splash(u8 progress);\n"
        "void draw_boot_splash_ex(u8 progress, u8 mark_alpha, i32 y_shift);\n"
        "void draw_boot_splash_to_back(u8 progress, u8 mark_alpha, i32 y_shift);\n\n"
        "#endif\n",
        encoding="utf-8",
    )


def png_to_rgba(src: Path, dst: Path, size: tuple[int, int]) -> bool:
    try:
        from PIL import Image
    except ImportError:
        return False
    if not src.is_file():
        return False
    im = Image.open(src).convert("RGBA")
    if im.size != size:
        im = im.resize(size, Image.Resampling.LANCZOS)
    dst.write_bytes(im.tobytes("raw", "RGBA"))
    return True


def write_splash() -> None:
    try:
        from PIL import Image

        splash = Image.new("RGB", (SPLASH_W, SPLASH_H), (17, 27, 43))
        logo_path = ASSETS / "logo.png"
        name_path = ASSETS / "name.png"
        if logo_path.is_file():
            logo = Image.open(logo_path).convert("RGBA")
            if logo.size != (LOGO_PX, LOGO_PX):
                logo = logo.resize((LOGO_PX, LOGO_PX), Image.Resampling.LANCZOS)
            lx = (SPLASH_W - logo.width) // 2
            ly = SPLASH_H // 2 - logo.height // 2 - 48
            splash.paste(logo, (lx, ly), logo)
            if name_path.is_file():
                name = Image.open(name_path).convert("RGBA")
                if name.size != (NAME_W, NAME_H):
                    name = name.resize((NAME_W, NAME_H), Image.Resampling.LANCZOS)
                nx = (SPLASH_W - name.width) // 2
                ny = ly + logo.height + 28
                splash.paste(name, (nx, ny), name)
        splash.save(OUT / "splash.png", "PNG")
    except Exception:
        (OUT / "splash.png").write_bytes(
            bytes.fromhex(
                "89504e470d0a1a0a0000000d4948445200000001000000010802000000907753"
                "de0000000c4944415408d76360000000020001e221bc330000000049454e44ae426082"
            )
        )


def brand() -> None:
    OUT.mkdir(exist_ok=True)

    used_png = True
    used_png &= png_to_rgba(ASSETS / "logo.png", OUT / "brand_logo.rgba", (LOGO_PX, LOGO_PX))
    used_png &= png_to_rgba(ASSETS / "login.png", OUT / "brand_login.rgba", (LOGIN_PX, LOGIN_PX))
    used_png &= png_to_rgba(ASSETS / "name.png", OUT / "brand_name.rgba", (NAME_W, NAME_H))
    if not used_png:
        (OUT / "brand_logo.rgba").write_bytes(bytes(LOGO_PX * LOGO_PX * 4))
        (OUT / "brand_login.rgba").write_bytes(bytes(LOGIN_PX * LOGIN_PX * 4))
        (OUT / "brand_name.rgba").write_bytes(bytes(NAME_W * NAME_H * 4))

    write_splash()
    write_brand_h()

    print("brand from PNGs" if used_png else "blank brand")


def icons() -> None:
    OUT.mkdir(exist_ok=True)
    styles, pack = 4, 15
    # Prefer prebuilt style PNGs so a cairosvg miss does not blank the dock.
    icon_ok = False
    try:
        from PIL import Image

        blob48 = bytearray()
        blob24 = bytearray()
        style_names = ("linear", "bold", "broken", "bulk")
        names = (
            "files", "terminal", "settings", "about", "power", "launcher",
            "logout", "bat_low", "bat_half", "bat_full", "bat_charge",
            "activity", "camera", "wallpaper", "eye",
        )
        preview_root = ROOT / "assets" / "icons" / "iconsax"
        for sn in style_names:
            for name in names:
                p48 = preview_root / sn / f"{name}.png"
                p24 = preview_root / sn / f"{name}-24.png"
                if not p48.is_file() or not p24.is_file():
                    raise FileNotFoundError(p48)
                im48 = Image.open(p48).convert("RGBA")
                im24 = Image.open(p24).convert("RGBA")
                if im48.size != (48, 48):
                    im48 = im48.resize((48, 48), Image.Resampling.LANCZOS)
                if im24.size != (24, 24):
                    im24 = im24.resize((24, 24), Image.Resampling.LANCZOS)
                blob48.extend(im48.tobytes("raw", "RGBA"))
                blob24.extend(im24.tobytes("raw", "RGBA"))
        (OUT / "icon48.rgba").write_bytes(bytes(blob48))
        (OUT / "icon24.rgba").write_bytes(bytes(blob24))
        icon_ok = True
    except Exception:
        (OUT / "icon48.rgba").write_bytes(bytes(styles * pack * 48 * 48 * 4))
        (OUT / "icon24.rgba").write_bytes(bytes(styles * pack * 24 * 24 * 4))
    print("icons from PNGs" if icon_ok else "blank icons")


if __name__ == "__main__":
    import argparse

    parser = argparse.ArgumentParser()
    parser.add_argument("group", nargs="?", choices=("brand", "icons", "all"), default="all")
    group = parser.parse_args().group
    if group in ("brand", "all"):
        brand()
    if group in ("icons", "all"):
        icons()
