#!/usr/bin/env python3
"""Brand/icon placeholders when cairosvg is not installed."""
from __future__ import annotations

import os
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "out"
BRAND_H = ROOT / "src" / "include" / "ui" / "brand.h"

LOGO_PX = 180
LOGIN_PX = 96
NAME_W = 320
NAME_H = 84
SPLASH_W, SPLASH_H = 1920, 1080


def main() -> None:
    OUT.mkdir(exist_ok=True)
    (OUT / "brand_logo.rgba").write_bytes(bytes(LOGO_PX * LOGO_PX * 4))
    (OUT / "brand_login.rgba").write_bytes(bytes(LOGIN_PX * LOGIN_PX * 4))
    (OUT / "brand_name.rgba").write_bytes(bytes(NAME_W * NAME_H * 4))
    # Minimal valid PNG 1x1 expanded via raw RGB splash
    try:
        from PIL import Image

        splash = Image.new("RGB", (SPLASH_W, SPLASH_H), (0, 0, 0))
        splash.save(OUT / "splash.png", "PNG")
    except Exception:
        # Tiny PNG header for 1x1 black — GRUB may complain; prefer PIL.
        (OUT / "splash.png").write_bytes(
            bytes.fromhex(
                "89504e470d0a1a0a0000000d4948445200000001000000010802000000907753"
                "de0000000c4944415408d76360000000020001e221bc330000000049454e44ae426082"
            )
        )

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
    # Icons
    styles, pack = 4, 12
    (OUT / "icon48.rgba").write_bytes(bytes(styles * pack * 48 * 48 * 4))
    (OUT / "icon24.rgba").write_bytes(bytes(styles * pack * 24 * 24 * 4))
    print("brand+icon placeholders OK")


if __name__ == "__main__":
    main()
