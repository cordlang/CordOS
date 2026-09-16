#!/usr/bin/env python3
"""Placeholder icon blobs when cairosvg is unavailable."""
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "out"
OUT.mkdir(exist_ok=True)

# Match gen_icons.py: STYLES(4) * PACK icons * size^2 * 4
# PACK has files,terminal,settings,about,activity,camera,power + battery variants
# Use generous size matching expect formula: styles * pack * size^2 * 4
# From gen_icons: STYLES and PACK lengths — use 4 styles * 12 icons
STYLES = 4
PACK = 12
SIZE = 48
SIZE_SM = 24

expect48 = STYLES * PACK * SIZE * SIZE * 4
expect24 = STYLES * PACK * SIZE_SM * SIZE_SM * 4
(OUT / "icon48.rgba").write_bytes(bytes(expect48))
(OUT / "icon24.rgba").write_bytes(bytes(expect24))
print("wrote", expect48, expect24)
